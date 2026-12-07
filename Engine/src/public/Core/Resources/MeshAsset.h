#pragma once
#include "Core/Containers.h"
#include "Core/Resources/AssetHandle.h"

struct SubMeshAssetHeader {
	u32 nVertexCount;
	u32 nVertexOffset;
	u32 nVertexStride;
	u32 nIndexCount;
	u32 nIndexOffset;
	u32 nIndexStride;
	u32 nTotalByteSize;
	AssetHandle materialHandle;
	Name displayName;
};

struct SubMeshAsset {
	SubMeshAssetHeader header;
	Vector<Byte> buffer;
};

struct MeshAssetHeader {
	u32 nSubMeshCount;
	Name displayName;
};

struct MeshAsset {
	MeshAssetHeader header;
	Vector<SubMeshAsset> subMeshes;
};