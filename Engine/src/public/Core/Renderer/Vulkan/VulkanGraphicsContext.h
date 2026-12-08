#pragma once
#include "Core/Renderer/GraphicsContext.h"

#include "Core/Renderer/Vulkan/VulkanHelpers.h"
#include "Core/Renderer/Vulkan/VulkanPipeline.h"
#include "Core/Renderer/Vulkan/VulkanDescriptorSet.h"
#include "Core/Renderer/Vulkan/VulkanCommandBuffer.h"

#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>

class VulkanGraphicsContext : public GraphicsContext {
public:
	using Ptr = Ref<VulkanGraphicsContext>;

	explicit VulkanGraphicsContext(Ref<VulkanCommandBuffer> commandBuffer);
	~VulkanGraphicsContext() override = default;

	void BindPipeline(Ref<Pipeline> pipeline) override;
	void BindDescriptorSets(
		u32 nFirstSet, 
		const Vector<Ref<DescriptorSet>>& sets, const Vector<u32>& dynamicOffsets = {}) override;

	void BindVertexBuffers(const Vector<Ref<GPUBuffer>>& buffers, const Vector<size_t>& offsets = {}) override;
	void BindIndexBuffer(Ref<GPUBuffer> buffer, EIndexType indexType = EIndexType::UINT16) override;

	void Draw(
		u32 nVertexCount,
		u32 nInstanceCount = 1,
		u32 nFirstVertex = 0,
		u32 nFirstInstance = 0
	) override;

	void DrawIndexed(
		u32 nIndexCount,
		u32 nInstanceCount = 1,
		u32 nFirstIndex = 0,
		u32 nVertexOffset = 0,
		u32 nFirstInstance = 0
	) override;

	void DrawIndexedIndirect(
		Ref<GPUBuffer> buffer,
		u32 nOffset,
		Ref<GPUBuffer> countBuffer,
		u32 nCountBufferOffset,
		u32 nMaxDrawCount,
		u32 nStride = 0
	) override;

	void PushConstants(
		Ref<PipelineLayout> layout,
		EShaderStage stages,
		u32 nOffsets,
		u32 nSize,
		const void* pcData
	) override;

	void SetViewport(const Viewport& viewport) override;
	void SetScissor(const Rect2D& scissor) override;

	void BeginRenderPass(const RenderPassBeginInfo& beginInfo) override;
	void EndRenderPass() override;
	void NextSubpass() override;

	void FillBuffer(Ref<GPUBuffer> buffer, u32 nOffset, u32 nSize, u32 nData) override;

	void Dispatch(u32 x, u32 y, u32 z) override;

	void BufferMemoryBarrier(Ref<GPUBuffer> buffer, EAccess srcAccess, EAccess dstAccess) override;

	void ImageBarrier(
		Ref<GPUTexture> image,
		EImageLayout oldLayout,
		EImageLayout newLayout
	) override;

	void ImageBarrier(
		Ref<GPUTexture> image,
		EImageLayout oldLayout,
		EImageLayout newLayout,
		u32 nLayerCount,
		u32 nBaseMipLevel,
		u32 nBaseArrayLayer = 0
	) override;

	Ref<CommandBuffer> GetCommandBuffer() const override { return this->m_commandBuffer.As<CommandBuffer>(); }

	void GlobalBarrier() override;

	static Ptr
	CreateShared(Ref<VulkanCommandBuffer> commandBuffer) {
		return CreateRef<VulkanGraphicsContext>(commandBuffer);
	}
private:
	Ref<VulkanCommandBuffer> m_commandBuffer;
	VkPipeline m_currentPipeline;
	VkPipelineLayout m_currentPipelineLayout;
	VkPipelineBindPoint m_currentBindPoint;
};