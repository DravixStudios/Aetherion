#include "Core/Renderer/MeshUploader.h"
#include <stb/stb_image.h>
#include <xxhash.h>

String HashToString(uint64_t hash)
{
  std::ostringstream oss;
  oss << std::hex << std::setw(16) << std::setfill('0') << hash;
  return oss.str();
}

void MeshUploader::Init(Ref<Device> device, MegaBuffer *megaBuffer,
                        Ref<DescriptorSet> bindlessSet,
                        Ref<Sampler> defaultSampler)
{
  m_device = device;
  m_megaBuffer = megaBuffer;
  m_bindlessSet = bindlessSet;
  m_defaultSampler = defaultSampler;
  m_resourceMgr = ResourceManager::GetInstance();
}

UploadedMesh MeshUploader::Upload(const MeshData &meshData)
{
  UploadedMesh result = {};

  for (auto &[idx, subData] : meshData.subMeshes)
  {
    /* Material */
    UploadedSubMeshMaterial material = {};
    material.nAlbedoIndex = QueueTextureUpload(subData.albedo);
    material.nORMIndex = QueueTextureUpload(subData.orm);
    material.nEmissiveIndex = QueueTextureUpload(subData.emissive);
    material.nNormalIndex = QueueTextureUpload(subData.normal);

    material.albedoColor =
        Vector4(subData.albedoColor.x, subData.albedoColor.y,
                subData.albedoColor.z, subData.albedoColor.w);

    material.emissiveColor =
        Vector4(subData.emissiveColor.x, subData.emissiveColor.y,
                subData.emissiveColor.z, subData.emissiveColor.w);

    material.ao = subData.ao;
    material.roughness = subData.roughness;
    material.metallic = subData.metallic;
    material.materialFlags = static_cast<uint32_t>(subData.materialFlags);

    /* SubMesh */
    UploadedSubMesh uploaded = {};
    uploaded.geometry =
        m_megaBuffer->Upload(subData.vertices, subData.indices);
    uploaded.material = material;
    uploaded.nBlockIdx = uploaded.geometry.nBlockIndex;

    result.subMeshes[idx] = uploaded;
  }

  return result;
}

/**
 * Queues a texture to upload
 *
 * @param textureData Texture pixel data
 *
 * @returns Texture index
 */
uint32_t MeshUploader::QueueTextureUpload(const TextureData &textureData)
{
  /* Check if texture has name and data */
  if (textureData.name.empty() || textureData.data.empty())
  {
    return UINT32_MAX;
  }

  const uint64_t hash =
      XXH64(textureData.data.data(), textureData.data.size(), 0);
  const String hashString = HashToString(hash);

  if (m_resourceMgr->IsTextureRegistered(hashString))
  {
    return m_resourceMgr->GetTextureIndex(hashString);
  }

  /* Retrieve texture width and height */
  int nWidth = textureData.nWidth;
  int nHeight = textureData.nHeight;
  Byte *pixels = nullptr;
  bool bNeedsFree = false;

  if (textureData.bCompressed)
  {
    int nChannels;
    pixels = stbi_load_from_memory(textureData.data.data(),
                                   static_cast<int>(textureData.data.size()),
                                   &nWidth, &nHeight, &nChannels, 4);

    if (!pixels)
    {
      Logger::Error("MeshUploader::UploadTexture: Failed to decompress: {}",
                    textureData.name);
      return UINT32_MAX;
    }

    bNeedsFree = true;
  }
  else
  {
    pixels = const_cast<Byte *>(textureData.data.data());
  }

  /* Get texture uploader */
  Ref<TextureUploader> textureUploader = m_device->GetTextureUploader();

  /* Texture create info */
  TextureCreateInfo textureInfo = {};
  textureInfo.extent.width = nWidth;
  textureInfo.extent.height = nHeight;
  textureInfo.extent.depth = 1;
  textureInfo.format = GPUFormat::RGBA8_UNORM;
  textureInfo.imageType = ETextureDimensions::TYPE_2D;
  textureInfo.initialLayout = ETextureLayout::UNDEFINED;
  textureInfo.samples = ESampleCount::SAMPLE_1;
  textureInfo.tiling = ETextureTiling::OPTIMAL;
  textureInfo.usage = ETextureUsage::SAMPLED | ETextureUsage::TRANSFER_DST;
  textureInfo.nArrayLayers = 1;
  textureInfo.nMipLevels = 1;

  const size_t nPixelsSize = static_cast<size_t>(nWidth) * nHeight * 4;
  Vector<unsigned char> pixelData(pixels, pixels + nPixelsSize);

  if (bNeedsFree)
  {
    stbi_image_free(pixels);
    bNeedsFree = false;
  }

  auto future = textureUploader->QueueUpload(textureInfo, std::move(pixelData),
                                             hashString);

  const uint32_t nTextureIndex = m_nNextTextureIndex++;

  PendingTextureUpload pendingUpload = {};
  pendingUpload.future = std::move(future);
  pendingUpload.hash = hashString;
  pendingUpload.nTextureIndex = nTextureIndex;

  m_pendingTextureUploads.push_back(std::move(pendingUpload));

  m_resourceMgr->RegisterTexture(hashString, nTextureIndex);

  if (m_pendingTextureUploads.size() >= 4)
  {
    FinalizeUploads();
  }

  return nTextureIndex;
}

/**
 * Wait for all the textures and update descriptor sets
 */
void MeshUploader::FinalizeUploads()
{
  for (PendingTextureUpload &pendingTexture : m_pendingTextureUploads)
  {
    if (pendingTexture.future.valid())
    {
      Ref<GPUTexture> texture = pendingTexture.future.get();

      /* Create image view */
      ImageViewCreateInfo viewInfo = {};
      viewInfo.image = texture;
      viewInfo.format = GPUFormat::RGBA8_UNORM;
      viewInfo.viewType = EImageViewType::TYPE_2D;

      Ref<ImageView> view = m_device->CreateImageView(viewInfo);

      /* Update descriptor set */
      DescriptorImageInfo imageInfo = {};
      imageInfo.texture = texture;
      imageInfo.imageView = view;
      imageInfo.sampler = m_defaultSampler;

      m_bindlessSet->WriteTexture(0, pendingTexture.nTextureIndex,
                                        imageInfo);

      m_textures.push_back(texture);
      m_imageViews.push_back(view);
    }
  }

  m_pendingTextureUploads.clear();
  m_bindlessSet->UpdateWrites();
}