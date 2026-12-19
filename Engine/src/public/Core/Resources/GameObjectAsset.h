#pragma once
#include "Core/Containers.h"
#include "Core/Resources/AssetHandle.h"
#include "Math/Transform.h"

/* Asset component structure */
enum class EAssetComponent : uint32_t
{
  MESH = 1,

  /* TODO */
  ANIMATOR = 1 << 1,
  BOX_COLLIDER = 1 << 2,
  CAPSULE_COLLIDER = 1 << 3,
  SPHERE_COLLIDER = 1 << 4
};

inline EAssetComponent operator|(EAssetComponent a, EAssetComponent b)
{
  return static_cast<EAssetComponent>(static_cast<uint32_t>(a) |
                                      static_cast<uint32_t>(b));
}

inline EAssetComponent operator&(EAssetComponent a, EAssetComponent b)
{
  return static_cast<EAssetComponent>(static_cast<uint32_t>(a) &
                                      static_cast<uint32_t>(b));
}

/* GameObject asset structure */
struct GameObjectAssetHeader
{
  Name displayName;
};

struct GameObjectAsset
{
  GameObjectAssetHeader header;
  Transform transform;

  EAssetComponent components;

  /*
      GameObject components.

      If the object does not have
      any of the components enabled
      at 'components' member, that
      component will be skipped
  */
  AssetHandle meshHandle;
  AssetHandle animatorHandle;
  AssetHandle boxColliderHandle;
  AssetHandle capsuleColliderHandle;
  AssetHandle sphereColliderHandle;

  bool HasComponent(const EAssetComponent &component) const
  {
    if ((this->components & component) != static_cast<EAssetComponent>(0))
      return true;
    return false;
  }
};