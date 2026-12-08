#pragma once
#include "Core/Containers.h"
#include "Core/Resources/GameObjectAsset.h"

struct SceneAssetHeader {
	u32 nObjectCount = 0;
	Name displayName;
};

struct SceneAsset {
	SceneAssetHeader header;
	Vector<GameObjectAsset> objects;
};