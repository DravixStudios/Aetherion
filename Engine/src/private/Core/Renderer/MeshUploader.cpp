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
  this->m_device = device;
  this->m_megaBuffer = megaBuffer;
  this->m_bindlessSet = bindlessSet;
  this->m_defaultSampler = defaultSampler;
  this->m_resourceMgr = ResourceManager::GetInstance();
}

UploadedMesh MeshUploader::Upload(const MeshData &meshData)
{
  UploadedMesh result = {};

  for (auto &[idx, subData] : meshData.subMeshes)
  {
    /* Material */
    UploadedSubMeshMaterial material = {};
    material.nAlbedoIndex = this->QueueTextureUpload(subData.albedo);
    material.nORMIndex = this->QueueTextureUpload(subData.orm);
    material.nEmissiveIndex = this->QueueTextureUpload(subData.emissive);
    material.nNormalIndex = this->QueueTextureUpload(subData.normal);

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
        this->m_megaBuffer->Upload(subData.vertices, subData.indices);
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

  if (this->m_resourceMgr->IsTextureRegistered(hashString))
  {
    return this->m_resourceMgr->GetTextureIndex(hashString);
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
  Ref<TextureUploader> textureUploader = this->m_device->GetTextureUploader();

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

  const uint32_t nTextureIndex = this->m_nNextTextureIndex++;

  PendingTextureUpload pendingUpload = {};
  pendingUpload.future = std::move(future);
  pendingUpload.hash = hashString;
  pendingUpload.nTextureIndex = nTextureIndex;

  this->m_pendingTextureUploads.push_back(std::move(pendingUpload));

  this->m_resourceMgr->RegisterTexture(hashString, nTextureIndex);

  if (this->m_pendingTextureUploads.size() >= 4)
  {
    this->FinalizeUploads();
  }

  return nTextureIndex;
}

/**
 * Wait for all the textures and update descriptor sets
 */
void MeshUploader::FinalizeUploads()
{
  for (PendingTextureUpload &pendingTexture : this->m_pendingTextureUploads)
  {
    if (pendingTexture.future.valid())
    {
      Ref<GPUTexture> texture = pendingTexture.future.get();

      /* Create image view */
      ImageViewCreateInfo viewInfo = {};
      viewInfo.image = texture;
      viewInfo.format = GPUFormat::RGBA8_UNORM;
      viewInfo.viewType = EImageViewType::TYPE_2D;

      Ref<ImageView> view = this->m_device->CreateImageView(viewInfo);

      /* Update descriptor set */
      DescriptorImageInfo imageInfo = {};
      imageInfo.texture = texture;
      imageInfo.imageView = view;
      imageInfo.sampler = this->m_defaultSampler;

      this->m_bindlessSet->WriteTexture(0, pendingTexture.nTextureIndex,
                                        imageInfo);

      this->m_textures.push_back(texture);
      this->m_imageViews.push_back(view);
    }
  }

  this->m_pendingTextureUploads.clear();
  this->m_bindlessSet->UpdateWrites();
}