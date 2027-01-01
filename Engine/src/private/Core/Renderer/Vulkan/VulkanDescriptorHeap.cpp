#include "Core/Renderer/Vulkan/VulkanDescriptorHeap.h"
#include "Core/Renderer/Vulkan/VulkanDevice.h"
#include "Core/Renderer/Vulkan/VulkanBuffer.h"
#include "Core/Renderer/Vulkan/VulkanHelpers.h"
#include "Core/Renderer/Vulkan/VulkanSampler.h"
#include "Core/Renderer/Vulkan/VulkanImageView.h"
#include "Core/Renderer/Vulkan/VulkanDescriptorSet.h"
#include "Core/Renderer/Vulkan/VulkanDescriptorPool.h"
#include "Core/Renderer/Vulkan/VulkanDescriptorSetLayout.h"

#include <limits>
#include <stdexcept>

namespace
{
constexpr u32 SRV_BINDING = 0; // SAMPLED_IMAGE[]
constexpr u32 UAV_BINDING = 1; // STORAGE_IMAGE[]
constexpr u32 SAMPLER_BINDING = 0; // SAMPLER[] On the sampler heap
}

VulkanDescriptorHeap::VulkanDescriptorHeap(Ref<VulkanDevice> device)
	: m_device(device)
	, m_gpuHandleBuffer(nullptr)
{}

VulkanDescriptorHeap::~VulkanDescriptorHeap()
{
	if (m_mappedGpuHandles != nullptr)
	{
		m_gpuHandleBuffer->Unmap();
		m_gpuHandleBuffer = nullptr;
		m_mappedGpuHandles = nullptr;
	}
}

