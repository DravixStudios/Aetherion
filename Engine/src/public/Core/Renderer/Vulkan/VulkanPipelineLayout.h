#pragma once
#include "Core/Renderer/PipelineLayout.h"

#include "Core/Renderer/Vulkan/VulkanDescriptorSetLayout.h"
#include "Core/Renderer/Vulkan/VulkanHelpers.h"

#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>

/*
	IMPORTANT:
		Since we've added Descriptor heaps,
		this structure shouldn't be modified
		unless we're sure that we're gonna use
		a GPU with 128+ bytes of push constants

		This could be tweakable in High/Ultra
		render settings.

	This structure specifies that we can only bind
	at the same time:

	- 8 Constant buffers
	- 8 Shader resource views
	- 8 Unordered Access views
	- 4 Samplers
*/
struct HeapPushConstants
{
	static constexpr u16 kMaxCBVBindings = 8;
	static constexpr u16 kMaxSRVBindings = 8;
	static constexpr u16 kMaxUAVBindings = 8;
	static constexpr u16 kMaxSamplerBindings = 4;

	u64 shaderIndirectionTable = 0;
	u64 samplerIndirectionTable = 0;

	u32 CBVs[kMaxCBVBindings];
	u32 SRVs[kMaxSRVBindings];
	u32 UAVs[kMaxUAVBindings];
	u32 Samplers[kMaxSamplerBindings];

	static constexpr size_t kMaxStructureSize = 128;
};
static_assert(sizeof(HeapPushConstants) <= HeapPushConstants::kMaxStructureSize);
static_assert(std::is_trivially_copyable_v<HeapPushConstants>);
static_assert(std::is_standard_layout_v<HeapPushConstants>);

class VulkanPipelineLayout : public PipelineLayout
{
  public:
	using Ptr = Ref<VulkanPipelineLayout>;

	explicit VulkanPipelineLayout(VkDevice device);
	~VulkanPipelineLayout() override;

	void Create(const PipelineLayoutCreateInfo &createInfo) override;
	void Create(VkPipelineLayout layout)
	{
		this->m_layout = layout;
	}

	VkPipelineLayout GetVkLayout() const
	{
		return this->m_layout;
	}

	bool UsesHeaps() const
	{
		return this->m_bUsesHeaps;
	}

	static Ptr
	CreateShared(VkDevice device)
	{
		return CreateRef<VulkanPipelineLayout>(device);
	}

  private:
	VkDevice m_device;
	VkPipelineLayout m_layout;
	bool m_bUsesHeaps = false;
};