#pragma once
#include "Core/Renderer/Rendering/DebugViewDefs.h"
#include "Core/Renderer/Rendering/Passes/BasePass.h"
#include "Core/Renderer/Rendering/Passes/GBufferPass.h"

class LightingPass : public BasePass
{
public:
  struct Input
  {
    TextureHandle albedo;
    TextureHandle normal;
    TextureHandle orm;
    TextureHandle emissive;
    TextureHandle depth;
  };

  struct Output
  {
    TextureHandle hdrOutput;
    TextureHandle bloomThreshold;
  };

  struct LightingPushConstants
  {
    GPUMath::Mat4 invViewProjection;
    Vector4 cameraPosition;
    Vector3 sunDirection;
    float sunIntensity;
    uint32_t debugView;
    uint32_t sampleCount;
  };

  void Init(Ref<Device> device) override;
  void Init(Ref<Device> device, uint32_t nFramesInFlight);
  void SetupNode(RenderGraphBuilder &builder) override;
  void Execute(Ref<GraphicsContext> context, RenderGraphContext &graphCtx,
               uint32_t nFrameIndex = 0) override;

  void SetInput(const GBufferPass::Output &gbOutput);
  void SetGBufferDescriptorSet(Ref<DescriptorSet> set);
  void SetLightData(Ref<ImageView> irradiance, Ref<ImageView> prefilter,
                    Ref<ImageView> brdf, Ref<GPUBuffer> vertexBuffer,
                    Ref<GPUBuffer> indexBuffer, Ref<Sampler> cubeSampler,
                    Ref<Sampler> linearSampler, uint32_t nIndexCount);

  void SetCameraData(const Vector3 &position,
                     const GPUMath::Mat4 &invViewProjection);

  void SetShadowData(Ref<GPUTexture> shadowArray,
                     Ref<ImageView> shadowArrayView, Ref<Sampler> shadowSampler,
                     Ref<GPURingBuffer> cascadeBuff);

  void SetSunData(const Vector3 &sunDirection, float sunIntensity);

  void SetDebugView(EDebugViewType type, DebugView view)
  {
    this->m_debugViewType = type;
    this->m_debugView = view;
  }

  void SetSampleCount(ESampleCount sampleCount)
  {
    this->m_sampleCount = sampleCount;
  }
  bool IsMultiSampled() const
  {
    return this->m_sampleCount != ESampleCount::SAMPLE_1;
  }

  Output GetOutput() const
  {
    return this->m_output;
  }

private:
  Input m_input;
  Output m_output;
  Ref<DescriptorSet> m_gbufferSet;

  Ref<ImageView> m_irradiance;
  Ref<ImageView> m_prefilter;
  Ref<ImageView> m_brdf;

  Ref<DescriptorSetLayout> m_lightSetLayout;
  Ref<DescriptorPool> m_lightPool;
  Ref<DescriptorSet> m_lightSet;

  Ref<GPUBuffer> m_vertexBuffer;
  Ref<GPUBuffer> m_indexBuffer;
  uint32_t m_nIndexCount = 0;

  Ref<Sampler> m_cubeSampler;
  Ref<Sampler> m_linearSampler;

  uint32_t m_nFramesInFlight = 0;
  Vector3 m_cameraPosition;
  GPUMath::Mat4 m_invViewProjection;

  Ref<GPUTexture> m_shadowArray;
  Ref<ImageView> m_shadowArrayView;
  Ref<Sampler> m_shadowSampler;

  Ref<GPURingBuffer> m_cascadeBuff;

  Ref<DescriptorSetLayout> m_shadowSetLayout;
  Ref<DescriptorSet> m_shadowSet;
  Ref<DescriptorPool> m_shadowPool;

  Vector3 m_sunDirection = Vector3(1.f);
  float m_sunIntensity = 0.f;

  EDebugViewType m_debugViewType = EDebugViewType::DEFAULT;
  DebugView m_debugView = DEFAULT_VIEW;

  ESampleCount m_sampleCount = ESampleCount::SAMPLE_1;

  void CreateDescriptorSet();
  void CreateShadowDescriptors();
  void CreatePipeline();
};