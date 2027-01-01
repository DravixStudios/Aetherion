#pragma once
#include "Core/Renderer/Rendering/Passes/BasePass.h"
#include "Core/Renderer/Rendering/RenderGraphBuilder.h"

class SkyboxPass : public BasePass
{
  public:
	struct Input
	{
		TextureHandle depth;
		TextureHandle hdrOutput;
	};

	struct SkyboxCamera
	{
		GPUMath::Mat4 inverseView;
		GPUMath::Mat4 inverseProj;
		Vector3 camPos;
		uint32_t nSampleCount;
	};

	struct SkyboxPushConstant
	{
		uint32_t nSampleCount;
	};

	void Init(Ref<Device> device) override;
	void Init(Ref<Device> device, uint32_t nFramesInFlight);
	void SetupNode(RenderGraphBuilder &builder) override;
	void Execute(Ref<GraphicsContext> context, RenderGraphContext &graphCtx, uint32_t nFrameIndex = 0) override;

	void SetInput(const Input &input)
	{
		this->m_input = input;
	}

	void SetSkyboxData(
		Ref<DescriptorHeap> shaderHeap,
		Ref<DescriptorHeap> samplerHeap,
		const DescriptorAllocation skyboxAlloc,
		const DescriptorAllocation depthAlloc,
		const DescriptorAllocation cubeSamplerAlloc,
		Ref<GPUBuffer> vertexBuffer,
		Ref<GPUBuffer> indexBuffer,
		uint32_t nIndexCount);

	Ref<DescriptorHeap> GetSRVHeap()
	{
		return m_shaderHeap;
	}

	Ref<PipelineLayout> GetPipelineLayout() const
	{
		return this->m_pipelineLayout;
	}

	void SetSampleCount(ESampleCount sampleCount)
	{
		this->m_sampleCount = sampleCount;
	}
	ESampleCount GetSampleCount() const
	{
		return this->m_sampleCount;
	}

  private:
	Input m_input;

	Ref<Device> m_device;
	Ref<GPUBuffer> m_vertexBuffer;
	Ref<GPUBuffer> m_indexBuffer;

	Ref<Pipeline> m_pipeline;
	Ref<PipelineLayout> m_pipelineLayout;

	Ref<RenderPass> m_compatRenderPass;

	uint32_t m_nIndexCount = 0;

	Ref<DescriptorSet> m_skyboxSet;
	Ref<DescriptorSetLayout> m_skyboxSetLayout;

	Ref<GPURingBuffer> m_camBuff;

	Ref<DescriptorSet> m_camSet;
	Ref<DescriptorSetLayout> m_camSetLayout;
	Ref<DescriptorPool> m_camPool;

	Ref<DescriptorHeap> m_shaderHeap;
	Ref<DescriptorHeap> m_samplerHeap;

	DescriptorAllocation m_skyboxAlloc;
	DescriptorAllocation m_depthAlloc;
	DescriptorAllocation m_cubeSamplerAlloc;
	Vector<DescriptorAllocation> m_cameraAllocs;

	void CreateDescriptors();
	void CreatePipeline();

	GPUMath::Mat4 m_view;
	GPUMath::Mat4 m_proj;
	Vector3 m_cameraPosition;

	uint32_t m_nFramesInFlight;

	ESampleCount m_sampleCount = ESampleCount::SAMPLE_1;

  public:
	void UpdateCamera(const GPUMath::Mat4 &view, const GPUMath::Mat4 &proj, const Vector3 &cameraPos)
	{
		this->m_view = view;
		this->m_proj = proj;
		this->m_cameraPosition = cameraPos;
	}
};