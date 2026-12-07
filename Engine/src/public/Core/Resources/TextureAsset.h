#pragma once
#include "Core/Containers.h"
#include "Core/Renderer/GPUFormat.h"

struct TextureAssetHeader {
	u32 nWidth;
	u32 nHeight;
	u32 nTotalByteSize;
	bool bCompressed = false;
	GPUFormat format;
	Name displayName;
};

struct TextureAsset {
	TextureAssetHeader header;
	Vector<Byte> buffer;
};