#pragma once
#include "Core/Renderer/DescriptorHeap.h"
#include <Shared.Common.h>

// Forward declarations
class VulkanDevice;
class VulkanDescriptorSet;
class VulkanDescriptorPool;
class VulkanDescriptorSetLayout;

struct DescriptorSlot
{
	uint idx = 0;
	uint gen = 0;
	uint binding = 0;
	uint arrayElement = 0;
	EDescriptorHeapType type = EDescriptorHeapType::CBV_SRV_UAV;
	bool bAllocated = false;
	bool bWritten = false;
};

class VulkanDescriptorHeap : public DescriptorHeap
{
  public:
	static constexpr const char *CLASS_NAME = "VulkanDescriptorHeap";
	using Ptr = Ref<VulkanDescriptorHeap>;

	explicit VulkanDescriptorHeap(Ref<VulkanDevice> device);
	~VulkanDescriptorHeap() override;

	void Create(const DescriptorHeapCreateInfo &createInfo) override;

	Allocation Allocate() override;
	void Free(const Allocation &allocation) override;

	void Write(const Allocation &allocation, const CBVInfo &info) override;
	void Write(const Allocation &allocation, const SRVInfo &info) override;
	void Write(const Allocation &allocation, const UAVInfo &info) override;
	void Write(const Allocation &allocation, const SamplerInfo &info) override;

	EDescriptorHeapType GetType() const override { return m_type; }
	u32 GetCapacity() const override { return m_nMaxDescriptors; }
	u32 GetAllocatedCount() const override { return m_nAllocatedDescriptors; }
	bool IsShadervisible() const override { return m_createInfo.bShaderVisible; }
	bool IsBindless() const override { return m_bBindless; }
	void Flush() override;

	Ref<DescriptorSetLayout> GetDescriptorSetLayout() const;
	Ref<DescriptorSet> GetDescriptorSet(uint frameIndex) const;

	CPUDescriptorHandle GetCPUDescriptorHandle() const override
	{
		ASSERT(m_cpuHandle.IsValid());
		return m_cpuHandle;
	}

	GPUDescriptorHandle GetGPUDescriptorHandle() const override
	{
		ASSERT(m_gpuHandle.IsValid());
		return m_gpuHandle;
	}

	uint GetDescriptorHandleIncrement() const override
	{
		ASSERT(m_nIncrement != 0);
		return m_nIncrement;
	}

	static Ptr CreateShared(Ref<VulkanDevice> device)
	{
		return CreateRef<VulkanDescriptorHeap>(device);
	}

  private:
	void ValidateAllocation(const Allocation &allocation) const;
	void WriteBufferDescriptor(
		const Allocation &allocation,
		const DescriptorBufferInfo &bufferInfo);
	void WriteImageDescriptor(
		const Allocation &allocation,
		const DescriptorImageInfo &imageInfo);

	bool m_bBindless = false;

	Ref<VulkanDevice> m_device;
	Ref<VulkanDescriptorPool> m_pool;
	Ref<VulkanDescriptorSetLayout> m_layout;
	Vector<Ref<VulkanDescriptorSet>> m_sets;

	uint m_nFramesInFlight = 0;

	EDescriptorHeapType m_type;

	DescriptorHeapCreateInfo m_createInfo;

	uint m_nIncrement = 0;
	CPUDescriptorHandle m_cpuHandle{};
	GPUDescriptorHandle m_gpuHandle{};

	uint m_nMaxDescriptors = 0;
	uint m_nAllocatedDescriptors = 0;

	Vector<DescriptorSlot> m_slots;
	Vector<uint> m_freeSlots;

	Ref<GPUBuffer> m_gpuHandleBuffer;
	u64 *m_mappedGpuHandles = nullptr;
	u64 m_gpuHandleAddress = 0;
};