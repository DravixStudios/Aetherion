#include "Core/Renderer/Vulkan/VulkanPipelineLayout.h"
#include "Core/Renderer/Vulkan/VulkanDescriptorHeap.h"

VulkanPipelineLayout::VulkanPipelineLayout(VkDevice device)
	: m_device(device), m_layout(VK_NULL_HANDLE)
{
}

VulkanPipelineLayout::~VulkanPipelineLayout()
{
	if (this->m_layout != VK_NULL_HANDLE)
	{
		vkDestroyPipelineLayout(this->m_device, this->m_layout, nullptr);
	}
}

/**
 * Creates a Vulkan pipeline layout
 *
 * @param createInfo Pipeline layout create info
 */
void VulkanPipelineLayout::Create(const PipelineLayoutCreateInfo &createInfo)
{
	Vector<Ref<DescriptorSetLayout>> layouts;
	m_bUsesHeaps = !createInfo.heaps.empty();
	if (m_bUsesHeaps)
	{
		// Keep deterministic order: set 0 = CBV_SRV_UAV, set 1 = SAMPLER
		Ref<DescriptorSetLayout> resourceLayout = nullptr;
		Ref<DescriptorSetLayout> samplerLayout = nullptr;
		for (const Ref<DescriptorHeap>& heap : createInfo.heaps)
		{
			if (!heap)
				continue;

			const Ref<VulkanDescriptorHeap> vkHeap = heap.As<VulkanDescriptorHeap>();
			if (heap->GetType() == EDescriptorHeapType::CBV_SRV_UAV)
			{
				resourceLayout = vkHeap->GetDescriptorSetLayout();
			}
			else if (heap->GetType() == EDescriptorHeapType::SAMPLER)
			{
				samplerLayout = vkHeap->GetDescriptorSetLayout();
			}
		}

		if (resourceLayout)
			layouts.push_back(resourceLayout);
		if (samplerLayout)
			layouts.push_back(samplerLayout);
	}
	// Deprecated case: Descriptor sets. Descriptor sets are deprecated since we've added descriptor heaps and should be replaced.
	else 
	{
		layouts = createInfo.setLayouts;
	}

	/* (DescriptorSetLayout -> VkDescriptorSetLayout) */
	Vector<VkDescriptorSetLayout> setLayouts;
	for (const Ref<DescriptorSetLayout> &setLayout : layouts)
	{
		Ref<VulkanDescriptorSetLayout> vkLayout = setLayout.As<VulkanDescriptorSetLayout>();

		setLayouts.push_back(vkLayout->GetVkLayout());
	}

	/* (PushConstantRange -> VkPushConstantRange) */
	Vector<VkPushConstantRange> pushConstantRanges;
	if (m_bUsesHeaps)
	{
		VkPushConstantRange range = {};
		range.offset = 0;
		range.size = sizeof(HeapPushConstants);
		range.stageFlags = VK_SHADER_STAGE_ALL;

		pushConstantRanges.push_back(range);
	}
	else
	{
		for (const PushConstantRange range : createInfo.pushConstantRanges)
		{
			VkPushConstantRange vkRange = {};
			vkRange.offset = range.nOffset;
			vkRange.size = range.nSize;
			vkRange.stageFlags = VulkanHelpers::ConvertShaderStage(range.stage);

			pushConstantRanges.push_back(vkRange);
		}
	}

	/* Pipeline layout create info */
	VkPipelineLayoutCreateInfo plInfo = {};
	plInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
	plInfo.setLayoutCount = setLayouts.size();
	plInfo.pSetLayouts = setLayouts.data();
	plInfo.pushConstantRangeCount = pushConstantRanges.size();
	plInfo.pPushConstantRanges = pushConstantRanges.data();

	VK_CHECK(
		vkCreatePipelineLayout(
			this->m_device,
			&plInfo,
			nullptr,
			&this->m_layout),
		"Failed creating pipeline layout");
}