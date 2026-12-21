#pragma once
#include "Core/Renderer/DescriptorPool.h"
#include "Core/Renderer/DescriptorSet.h"
#include "Core/Renderer/DescriptorSetLayout.h"
#include "Core/Renderer/Device.h"
#include "Core/Renderer/GPUTexture.h"
#include "Core/Renderer/ImageView.h"
#include "Core/Renderer/Rendering/GBuffer/GBufferLayout.h"
#include "Core/Renderer/Sampler.h"

class GBufferManager
{
public:
  void Init(Ref<Device> device, uint32_t nWidth, uint32_t nHeight);
  void Resize(uint32_t nWidth, uint32_t nHeight);

  Ref<GPUTexture> GetAlbedo() const
  {
    return m_albedo;
  }
  Ref<GPUTexture> GetNormal() const
  {
    return m_normal;
  }
  Ref<GPUTexture> GetORM() const
  {
    return m_orm;
  }
  Ref<GPUTexture> GetEmissive() const
  {
    return m_emissive;
  }
  Ref<GPUTexture> GetBentNormal() const
  {
    return m_bentNormal;
  }
  Ref<GPUTexture> GetDepth() const
  {
    return m_depth;
  }

  Ref<ImageView> GetAlbedoView() const
  {
    return m_albedoView;
  }
  Ref<ImageView> GetNormalView() const
  {
    return m_normalView;
  }
  Ref<ImageView> GetORMView() const
  {
    return m_ormView;
  }
  Ref<ImageView> GetEmissiveView() const
  {
    return m_emissiveView;
  }
  Ref<ImageView> GetBentNormalView() const
  {
    return m_bentNormalView;
  }
  Ref<ImageView> GetDepthView() const
  {
    return m_depthView;
  }

  Ref<DescriptorSet> GetReadDescriptorSet() const
  {
    return m_readSet;
  }
  Ref<DescriptorSetLayout> GetReadLayout() const
  {
    return m_readLayout;
  }

  uint32_t GetWidth() const
  {
    return m_nWidth;
  }
  uint32_t GetHeight() const
  {
    return m_nHeight;
  }

  void SetSamples(ESampleCount samples)
  {
    m_samples = samples;
  }
  ESampleCount GetSamples() const
  {
    return m_samples;
  }
  bool IsMultiSampled() const
  {
    return m_isMultiSampled;
  }

private:
  Ref<GPUTexture> CreateTexture(GPUFormat format, ETextureUsage usage,
                                ESampleCount samples = ESampleCount::SAMPLE_1);
  Ref<ImageView> CreateImageView(Ref<GPUTexture> texture, GPUFormat format,
                                 bool bIsDepth = false);
  void CreateTextures();
  void CreateDescriptors();

  void CreateResolveTargets();
  void CreateResolveDescriptors();

  Ref<Device> m_device;

  uint32_t m_nWidth = 0;
  uint32_t m_nHeight = 0;

  // G-Buffers
  Ref<GPUTexture> m_albedo;
  Ref<GPUTexture> m_normal;
  Ref<GPUTexture> m_orm;
  Ref<GPUTexture> m_emissive;
  Ref<GPUTexture> m_bentNormal;
  Ref<GPUTexture> m_depth;

  Ref<ImageView> m_albedoView;
  Ref<ImageView> m_normalView;
  Ref<ImageView> m_ormView;
  Ref<ImageView> m_emissiveView;
  Ref<ImageView> m_bentNormalView;
  Ref<ImageView> m_depthView;

  Ref<Sampler> m_sampler;
  Ref<DescriptorPool> m_pool;
  Ref<DescriptorSetLayout> m_readLayout;
  Ref<DescriptorSet> m_readSet;

  bool m_isMultiSampled = false;
  ESampleCount m_samples = ESampleCount::SAMPLE_1;
};