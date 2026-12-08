#pragma once
#include "Core/Renderer/Device.h"
#include "Core/Renderer/MeshData.h"
#include "Core/Renderer/MegaBuffer.h"
#include "Core/Renderer/ResourceManager.h"

#include "Core/Memory/MemoryArena.h"

#include "Core/Containers.h"

#define INVALID_TEXTURE 0xFFFFFFFF

struct UploadedSubMeshMaterial {
	u32 nAlbedoIndex = INVALID_TEXTURE;
	u32 nORMIndex = INVALID_TEXTURE;
	u32 nEmissiveIndex = INVALID_TEXTURE;
	u32 nNormalIndex = INVALID_TEXTURE;

	Vector4 albedoColor;
	Vector4 emissiveColor;
	float ao;
	float roughness;
	float metallic;

	u32 materialFlags = 0;
};

struct UploadedSubMesh {
	MegaBufferAllocation geometry;
	UploadedSubMeshMaterial material;
	u32 nBlockIdx = 0;
};

struct UploadedMesh {
	Map<u32, UploadedSubMesh> subMeshes;
};

struct PendingTextureUpload {
	std::future<GPUTexture::Ptr> future;
	String hash;
	u32 nTextureIndex;
};

struct PendingTextureBatch {
	std::future<Vector<GPUTexture::Ptr>> future;
	Vector<u32> textureIndices;
};

class MeshUploader {
public:
	DECLARE_ARENA_ALLOCATOR();

	MeshUploader();

	void Init(
		Ref<Device> device,
		MegaBuffer* megaBuffer,
		Ref<DescriptorSet> bindlessSet,
		Ref<Sampler> defaultSampler
	);
	UploadedMesh Upload(const MeshData& meshData);

	void FinalizeUploads();
	
	bool 
	HasPendingUploads() {
		return !m_queuedTextures.empty() || !m_pendingBatches.empty();
	}
private:
	Ref<Device> m_device;
	MegaBuffer* m_megaBuffer;
	ResourceManager* m_resourceMgr;

	Ref<DescriptorSet> m_bindlessSet;
	Ref<Sampler> m_defaultSampler;
	
	u32 m_nNextTextureIndex = 0;

	Vector<Ref<GPUTexture>> m_textures;
	Vector<Ref<ImageView>> m_imageViews;

	Vector<PendingTextureUpload> m_pendingTextureUploads;

	Vector<TextureUploadItem> m_queuedTextures;
	Vector<u32> m_queuedTextureIndices;
	Vector<PendingTextureBatch> m_pendingBatches;


	u32 QueueTextureUpload(const TextureData& textureData);
};