void VulkanDescriptorHeap::Create(const DescriptorHeapCreateInfo &createInfo)
{
	ASSERT_DESC(m_gpuHandleBuffer == nullptr, "Descriptor heap was already created");
	ASSERT_DESC(createInfo.nNumDescriptors > 0, "Descriptor count must be greater than zero");
	ASSERT_DESC(createInfo.nFramesInFlight > 0, "Frames in flight must be greater than zero");
	ASSERT_DESC(m_device->SupportsBufferDeviceAddress(), "Buffer device address is not supported or enabled on this device");
	ASSERT_DESC(createInfo.nNumDescriptors <= std::numeric_limits<uint32_t>::max() / createInfo.nFramesInFlight, "Descriptor pool size exceeds the Vulkan limit");

	if (createInfo.bIsBindless && !createInfo.bShaderVisible)
	{
		ASSERT_DESC(false, "A bindless heap must be shader visible");
	}

	m_createInfo = createInfo;
	m_bBindless = createInfo.bIsBindless;
	m_nMaxDescriptors = createInfo.nNumDescriptors;
	m_nFramesInFlight = createInfo.nFramesInFlight;
	m_type = createInfo.type;
	m_nAllocatedDescriptors = 0;

	/* Physical device feature check for bindless */
	if (m_bBindless)
	{
		VkPhysicalDeviceVulkan12Features features = {};
		features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;

		VkPhysicalDeviceFeatures2 features2 = {};
		features2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
		features2.pNext = &features;
		vkGetPhysicalDeviceFeatures2(m_device->GetVkPhysicalDevice(), &features2);

		VkPhysicalDeviceVulkan12Properties props = {};
		props.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_PROPERTIES;

		VkPhysicalDeviceProperties2 props2 = {};
		props2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2;
		props2.pNext = &props;
		vkGetPhysicalDeviceProperties2(m_device->GetVkPhysicalDevice(), &props2);

		if (m_type == EDescriptorHeapType::CBV_SRV_UAV)
		{
			ASSERT_DESC(features.descriptorBindingSampledImageUpdateAfterBind, "SampledImage update-after-bind not supported");
			ASSERT_DESC(features.descriptorBindingStorageImageUpdateAfterBind, "StorageImage update-after-bind not supported");

			ASSERT_DESC(m_nMaxDescriptors <= props.maxDescriptorSetUpdateAfterBindSampledImages, "nNumDescriptors exceeds SampledImage update-after-bind limit");
			ASSERT_DESC(m_nMaxDescriptors <= props.maxDescriptorSetUpdateAfterBindStorageImages, "nNumDescriptors exceeds StorageImage update-after-bind limit");
		}
		else
		{
			ASSERT_DESC(features.descriptorBindingSampledImageUpdateAfterBind, "Sampler update-after-bind not supported");
			ASSERT_DESC(m_nMaxDescriptors <= props.maxDescriptorSetUpdateAfterBindSamplers, "nNumDescriptors exceeds Sampler update-after-bind limit");
		}
	}

	m_slots.resize(m_nMaxDescriptors);
	m_freeSlots.reserve(m_nMaxDescriptors);

	for (uint index = 0; index < m_nMaxDescriptors; ++index)
	{
		DescriptorSlot &slot = m_slots[index];
		slot.idx = index;
		slot.gen = 0;
		slot.binding = 0;
		slot.arrayElement = index;
		slot.type = m_type;
		slot.bAllocated = false;
		slot.bWritten = false;

		m_freeSlots.push_back(m_nMaxDescriptors - index - 1);
	}

	/* The GPU handle table contains the 64-bit buffer device address for each CBV slot */
	const u32 handleTableSize = m_nMaxDescriptors * sizeof(u64);

	MemoryAllocateFlags allocFlags = {};
	allocFlags.flags = EAllocateFlags::ALLOCATE_DEVICE_ADDRESS;

	BufferCreateInfo bufferInfo = {};
	bufferInfo.type = EBufferType::STORAGE_BUFFER;
	bufferInfo.usage = EBufferUsage::STORAGE_BUFFER | EBufferUsage::SHADER_DEVICE_ADDRESS;
	bufferInfo.nSize = handleTableSize;
	bufferInfo.sharingMode = ESharingMode::EXCLUSIVE;
	bufferInfo.allocFlags = allocFlags;

	m_gpuHandleBuffer = m_device->CreateBuffer(bufferInfo);
	void *pMappedMemory = nullptr;
	pMappedMemory = m_gpuHandleBuffer->Map();
	ASSERT(pMappedMemory != nullptr);

	m_mappedGpuHandles = static_cast<u64*>(pMappedMemory);

	for (uint index = 0; index < m_nMaxDescriptors; ++index)
	{
		m_mappedGpuHandles[index] = 0;
	}

	/* Get buffer device address */
	VkBufferDeviceAddressInfo addressInfo = {};
	addressInfo.sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO;
	addressInfo.buffer = m_gpuHandleBuffer.As<VulkanBuffer>()->GetVkBuffer();
	m_gpuHandleAddress = vkGetBufferDeviceAddress(m_device->GetVkDevice(), &addressInfo);

	ASSERT_DESC(m_gpuHandleAddress != 0, "Failed obtaining GPU handle table address");

	m_cpuHandle.ptr = reinterpret_cast<uintptr_t>(m_mappedGpuHandles);
	m_gpuHandle.ptr = m_gpuHandleAddress;
	m_nIncrement = sizeof(u64);

	Vector<DescriptorPoolSize> poolSizes;
	Vector<DescriptorSetLayoutBinding> bindings;

	auto addBinding = [&](const u32 nBinding, const EDescriptorType descType) 
	{
		DescriptorPoolSize poolSize = {};
		poolSize.type = descType;
		poolSize.nDescriptorCount = m_nFramesInFlight * m_nMaxDescriptors;
		poolSizes.push_back(poolSize);

		DescriptorSetLayoutBinding binding = {};
		binding.nBinding = nBinding;
		binding.descriptorType = descType;
		binding.nDescriptorCount = m_nMaxDescriptors;
		binding.stageFlags = EShaderStage::ALL;
		binding.bUpdateAfterBind = m_bBindless;
		bindings.push_back(binding);
	};

	if (m_type == EDescriptorHeapType::CBV_SRV_UAV)
	{
		addBinding(SRV_BINDING, EDescriptorType::SAMPLED_IMAGE);
		addBinding(UAV_BINDING, EDescriptorType::STORAGE_IMAGE);
	}
	else
	{
		addBinding(SAMPLER_BINDING, EDescriptorType::SAMPLER);
	}

	DescriptorPoolCreateInfo poolCreateInfo = {};
	poolCreateInfo.nMaxSets = m_nFramesInFlight;
	poolCreateInfo.poolSizes = poolSizes;
	poolCreateInfo.bUpdateAfterBind = m_bBindless;
	m_pool = m_device->CreateDescriptorPool(poolCreateInfo).As<VulkanDescriptorPool>();

	DescriptorSetLayoutCreateInfo layoutCreateInfo = {};
	layoutCreateInfo.bindings = bindings;
	layoutCreateInfo.bUpdateAfterBind = m_bBindless;
	m_layout = m_device->CreateDescriptorSetLayout(layoutCreateInfo).As<VulkanDescriptorSetLayout>();

	m_sets.reserve(m_nFramesInFlight);
	for (uint frameIndex = 0; frameIndex < m_nFramesInFlight; ++frameIndex)
	{
		m_sets.push_back(
			m_device->CreateDescriptorSet(
				m_pool.As<DescriptorPool>(),
				m_layout.As<DescriptorSetLayout>())
				.As<VulkanDescriptorSet>());
	}
}

