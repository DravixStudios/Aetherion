#pragma once
#include "Core/Renderer/Rendering/Passes/BasePass.h"
#include "Core/Renderer/Rendering/RenderGraphBuilder.h"
#include "Core/Renderer/Rendering/GraphNode.h"

/**
* Tonemap pass
*/
class TonemapPass : public BasePass {
public:
	struct Input {
		TextureHandle hdrInput;
		TextureHandle emissiveInput;
	};

	struct TonemapPushConstants {
		u32 nSampleCount;
	};

	void Init(Ref<Device> device) override;
	void Init(Ref<Device> device, Ref<Swapchain> swapchain, u32 nFramesInFlight);

	void SetupNode(RenderGraphBuilder& builder) override;

	void Execute(
		Ref<GraphicsContext> context,
		RenderGraphContext& graphCtx,
		u32 nFrameIndex = 0
	) override;

	/**
	* Sets the input HDR image
	* 
	* @param input Input HDR image
	*/
	void SetInput(TextureHandle hdrInput, TextureHandle emissiveInput);

	/**
	* Get tonemap pass output
	* 
	* @returns Tonemap pass output texture handle
	*/
	TextureHandle GetOutput() const { return this->m_output; }

	/**
	* Sets the screen quad data
	* 
	* @param vertexBuffer Vertex buffer
	* @param indexBuffer Index buffer
	* @param nIndexCount Index count
	*/
	void SetScreenQuad(Ref<GPUBuffer> vertexBuffer, Ref<GPUBuffer> indexBuffer, u32 nIndexCount);

private:
	void CreatePipeline(GPUFormat format);
	void CreateDescriptorSets();
	void UpdateDescriptorSet(u32 nFrameIndex, Ref<ImageView> hdrView, Ref<ImageView> emissiveView);

	Input m_input;
	TextureHandle m_output;

	Ref<DescriptorSetLayout> m_setLayout;
	Ref<DescriptorPool> m_pool;
	Vector<Ref<DescriptorSet>> m_sets;
	u32 m_nFramesInFlight = 0;

	Ref<Sampler> m_sampler; 

	Ref<GPUBuffer> m_vertexBuffer;
	Ref<GPUBuffer> m_indexBuffer;
	u32 m_nIndexCount = 0;

	Ref<RenderPass> m_compatRenderPass;
};
