#include "Core/Renderer/D3D12/D3D12Device.h"

Ref<CommandPool> D3D12Device::CreateCommandPool(const CommandPoolCreateInfo& createInfo, EQueueType queueType = EQueueType::GRAPHICS)
{
	return nullptr;
}

Ref<GraphicsContext> D3D12Device::CreateContext(Ref<CommandPool>& commandPool)
{
	return nullptr;
}


Ref<PipelineLayout> D3D12Device::CreatePipelineLayout(const PipelineLayoutCreateInfo& createInfo)
{
	return nullptr;
}

Ref<Pipeline> D3D12Device::CreateGraphicsPipeline(const GraphicsPipelineCreateInfo& createInfo)
{
	return nullptr;
}
Ref<Pipeline> D3D12Device::CreateComputePipeline(const ComputePipelineCreateInfo& createInfo) 
{
	return nullptr;
}

Ref<CommandBuffer> D3D12Device::BeginSingleTimeCommandBuffer()
{
	return nullptr;
}

void D3D12Device::EndSingleTimeCommandBuffer(Ref<CommandBuffer> commandBuffer)
{
	
}

void D3D12Device::GetLimits(
	uint32_t& nMaxUniformBufferRange,
	uint32_t& nMaxStorageBufferRange,
	uint32_t& nMaxPushConstantSize,
	uint32_t& nMaxBoundDescriptorSets) const
{

}

const char* D3D12Device::GetDeviceName() const
{
	return nullptr;
}

bool D3D12Device::HasStencilComponent(GPUFormat format)
{
	return false;
}

void D3D12Device::TransitionLayout(
	Ref<GPUTexture> image, GPUFormat format,
	EImageLayout oldLayout, EImageLayout newLayout,
	uint32_t nLayerCount = 1, uint32_t nBaseMipLevel = 0,
	uint32_t nBaseArrayLayer = 0)
{
	
}

Ref<Swapchain> D3D12Device::CreateSwapchain(const SwapchainCreateInfo& createInfo)
{
	return nullptr;
}

Ref<RenderPass> D3D12Device::CreateRenderPass(const RenderPassCreateInfo& createInfo)
{
	return nullptr;
}

Ref<GPUBuffer> D3D12Device::CreateBuffer(const BufferCreateInfo& createInfo)
{
	return nullptr;
}

Ref<GPURingBuffer> D3D12Device::CreateRingBuffer(const RingBufferCreateInfo& createInfo, bool persistentlyMapped = true)
{
	return nullptr;
}

Ref<GPUTexture> D3D12Device::CreateTexture(const TextureCreateInfo& createInfo)
{
	return nullptr;
}

Ref<ImageView> D3D12Device::CreateImageView(const ImageViewCreateInfo& createInfo)
{
	return nullptr;
}

Ref<Framebuffer> D3D12Device::CreateFramebuffer(const FramebufferCreateInfo& createInfo)
{
	return nullptr;
}

Ref<Sampler> D3D12Device::CreateSampler(const SamplerCreateInfo& createInfo)
{
	return nullptr;
}

Ref<DescriptorPool> D3D12Device::CreateDescriptorPool(const DescriptorPoolCreateInfo& createInfo)
{
	return nullptr;
}

Ref<DescriptorSetLayout> D3D12Device::CreateDescriptorSetLayout(const DescriptorSetLayoutCreateInfo& createInfo) 
{
	return nullptr;
}

Ref<DescriptorSet> D3D12Device::CreateDescriptorSet(Ref<DescriptorPool> pool, Ref<DescriptorSetLayout> layout)
{
	return nullptr;
}

Ref<Semaphore> D3D12Device::CreateSemaphore()
{
	return nullptr;
}

Ref<Fence> D3D12Device::CreateFence(const FenceCreateInfo& createInfo)
{
	return nullptr;
}

Ref<ImGuiImpl> D3D12Device::CreateImGui(const ImGuiImplCreateInfo& createInfo)
{
	return nullptr;
}

Ref<TextureUploader> D3D12Device::GetTextureUploader()
{
	return nullptr;
}

void D3D12Device::Submit(const SubmitInfo& submitInfo, Ref<Fence> fence)
{

}