DescriptorHeap::Allocation VulkanDescriptorHeap::Allocate()
{
	ASSERT_DESC(!m_freeSlots.empty(), "Descriptor heap is full");

	const uint index = m_freeSlots.back();
	m_freeSlots.pop_back();

	DescriptorSlot &slot = m_slots[index];
	slot.bAllocated = true;
	++m_nAllocatedDescriptors;
	m_mappedGpuHandles[index] = 0;

	Allocation allocation = {};
	allocation.index = index;
	allocation.generation = slot.gen;
	allocation.cpu = m_cpuHandle;
	allocation.cpu.Offset(index, m_nIncrement);
	allocation.gpu = m_gpuHandle;
	allocation.gpu.Offset(index, m_nIncrement);
	return allocation;
}

void VulkanDescriptorHeap::Free(const Allocation &allocation)
{
	// The caller must ensure submitted work no longer references this allocation.
	ValidateAllocation(allocation);

	DescriptorSlot &slot = m_slots[allocation.index];
	slot.bAllocated = false;
	++slot.gen;
	m_mappedGpuHandles[allocation.index] = 0;
	m_freeSlots.push_back(allocation.index);
	--m_nAllocatedDescriptors;
}

void VulkanDescriptorHeap::Write(const Allocation &allocation, const CBVInfo &info)
{
	ValidateAllocation(allocation);
	ASSERT_DESC(m_type == EDescriptorHeapType::CBV_SRV_UAV, "CBV written to a non-CBV_SRV_UAV heap");
	ASSERT_DESC(info.IsValid(), "Invalid CBV info");

	DescriptorSlot &slot = m_slots[allocation.index];
	m_mappedGpuHandles[allocation.index] = info.bufferLocation + info.nOffset;
}

void VulkanDescriptorHeap::Write(const Allocation &allocation, const SRVInfo &info)
{
	ValidateAllocation(allocation);
	ASSERT_DESC(m_type == EDescriptorHeapType::CBV_SRV_UAV, "SRV written to a non-CBV_SRV_UAV heap");
	ASSERT_DESC(info.IsValid(), "Invalid SRV info");

	DescriptorSlot &slot = m_slots[allocation.index];
	slot.binding = SRV_BINDING;
	slot.bWritten = true;

	DescriptorImageInfo imageInfo = {};
	imageInfo.descriptorType = EDescriptorType::SAMPLED_IMAGE;
	imageInfo.imageView = info.view;

	WriteImageDescriptor(allocation, imageInfo);
}

