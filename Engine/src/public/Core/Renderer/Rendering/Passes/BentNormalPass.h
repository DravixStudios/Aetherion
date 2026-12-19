#pragma once
#include "Core/Renderer/Rendering/GBuffer/GBufferLayout.h"
#include "Core/Renderer/Rendering/Passes/BasePass.h"
#include "Core/Renderer/Rendering/RenderGraphBuilder.h"

class BentNormalPass : public BasePass
{
public:
  void Init(Ref<Device> device) override;
  void Init(Ref<Device> device, uint32_t nFramesInFlight);
  void SetupNode(RenderGraphBuilder &builder) override;
  void Execute(Ref<GraphicsContext> context, RenderGraphContext &graphCtx,
               uint32_t nImgIdx) override;
  void SetInput(TextureHandle normal, TextureHandle depth);
  void SetOutput(TextureHandle bentNormal);

  void SetCameraData(GPUMath::Mat4 view, GPUMath::Mat4 projection);

  TextureHandle GetOutput() const
  {
    return this->m_output;
  }

  void SetScreenQuad(Ref<GPUBuffer> sqVBO, Ref<GPUBuffer> sqIBO,
                     uint32_t nIndexCount);

  void SetSampleCount(ESampleCount sampleCount)
  {
    this->m_sampleCount = sampleCount;
  }
  ESampleCount GetSampleCount() const
  {
    return this->m_sampleCount;
  }

private:
  struct CameraData
  {
    GPUMath::Mat4 inverseView;
    GPUMath::Mat4 inverseProjection;
    GPUMath::Mat4 projection;
    float radius = .5f;
  };

  void CreatePipeline();

  void CreateDescriptors();

  struct Input
  {
    TextureHandle normal;
    TextureHandle depth;
  };

  Input m_input;

  TextureHandle m_output;

  Ref<Pipeline> m_pipeline;
  Ref<PipelineLayout> m_layout;
  Ref<Sampler> m_sampler;

  Vector<Ref<DescriptorSet>> m_descriptorSets;
  Ref<DescriptorSetLayout> m_setLayout;
  Ref<DescriptorPool> m_pool;

  Ref<DescriptorSet> m_cameraSet;
  Ref<DescriptorSetLayout> m_cameraSetLayout;
  Ref<DescriptorPool> m_cameraPool;

  Ref<GPURingBuffer> m_cameraBuff;

  Ref<RenderPass> m_renderPass;

  Ref<GPUBuffer> m_sqVBO;
  Ref<GPUBuffer> m_sqIBO;
  uint32_t m_nIndexCount = 0;

  uint32_t m_nFramesInFlight;

  GPUMath::Mat4 m_view = GPUMath::Mat4::Identity();
  GPUMath::Mat4 m_projection = GPUMath::Mat4::Identity();

  ESampleCount m_sampleCount = ESampleCount::SAMPLE_1;
};