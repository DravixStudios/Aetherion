#pragma once
#include <iostream>

#include "Core/Containers.h"
#include "Core/Renderer/Extent3D.h"
#include "Core/Renderer/GPUFormat.h"
#include "Core/Renderer/GPUBuffer.h"
#include "Core/Renderer/UploadContext.h"

enum class ETextureType : u8 {
	TEXTURE,
	CUBEMAP,
	UNDEFINED
};

enum class ETextureDimensions : u8 {
	TYPE_1D,
	TYPE_2D,
	TYPE_3D
};

enum class ETextureFlags : u8 {
	SPARSE_BINDING = 1,
	SPARSE_RESIDENCY = 1 << 1,
	SPARSE_ALIASED = 1 << 2,
	MUTABLE_FORMAT = 1 << 3,
	CUBE_COMPATIBLE = 1 << 4
};

inline ETextureFlags 
operator|(ETextureFlags a, ETextureFlags b) {
	return static_cast<ETextureFlags>(static_cast<u32>(a) | static_cast<u32>(b));
}

inline ETextureFlags
operator&(ETextureFlags a, ETextureFlags b) {
	return static_cast<ETextureFlags>(static_cast<u32>(a) & static_cast<u32>(b));
}

enum class ESampleCount : u8 {
	SAMPLE_1 = 1,
	SAMPLE_2 = 2,
	SAMPLE_4 = 4,
	SAMPLE_8 = 8,
	SAMPLE_16 = 16,
	SAMPLE_32 = 32,
	SAMPLE_64 = 64
};

enum class ETextureTiling {
	OPTIMAL,
	LINEAR
};

enum class ETextureUsage : u16 {
	TRANSFER_SRC = 1,
	TRANSFER_DST = 1 << 2,
	SAMPLED = 1 << 3,
	STORAGE = 1 << 4,
	COLOR_ATTACHMENT = 1 << 5,
	DEPTH_STENCIL_ATTACHMENT = 1 << 6,
	TRANSIENT_ATTACHMENT = 1 << 7,
	INPUT_ATTACHMENT = 1 << 8
};

inline ETextureUsage
operator|(ETextureUsage a, ETextureUsage b) {
	return static_cast<ETextureUsage>(static_cast<u32>(a) | static_cast<u32>(b));
}

inline ETextureUsage
operator&(ETextureUsage a, ETextureUsage b) {
	return static_cast<ETextureUsage>(static_cast<u32>(a) & static_cast<u32>(b));
}

enum class ETextureLayout : u8 {
	UNDEFINED,
	GENERAL,
	COLOR_ATTACHMENT_OPTIMAL,
	DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
	DEPTH_STENCIL_READ_ONLY_OPTIMAL,
	SHADER_READ_ONLY_OPTIMAL,
	TRANSFER_SRC_OPTIMAL,
	TRANSFER_DST_OPTIMAL,
	PREINITIALIZED
};

struct TextureCreateInfo {
	GPUFormat format;
	ETextureTiling tiling = ETextureTiling::OPTIMAL;
	ESharingMode sharingMode = ESharingMode::EXCLUSIVE;
	ETextureDimensions imageType;
	ETextureFlags flags;
	ESampleCount samples = ESampleCount::SAMPLE_1;
	ETextureUsage usage = ETextureUsage::COLOR_ATTACHMENT;
	ETextureLayout initialLayout = ETextureLayout::UNDEFINED;
	Extent3D extent;
	u32 nArrayLayers = 1;
	u32 nMipLevels = 1;
	u32 nQueueFamilyIndexCount = 0;
	u64 nBufferOffset = 0;
	const u32* pQueueFamilyIndices = nullptr;
	Ref<GPUBuffer> buffer;
	Ref<UploadContext> uploadContext;
};

class GPUTexture {
public:
	static constexpr const char* CLASS_NAME = "GPUTexture";
	
	using Ptr = Ref<GPUTexture>;

	virtual ~GPUTexture() = default;

	/**
	* Creates a GPU texture
	* 
	* @param createInfo Texture create info
	*/
	virtual void Create(const TextureCreateInfo& createInfo, const String& debugName = "GPUTexture") = 0;

	virtual u32 GetSize() const = 0;

	virtual void Reset() = 0;

	ESampleCount GetSamples() const { return this->m_samples; }

	ETextureType textureType = ETextureType::UNDEFINED;

protected:
	ESampleCount m_samples = ESampleCount::SAMPLE_1;
};