void VulkanDescriptorHeap::Write(const Allocation &allocation, const UAVInfo &info)
{
	ValidateAllocation(allocation);
	ASSERT_DESC(m_type == EDescriptorHeapType::CBV_SRV_UAV, "UAV written to a non-CBV_SRV_UAV heap");
	ASSERT_DESC(info.IsValid(), "Invalid UAV info");

	DescriptorSlot &slot = m_slots[allocation.index];
	slot.binding = UAV_BINDING;
	slot.bWritten = true;

	ImageViewCreateInfo viewCreateInfo = {};
	viewCreateInfo.image = info.texture;
	viewCreateInfo.format = info.format;
	viewCreateInfo.subresourceRange.nBaseMipLevel = info.nMipSlice;
	viewCreateInfo.subresourceRange.nLevelCount = 1;
	Ref<ImageView> view = m_device->CreateImageView(viewCreateInfo);

	DescriptorImageInfo imageInfo = {};
	imageInfo.imageView = view;
	imageInfo.imageLayout = EImageLayout::GENERAL;
	imageInfo.descriptorType = EDescriptorType::STORAGE_IMAGE;

	WriteImageDescriptor(allocation, imageInfo);
}

void VulkanDescriptorHeap::Write(const Allocation &allocation, const SamplerInfo &info)
{
	ValidateAllocation(allocation);
	ASSERT_DESC(m_type == EDescriptorHeapType::SAMPLER, "Sampler written to a non-sampler heap");
	ASSERT_DESC(info.IsValid(), "Invalid sampler info");

	DescriptorSlot &slot = m_slots[allocation.index];
	slot.binding = SAMPLER_BINDING;
	slot.bWritten = true;

	DescriptorImageInfo imageInfo = {};
	imageInfo.descriptorType = EDescriptorType::SAMPLER;
	imageInfo.sampler = info.sampler;

	WriteImageDescriptor(allocation, imageInfo);
}

void VulkanDescriptorHeap::Flush()
{
	for (Ref<VulkanDescriptorSet> set : m_sets)
	{
		set->UpdateWrites();
	}
}

Ref<DescriptorSetLayout> VulkanDescriptorHeap::GetDescriptorSetLayout() const
{
	return m_layout.As<DescriptorSetLayout>();
}

Ref<DescriptorSet> VulkanDescriptorHeap::GetDescriptorSet(uint frameIndex) const
{
	ASSERT_DESC(frameIndex < m_sets.size(), "Frame index is out of range");
	return m_sets[frameIndex].As<DescriptorSet>();
}

void VulkanDescriptorHeap::ValidateAllocation(const Allocation &allocation) const
{
	ASSERT_DESC(allocation.index < m_slots.size(), "Descriptor allocation index is out of range");

	const DescriptorSlot &slot = m_slots[allocation.index];
	ASSERT_DESC(slot.bAllocated, "Descriptor allocation is not active");
	ASSERT_DESC(slot.gen == allocation.generation, "Descriptor allocation generation is stale");
	ASSERT_DESC(
		allocation.cpu.ptr == m_cpuHandle.ptr + allocation.index * m_nIncrement,
		"CPU descriptor handle does not belong to this heap");
	ASSERT_DESC(
		allocation.gpu.ptr == m_gpuHandle.ptr + allocation.index * m_nIncrement,
		"GPU descriptor handle does not belong to this heap");
}

void VulkanDescriptorHeap::WriteBufferDescriptor(
	const Allocation &allocation,
	const DescriptorBufferInfo &bufferInfo)
{
	u32 nBinding = m_slots[allocation.index].binding;
	u32 nArrayElement = m_slots[allocation.index].arrayElement;

	for (Ref<VulkanDescriptorSet> &set : m_sets)
	{
		set->WriteBuffer(nBinding, nArrayElement, bufferInfo);
	}
}

void VulkanDescriptorHeap::WriteImageDescriptor(
	const Allocation &allocation,
	const DescriptorImageInfo &imageInfo)
{
	u32 nBinding = m_slots[allocation.index].binding;
	u32 nArrayElement = m_slots[allocation.index].arrayElement;

	for (Ref<VulkanDescriptorSet> &set : m_sets)
	{
		set->WriteTexture(nBinding, nArrayElement, imageInfo);
	}
}
