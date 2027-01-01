#include "Core/Renderer/Vulkan/VulkanBuffer.h"

/**
 * (EBufferUsage -> VkBufferUsageFlags)
 *
 * @param usage Buffer usage
 *
 * @returns Vulkan buffer usage
 */
VkBufferUsageFlags ConvertBufferUsage(const EBufferUsage usage)
{
	VkBufferUsageFlags vkUsage = 0;

	if ((usage & EBufferUsage::TRANSFER_SRC) != EBufferUsage::NONE)
	{
		vkUsage |= VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
	}

	if ((usage & EBufferUsage::TRANSFER_DST) != EBufferUsage::NONE)
	{
		vkUsage |= VK_BUFFER_USAGE_TRANSFER_DST_BIT;
	}

	if ((usage & EBufferUsage::VERTEX_BUFFER) != EBufferUsage::NONE)
	{
		vkUsage |= VK_BUFFER_USAGE_VERTEX_BUFFER_BIT;
	}

	if ((usage & EBufferUsage::INDEX_BUFFER) != EBufferUsage::NONE)
	{
		vkUsage |= VK_BUFFER_USAGE_INDEX_BUFFER_BIT;
	}

	if ((usage & EBufferUsage::UNIFORM_BUFFER) != EBufferUsage::NONE)
	{
		vkUsage |= VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT;
	}

	if ((usage & EBufferUsage::STORAGE_BUFFER) != EBufferUsage::NONE)
	{
		vkUsage |= VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
	}

	if ((usage & EBufferUsage::INDIRECT_BUFFER) != EBufferUsage::NONE)
	{
		vkUsage |= VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT;
	}

	if ((usage & EBufferUsage::SHADER_DEVICE_ADDRESS) != EBufferUsage::NONE)
	{
		vkUsage |= VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
	}

	return vkUsage;
}

/**
 * (EBufferCreateFlags -> VkBufferCreateFlags)
 *
 * @param flags Buffer create flags
 *
 * @returns Vulkan buffer create flags
 */
VkBufferCreateFlags ConvertBufferFlags(const EBufferCreateFlags flags)
{
	VkBufferCreateFlags vkFlags = 0;

	if ((flags & EBufferCreateFlags::SPARSE_BINDING) != static_cast<EBufferCreateFlags>(0))
	{
		vkFlags |= VK_BUFFER_CREATE_SPARSE_BINDING_BIT;
	}

	if ((flags & EBufferCreateFlags::SPARSE_RESIDENCY) != static_cast<EBufferCreateFlags>(0))
	{
		vkFlags |= VK_BUFFER_CREATE_SPARSE_RESIDENCY_BIT;
	}

	if ((flags & EBufferCreateFlags::SPARSE_ALIASED) != static_cast<EBufferCreateFlags>(0))
	{
		vkFlags |= VK_BUFFER_CREATE_SPARSE_ALIASED_BIT;
	}

	if ((flags & EBufferCreateFlags::PROTECTED) != static_cast<EBufferCreateFlags>(0))
	{
		vkFlags |= VK_BUFFER_CREATE_PROTECTED_BIT;
	}

	return vkFlags;
}

/**
* (EAllocateFlags -> VkMemoryAllocateFlags)
* 
* @param flags Memory allocation flags
* 
* @returns Vulkan memory allocation flags
*/
VkMemoryAllocateFlags ConvertMemoryAllocationFlags(const EAllocateFlags flags)
{
	VkMemoryAllocateFlags vkFlags = 0;

	if ((flags & EAllocateFlags::ALLOCATE_DEVICE_MASK) != EAllocateFlags::NONE)
	{
		vkFlags |= VK_MEMORY_ALLOCATE_DEVICE_MASK_BIT;
	}
	
	if ((flags & EAllocateFlags::ALLOCATE_DEVICE_ADDRESS) != EAllocateFlags::NONE)
	{
		vkFlags |= VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT;
	}
	
	if ((flags & EAllocateFlags::ALLOCATE_DEVICE_ADDRESS_CAPTURE_REPLAY) != EAllocateFlags::NONE)
	{
		vkFlags |= VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_CAPTURE_REPLAY_BIT;
	}
	
	if ((flags & EAllocateFlags::ALLOCATE_ZERO_INITIALIZE) != EAllocateFlags::NONE)
	{
		vkFlags |= VK_MEMORY_ALLOCATE_ZERO_INITIALIZE_BIT_EXT;
	}

	return vkFlags;
}

