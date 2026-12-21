#include "Core/Renderer/Rendering/GBuffer/GBufferManager.h"

/**
 * G-Buffer manager initialization
 *
 * @param device Logical device
 * @param nWidth Width
 * @param nHeight Height
 */
void GBufferManager::Init(Ref<Device> device, uint32_t nWidth, uint32_t nHeight)
{
  m_device = device;
  m_nWidth = nWidth;
  m_nHeight = nHeight;

  m_isMultiSampled = m_samples != ESampleCount::SAMPLE_1;
}

/**
 * Resizes G-Buffer dimensions
 */
void GBufferManager::Resize(uint32_t nWidth, uint32_t nHeight)
{
  if (m_nWidth == nWidth && m_nHeight == nHeight)
    return;

  m_nWidth = nWidth;
  m_nHeight = nHeight;

  CreateTextures();
  CreateDescriptors();
}

Ref<GPUTexture> GBufferManager::CreateTexture(GPUFormat format,
                                              ETextureUsage usage,
                                              ESampleCount samples)
{
  TextureCreateInfo info = {};
  info.imageType = ETextureDimensions::TYPE_2D;
  info.format = format;
  info.extent = {m_nWidth, m_nHeight, 1};
  info.nMipLevels = 1;
  info.nArrayLayers = 1;
  info.samples = m_samples;
  info.tiling = ETextureTiling::OPTIMAL;
  info.usage = usage;

  return m_device->CreateTexture(info);
}

Ref<ImageView> GBufferManager::CreateImageView(Ref<GPUTexture> texture,
                                               GPUFormat format, bool bIsDepth)
{
  ImageViewCreateInfo info = {};
  info.image = texture;
  info.viewType = EImageViewType::TYPE_2D;
  info.format = format;
  info.subresourceRange.aspectMask =
      bIsDepth ? EImageAspect::DEPTH : EImageAspect::COLOR;
  info.subresourceRange.nLevelCount = 1;
  info.subresourceRange.nBaseMipLevel = 0;
  info.subresourceRange.nLayerCount = 1;
  info.subresourceRange.nBaseArrayLayer = 0;

  return m_device->CreateImageView(info);
}

/**
 * Creates G-Buffer resources
 */
void GBufferManager::CreateTextures()
{
  const ETextureUsage colorUsage =
      ETextureUsage::COLOR_ATTACHMENT | ETextureUsage::SAMPLED;
  const ETextureUsage depthUsage =
      ETextureUsage::DEPTH_STENCIL_ATTACHMENT | ETextureUsage::SAMPLED;

  m_albedo =
      CreateTexture(GBufferLayout::ALBEDO, colorUsage, m_samples);
  m_normal =
      CreateTexture(GBufferLayout::NORMAL, colorUsage, m_samples);
  m_orm =
      CreateTexture(GBufferLayout::ORM, colorUsage, m_samples);
  m_emissive =
      CreateTexture(GBufferLayout::EMISSIVE, colorUsage, m_samples);
  m_bentNormal =
      CreateTexture(GBufferLayout::BENT_NORMAL, colorUsage);
  m_depth =
      CreateTexture(GBufferLayout::DEPTH, depthUsage, m_samples);

  m_albedoView =
      CreateImageView(m_albedo, GBufferLayout::ALBEDO);
  m_normalView =
      CreateImageView(m_normal, GBufferLayout::NORMAL);
  m_ormView = CreateImageView(m_orm, GBufferLayout::ORM);
  m_emissiveView =
      CreateImageView(m_emissive, GBufferLayout::EMISSIVE);
  m_bentNormalView =
      CreateImageView(m_bentNormal, GBufferLayout::BENT_NORMAL);
  m_depthView =
      CreateImageView(m_depth, GBufferLayout::DEPTH, true);
}

/**
 * Creates G-Buffer descriptors
 */
void GBufferManager::CreateDescriptors()
{
  if (m_readSet)
  {
    m_readSet = Ref<DescriptorSet>();
    m_pool = Ref<DescriptorPool>();
    m_readLayout = Ref<DescriptorSetLayout>();
    m_sampler = Ref<Sampler>();
  }

  /* Create sampler */
  SamplerCreateInfo samplerInfo = {};
  samplerInfo.magFilter = EFilter::LINEAR;
  samplerInfo.minFilter = EFilter::LINEAR;
  samplerInfo.mipmapMode = EMipmapMode::MIPMAP_MODE_LINEAR;
  samplerInfo.addressModeU = EAddressMode::CLAMP_TO_EDGE;
  samplerInfo.addressModeV = EAddressMode::CLAMP_TO_EDGE;
  samplerInfo.addressModeW = EAddressMode::CLAMP_TO_EDGE;
  samplerInfo.bAnisotropyEnable = false;

  m_sampler = m_device->CreateSampler(samplerInfo);

  DescriptorSetLayoutCreateInfo layoutInfo = {};
  layoutInfo.bindings = {
      {0, EDescriptorType::COMBINED_IMAGE_SAMPLER, 5, EShaderStage::FRAGMENT},
      {5, EDescriptorType::COMBINED_IMAGE_SAMPLER, 1, EShaderStage::FRAGMENT},
  };

  m_readLayout = m_device->CreateDescriptorSetLayout(layoutInfo);

  /* Create descriptor pool */
  DescriptorPoolCreateInfo poolInfo = {};
  poolInfo.nMaxSets = 1;
  poolInfo.poolSizes = {{EDescriptorType::COMBINED_IMAGE_SAMPLER, 6}};

  m_pool = m_device->CreateDescriptorPool(poolInfo);

  /* Create descriptor set */
  m_readSet =
      m_device->CreateDescriptorSet(m_pool, m_readLayout);

  /* Write descriptors */
  Vector<DescriptorImageInfo> gbufferInfos = {
      {m_albedo, m_albedoView, m_sampler,
       EDescriptorType::COMBINED_IMAGE_SAMPLER},
      {m_normal, m_normalView, m_sampler,
       EDescriptorType::COMBINED_IMAGE_SAMPLER},
      {m_orm, m_ormView, m_sampler,
       EDescriptorType::COMBINED_IMAGE_SAMPLER},
      {m_emissive, m_emissiveView, m_sampler,
       EDescriptorType::COMBINED_IMAGE_SAMPLER},
      {m_bentNormal, m_bentNormalView, m_sampler,
       EDescriptorType::COMBINED_IMAGE_SAMPLER},
  };
  m_readSet->WriteTextures(0, 0, gbufferInfos);

  DescriptorImageInfo depthInfo = {m_depth, m_depthView,
                                   m_sampler,
                                   EDescriptorType::COMBINED_IMAGE_SAMPLER};
  m_readSet->WriteTexture(5, 0, depthInfo);

  m_readSet->UpdateWrites();
}