#pragma once
#include "Core/Renderer/Rendering/Passes/BasePass.h"

class CullingPass : public BasePass {
public:
	void Init(Ref<Device> device) override;
	void Init(Ref<Device> device, u32 nFramesInFlight);
	void SetupNode(RenderGraphBuilder& builder) override;
	void Execute(
		Ref<GraphicsContext> context,
		RenderGraphContext& graphCtx,
		u32 nFrameIndex = 0
	) override;

	Ref<GPURingBuffer> GetInstanceBuffer() { return this->m_instanceBuffer; }
	Ref<GPURingBuffer> GetMaterialBuffer() { return this->m_materialBuffer; }
	Ref<GPURingBuffer> GetIndirectBuffer() { return this->m_indirectBuffer; }
	Ref<GPURingBuffer> GetBatchBuffer() { return this->m_batchBuffer; }
	Ref<GPURingBuffer> GetWVPBuffer() { return this->m_wvpBuffer; }
	Ref<GPUBuffer> GetCountBuffer() { return this->m_countBuffer; }

	void SetTotalBatches(u32 nBatchCount) { this->m_nTotalBatches = nBatchCount; }
	u32 GetTotalBatches() const { return this->m_nTotalBatches; }

	void SetTotalBlocks(u32 nBlockCount) { this->m_nBlockCount = nBlockCount; }
	u32 GetBlockCount() const { return this->m_nBlockCount; }

	void SetBatchesPerBlock(u32 nBatchesPerBlock) { this->m_nMaxBatchesPerBlock = nBatchesPerBlock; }
	u32 GetMaxBatchesPerBlock() const { return this->m_nMaxBatchesPerBlock; }

	Ref<Pipeline> GetPipeline() const { return this->m_computePipeline; }
	Ref<PipelineLayout> GetPipelineLayout() const { return this->m_pipelineLayout; }

	Ref<DescriptorSetLayout> GetSetLayout() const { return this->m_setLayout; }

	void SetViewProj(const GPUMath::Mat4& viewProj) { this->m_viewProj = viewProj; }
private:
	Ref<Device> m_device;

	/* Ring buffers */
	Ref<GPURingBuffer> m_instanceBuffer;
	Ref<GPURingBuffer> m_materialBuffer;
	Ref<GPURingBuffer> m_indirectBuffer;
	Ref<GPURingBuffer> m_batchBuffer;
	Ref<GPURingBuffer> m_wvpBuffer;

	Ref<GPURingBuffer> m_frustumBuffer;

	/* Count buffer */
	Ref<GPUBuffer> m_countBuffer;

	Vector<Ref<DescriptorSet>> m_cullingSets;
	Ref<Pipeline> m_computePipeline;

	u32 m_nTotalBatches = 0;
	u32 m_nBlockCount = 0;
	u32 m_nMaxBatchesPerBlock = 0;

	Ref<DescriptorSetLayout> m_setLayout;

	u32 m_nFramesInFlight = 0;

	Vector<FrameIndirectData> m_frameData;

	Ref<DescriptorPool> m_pool;

	GPUMath::Mat4 m_viewProj = GPUMath::Mat4::Identity();

	void CreatePipeline();
	void CreateResources();
	void CreateDescriptors();

	void ExtractFrustumPlanes(const GPUMath::Mat4& viewProj, Vector4 planes[6]);
};