void GetBarrierInfoFromUsage(
	VkBufferUsageFlags usage,
	VkAccessFlags &outAccess,
	VkPipelineStageFlags &outStage)
{
	outAccess = 0;
	outStage = 0;

	if (usage & VK_BUFFER_USAGE_VERTEX_BUFFER_BIT)
	{
		outAccess |= VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT;
		outStage |= VK_PIPELINE_STAGE_VERTEX_INPUT_BIT;
	}

	if (usage & VK_BUFFER_USAGE_INDEX_BUFFER_BIT)
	{
		outAccess |= VK_ACCESS_INDEX_READ_BIT;
		outStage |= VK_PIPELINE_STAGE_VERTEX_INPUT_BIT;
	}

	if (usage & VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT)
	{
		outAccess |= VK_ACCESS_UNIFORM_READ_BIT;
		outStage |= VK_PIPELINE_STAGE_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
	}

	if (usage & VK_BUFFER_USAGE_STORAGE_BUFFER_BIT)
	{
		outAccess |= VK_ACCESS_SHADER_READ_BIT |
					 VK_ACCESS_SHADER_WRITE_BIT;
		outStage |=
			VK_PIPELINE_STAGE_VERTEX_SHADER_BIT |
			VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT |
			VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT;
	}
}

VulkanBuffer::VulkanBuffer(Ref<VulkanDevice> device)
	: m_device(device), m_buffer(VK_NULL_HANDLE), m_memory(VK_NULL_HANDLE)
{
}

VulkanBuffer::~VulkanBuffer()
{
	const VkDevice vkDevice = this->m_device->GetVkDevice();

	if (this->m_memory)
	{
		vkFreeMemory(vkDevice, this->m_memory, nullptr);
	}

	if (this->m_buffer)
	{
		vkDestroyBuffer(vkDevice, this->m_buffer, nullptr);
	}
}

/**
 * Creates the Vulkan buffer
 *
 * @param createInfo Buffer create info
 */
