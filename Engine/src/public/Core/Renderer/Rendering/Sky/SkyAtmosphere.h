#pragma once
#include "Core/Containers.h"
#include "Core/Renderer/DescriptorPool.h"
#include "Core/Renderer/DescriptorSet.h"
#include "Core/Renderer/DescriptorSetLayout.h"
#include "Core/Renderer/Device.h"
#include "Core/Renderer/GPUBuffer.h"
#include "Core/Renderer/GPURingBuffer.h"
#include "Core/Renderer/GPUTexture.h"
#include "Core/Renderer/GraphicsContext.h"
#include "Core/Renderer/ImageView.h"
#include "Core/Renderer/Pipeline.h"
#include "Core/Renderer/PipelineLayout.h"

static constexpr uint32_t SKYBOX_FACE_SIZE = 1024;

class SkyAtmosphere
{
public:
  ~SkyAtmosphere() = default;

  void Init(Ref<Device> device, uint32_t nFramesInFlight);
  void Update(Ref<GraphicsContext> context, uint32_t nFrameIdx);

  void SetSunDirection(const Vector3 &sunDir);
  void SetViewProjection(const GPUMath::Mat4 &view, const GPUMath::Mat4 &proj);

  Ref<GPUTexture> GetSkyboxTexture() const
  {
    return m_skybox;
  }
  Ref<ImageView> GetSkyboxView() const
  {
    return m_skyboxView;
  }

private:
  struct CameraData
  {
    GPUMath::Mat4 view;
    GPUMath::Mat4 proj;
  };

  struct SunData
  {
    Vector3 sunDir;
    float sunHeight;
  };

  Ref<Device> m_device;
  uint32_t m_nFramesInFlight = 0;

  Vector3 m_sunDir = Vector3(0.f, 1.f, 0.f);

  GPUMath::Mat4 m_view = GPUMath::Mat4::Identity();
  GPUMath::Mat4 m_proj = GPUMath::Mat4::Identity();

  Ref<GPUBuffer> m_cubeVBO;
  Ref<GPUBuffer> m_cubeIBO;
  uint32_t m_nIndexCount = 0;

  Ref<GPURingBuffer> m_sunDataBuff;
  Ref<GPURingBuffer> m_camDataBuff;

  Ref<DescriptorSet> m_camSet;
  Ref<DescriptorSetLayout> m_camSetLayout;
  Ref<DescriptorPool> m_camPool;

  Ref<DescriptorSet> m_sunSet;
  Ref<DescriptorSetLayout> m_sunSetLayout;
  Ref<DescriptorPool> m_sunPool;

  Ref<Pipeline> m_pipeline;
  Ref<PipelineLayout> m_pipelineLayout;

  Ref<GPUTexture> m_skybox;
  Ref<ImageView> m_skyboxView;

  Ref<RenderPass> m_renderPass;
  Vector<Ref<Framebuffer>> m_framebuffers;
  Vector<Ref<ImageView>> m_imageViews;

  void CreateResources();
  void CreateDescriptors();
  void CreatePipeline();
};