#include "Core/Renderer/Material.h"

/**
 * Create material
 *
 * @param createInfo Material create info
 */
void Material::Create(const MaterialCreateInfo &createInfo)
{
  m_albedo = createInfo.albedoColor;
  m_emissiveColor = createInfo.emissiveColor;
  m_ao = createInfo.ao;
  m_roughness = createInfo.roughness;
  m_metallic = createInfo.metallic;
}

/**
 * Initialize material from a Material asset
 *
 * @param asset Material asset
 */
void Material::Create(const MaterialAsset &asset)
{
  m_materialAsset = asset;
  m_flags = asset.header.flags;

  m_albedoHandle = asset.albedoHandle;
  m_ormHandle = asset.ormHandle;
  m_emissiveHandle = asset.emissiveHandle;
  m_normalHandle = asset.normalHandle;

  m_albedo = asset.albedo;
  m_emissiveColor = asset.emissiveColor;
  m_ao = asset.ao;
  m_roughness = asset.roughness;
  m_metallic = asset.metallic;
}