void VulkanBuffer::Create(const BufferCreateInfo &createInfo, const String &debugName)
{
	const VkDevice vkDevice = this->m_device->GetVkDevice();
	this->m_bufferType = createInfo.type;
	this->m_bufferUsage = createInfo.usage;

	this->m_size = static_cast<VkDeviceSize>(createInfo.nSize);

	/* Buffer creation */
	VkBufferCreateInfo bufferInfo = {};
	bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
	bufferInfo.size = this->m_size;
	bufferInfo.sharingMode = VulkanHelpers::ConvertSharingMode(createInfo.sharingMode);
	bufferInfo.usage = ConvertBufferUsage(createInfo.usage);
	bufferInfo.flags = ConvertBufferFlags(createInfo.flags);

	VK_CHECK(vkCreateBuffer(vkDevice, &bufferInfo, nullptr, &this->m_buffer), "Failed creating a buffer");

	/* Query buffer memory requirements */
	VkMemoryRequirements memReqs = {};
	vkGetBufferMemoryRequirements(vkDevice, this->m_buffer, &memReqs);

	/*
		Select memory properties
		depending on the buffer type

		TODO: Contemplate CPU non-visible
		storage buffers
	*/
	VkMemoryPropertyFlags memProps = 0;
	switch (createInfo.type)
	{
	case EBufferType::VERTEX_BUFFER:
	case EBufferType::INDEX_BUFFER:
		memProps |= VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
		break;
	case EBufferType::STAGING_BUFFER:
		memProps |= VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT;
		memProps |= VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
		memProps |= VK_MEMORY_PROPERTY_HOST_CACHED_BIT;
		break;
	case EBufferType::UNIFORM_BUFFER:
	case EBufferType::STORAGE_BUFFER:
		memProps |= VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT;
		memProps |= VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
		break;
	default:
		Logger::Debug("VulkanBuffer::Create: Unknown buffer type");
		return;
	}

	VkMemoryAllocateInfo allocInfo = {};
	allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
	allocInfo.allocationSize = memReqs.size;
	allocInfo.memoryTypeIndex = this->m_device->FindMemoryType(memReqs.memoryTypeBits, memProps);
	
	if (createInfo.allocFlags.flags != EAllocateFlags::NONE)
	{
		VkMemoryAllocateFlagsInfo allocationFlags = {};
		allocationFlags.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO;
		allocationFlags.deviceMask = createInfo.allocFlags.deviceMask;
		allocationFlags.flags = ConvertMemoryAllocationFlags(createInfo.allocFlags.flags);
		
		allocInfo.pNext = &allocationFlags;
	}

	VK_CHECK(vkAllocateMemory(vkDevice, &allocInfo, nullptr, &this->m_memory), "Failed allocating buffer memory");
	VK_CHECK(vkBindBufferMemory(vkDevice, this->m_buffer, this->m_memory, 0), "Failed binding buffer memory");

	const bool bSupportsBDA = m_device->SupportsBufferDeviceAddress();
	if ((createInfo.usage & EBufferUsage::SHADER_DEVICE_ADDRESS) != EBufferUsage::NONE 
		&& (createInfo.allocFlags.flags & EAllocateFlags::ALLOCATE_DEVICE_ADDRESS) != EAllocateFlags::NONE)
	{
		ASSERT_DESC(bSupportsBDA, "Device doesn't support buffer device address");
		VkBufferDeviceAddressInfo addressInfo = {};
		addressInfo.sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO;
		addressInfo.buffer = m_buffer;

		m_gpuAddress = vkGetBufferDeviceAddress(vkDevice, &addressInfo);
	}

	/*
		Copy data to buffer

		If buffer type is staging
		buffer, we'll copy directly
		to the buffer.

		If it's not, we'll create a
		staging buffer and copy to it.
	*/
	void *pMap = nullptr;
	if (createInfo.pcData != nullptr && createInfo.nSize > 0)
	{
		if (createInfo.type == EBufferType::STAGING_BUFFER)
		{
			vkMapMemory(vkDevice, this->m_memory, 0, this->m_size, 0, &pMap);

			memcpy(pMap, createInfo.pcData, createInfo.nSize);

			vkUnmapMemory(vkDevice, this->m_memory);
		}
		else
		{
			/* Store buffer usage */
			VkBufferUsageFlags bufferUsage = bufferInfo.usage;

			/* Create a new staging buffer */
			BufferCreateInfo stagingInfo = {};
			stagingInfo.pcData = createInfo.pcData;
			stagingInfo.nSize = createInfo.nSize;
			stagingInfo.sharingMode = ESharingMode::EXCLUSIVE;
			stagingInfo.type = EBufferType::STAGING_BUFFER;
			stagingInfo.usage = EBufferUsage::TRANSFER_SRC;

			Ref<GPUBuffer> stagingBuffer = this->m_device->CreateBuffer(stagingInfo);

			VkBufferMemoryBarrier barrier = {};
			barrier.sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER;
			barrier.buffer = this->m_buffer;
			barrier.srcAccessMask = 0;
			barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
			barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
			barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
			barrier.offset = 0;
			barrier.size = VK_WHOLE_SIZE;

			Ref<CommandBuffer> cmdBuff = this->m_device->BeginSingleTimeCommandBuffer();

			/* Barrier before the transfer */
			vkCmdPipelineBarrier(
				cmdBuff.As<VulkanCommandBuffer>()->GetVkCommandBuffer(),
				VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
				VK_PIPELINE_STAGE_TRANSFER_BIT,
				0,
				0, nullptr,
				1, &barrier,
				0, nullptr);

			/* Copy staging buffer to buffer */
			VkBufferCopy copyRegion = {};
			copyRegion.srcOffset = 0;
			copyRegion.dstOffset = 0;
			copyRegion.size = createInfo.nSize;

			vkCmdCopyBuffer(
				cmdBuff.As<VulkanCommandBuffer>()->GetVkCommandBuffer(),
				stagingBuffer.As<VulkanBuffer>()->GetVkBuffer(),
				this->m_buffer,
				1,
				&copyRegion);

			/* Barrier after the transfer */
			VkAccessFlags dstAccess;
			VkPipelineStageFlags dstStage;

			GetBarrierInfoFromUsage(bufferUsage, dstAccess, dstStage);

			barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
			barrier.dstAccessMask = dstAccess;

			vkCmdPipelineBarrier(
				cmdBuff.As<VulkanCommandBuffer>()->GetVkCommandBuffer(),
				VK_PIPELINE_STAGE_TRANSFER_BIT,
				dstStage,
				0,
				0, nullptr,
				1, &barrier,
				0, nullptr);

			this->m_device->EndSingleTimeCommandBuffer(cmdBuff);
		}
	}

	pMap = nullptr;

	/*VK_SET_NAME(
		this->m_device->GetVkDevice(),
		VK_OBJECT_TYPE_BUFFER,
		reinterpret_cast<uint64_t>(this->m_buffer),
		debugName
	);*/
}

