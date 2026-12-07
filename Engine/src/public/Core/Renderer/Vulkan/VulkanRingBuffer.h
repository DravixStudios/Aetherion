#pragma once
#include "Core/Renderer/GPURingBuffer.h"
#include "Core/Containers.h"

#include "Core/Renderer/Vulkan/VulkanDevice.h"

#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>
#include <spdlog/spdlog.h>

#include <algorithm>

class VulkanRingBuffer : public GPURingBuffer {
public:
	using Ptr = Ref<VulkanRingBuffer>;

	explicit VulkanRingBuffer(Ref<VulkanDevice> device);
	~VulkanRingBuffer() override;

	void Create(const RingBufferCreateInfo& createInfo, bool bPersistentlyMapped = true) override;
	void* Allocate(u32 nDataSize, u32& outOffset) override;
	u32 Align(u32 nValue, u32 nAlignment) override;
	void Reset(u32 nImageIndex) override;

	u32 GetPerFrameSize() const { return this->m_nPerFrameSize; }
	u32 GetOffset() const { return this->m_nOffset; }

	u64 GetSize() const override { return this->m_nBufferSize; }

	static Ptr
	CreateShared(Ref<VulkanDevice> device) {
		return CreateRef<VulkanRingBuffer>(device);
	}
private:
	Ref<VulkanDevice> m_device;

	u32 m_nOffset;

	void* pMap;
};