/**
 * Maps the buffer to CPU
 *
 * @returns A pointer to the map
 */
void *
VulkanBuffer::Map()
{
	void *pMap = nullptr;

	vkMapMemory(this->m_device->GetVkDevice(), this->m_memory, 0, this->m_size, 0, &pMap);

	return pMap;
}

/**
 * Copies a buffer to this buffer
 *
 * @param srcBuff Source buffer
 * @param nSize Size of the buffer
 */
void VulkanBuffer::CopyBuffer(Ref<GPUBuffer> srcBuff, uint32_t nSize, uint32_t nOffset)
{
	const VkBuffer vkBuff = srcBuff.As<VulkanBuffer>()->GetVkBuffer();

	Ref<CommandBuffer> cmdBuff = this->m_device->BeginSingleTimeCommandBuffer();

	VkBufferCopy copy = {};
	copy.srcOffset = 0;
	copy.dstOffset = nOffset;
	copy.size = nSize;

	VkBufferUsageFlags bufferUsage = ConvertBufferUsage(this->m_bufferUsage);

	VkAccessFlags srcAccess;
	VkPipelineStageFlags srcStage;

	GetBarrierInfoFromUsage(bufferUsage, srcAccess, srcStage);

	VkBufferMemoryBarrier barrier = {};
	barrier.sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER;
	barrier.buffer = this->m_buffer;
	barrier.srcAccessMask = srcAccess;
	barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
	barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
	barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
	barrier.size = VK_WHOLE_SIZE;
	barrier.offset = 0;

	vkCmdPipelineBarrier(
		cmdBuff.As<VulkanCommandBuffer>()->GetVkCommandBuffer(),
		srcStage,
		VK_PIPELINE_STAGE_TRANSFER_BIT,
		0,
		0, nullptr,
		1, &barrier,
		0, nullptr);

	vkCmdCopyBuffer(
		cmdBuff.As<VulkanCommandBuffer>()->GetVkCommandBuffer(),
		vkBuff,
		this->m_buffer,
		1, &copy);

	barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
	barrier.dstAccessMask = srcAccess;

	vkCmdPipelineBarrier(
		cmdBuff.As<VulkanCommandBuffer>()->GetVkCommandBuffer(),
		VK_PIPELINE_STAGE_TRANSFER_BIT,
		srcStage,
		0,
		0, nullptr,
		1, &barrier,
		0, nullptr);

	this->m_device->EndSingleTimeCommandBuffer(cmdBuff);
}

/**
 * Unmaps the buffer
 */
void VulkanBuffer::Unmap()
{
	vkUnmapMemory(this->m_device->GetVkDevice(), this->m_memory);
}

u64 VulkanBuffer::GetGPUVirtualAddress() const
{
	return m_gpuAddress;
}