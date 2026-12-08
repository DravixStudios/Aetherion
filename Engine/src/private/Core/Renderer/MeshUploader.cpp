#include "Core/Renderer/MeshUploader.h"
#include <stb/stb_image.h>
#include <xxhash.h>

String HashToString(u64 hash) {
	std::ostringstream oss;
	oss << std::hex << std::setw(16) << std::setfill('0') << hash;
	return oss.str();
}

MeshUploader::MeshUploader() 
	: m_textures(this->GetArena()),
	m_imageViews(this->GetArena()),
	m_pendingTextureUploads(this->GetArena()),
	m_queuedTextures(this->GetArena()),
	m_queuedTextureIndices(this->GetArena()),
	m_pendingBatches(this->GetArena())
{ }

void
MeshUploader::Init(
	Ref<Device> device,
	MegaBuffer* megaBuffer,
	Ref<DescriptorSet> bindlessSet,
	Ref<Sampler> defaultSampler
) {
	this->m_device = device;
	this->m_megaBuffer = megaBuffer;
	this->m_bindlessSet = bindlessSet;
	this->m_defaultSampler = defaultSampler;
	this->m_resourceMgr = ResourceManager::GetInstance();
}

UploadedMesh
MeshUploader::Upload(const MeshData& meshData) {
	UploadedMesh result = { };

	for (auto& [idx, subData] : meshData.subMeshes) {
		/* Material */
		UploadedSubMeshMaterial material = { };
		material.nAlbedoIndex = this->QueueTextureUpload(subData.albedo);
		material.nORMIndex = this->QueueTextureUpload(subData.orm);
		material.nEmissiveIndex = this->QueueTextureUpload(subData.emissive);
		material.nNormalIndex = this->QueueTextureUpload(subData.normal);

		material.albedoColor = Vector4(
			subData.albedoColor.x,
			subData.albedoColor.y,
			subData.albedoColor.z,
			subData.albedoColor.w
		);

		material.emissiveColor = Vector4(
			subData.emissiveColor.x,
			subData.emissiveColor.y,
			subData.emissiveColor.z,
			subData.emissiveColor.w
		);

		material.ao = subData.ao;
		material.roughness = subData.roughness;
		material.metallic = subData.metallic;
		material.materialFlags = static_cast<u32>(subData.materialFlags);

		/* SubMesh */
		UploadedSubMesh uploaded = { };
		uploaded.geometry = this->m_megaBuffer->Upload(subData.vertices, subData.indices);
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
u32 
MeshUploader::QueueTextureUpload(const TextureData& textureData) {
	/* Check if texture has name and data */
	if (textureData.name.empty() || textureData.data.empty()) {
		return UINT32_MAX;
	}

	const u64 hash = XXH64(textureData.data.data(), textureData.data.size(), 0);
	const String hashString = HashToString(hash);

	if (this->m_resourceMgr->IsTextureRegistered(hashString)) {
		return this->m_resourceMgr->GetTextureIndex(hashString);
	}

	/* Retrieve texture width and height */
	int nWidth = textureData.nWidth;
	int nHeight = textureData.nHeight;
	Byte* pixels = nullptr;
	bool bNeedsFree = false;

	if (textureData.bCompressed) {
		int nChannels;
		pixels = stbi_load_from_memory(
			textureData.data.data(),
			static_cast<int>(textureData.data.size()),
			&nWidth, &nHeight, &nChannels, 4
		);

		if (!pixels) {
			Logger::Error("MeshUploader::UploadTexture: Failed to decompress: {}", textureData.name);
			return UINT32_MAX;
		}

		bNeedsFree = true;
	}
	else {
		pixels = const_cast<Byte*>(textureData.data.data());
	}

	/* Get texture uploader */
	Ref<TextureUploader> textureUploader = this->m_device->GetTextureUploader();

	/* Texture create info */
	TextureCreateInfo textureInfo = { };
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
	Vector<u8> pixelData(pixels, pixels + nPixelsSize);

	if (bNeedsFree) {
		stbi_image_free(pixels);
		bNeedsFree = false;
	}

	TextureUploadItem item = {};
	item.createInfo = textureInfo;
	item.pixels = std::move(pixelData);

	const u32 nTextureIdx = this->m_nNextTextureIndex++;

	this->m_queuedTextures.push_back(std::move(item));
	this->m_queuedTextureIndices.push_back(nTextureIdx);
	this->m_resourceMgr->RegisterTexture(hashString, nTextureIdx);

	return nTextureIdx;
}

/**
* Wait for all the textures and update descriptor sets
*/
void
MeshUploader::FinalizeUploads() {
	constexpr u64 MAX_BATCH_BYTES = 64 * MB;

	if (this->m_queuedTextures.size() != this->m_queuedTextureIndices.size()) {
		ASSERT_DESC(false, "Texture upload data and index counts do not match");
		throw std::logic_error("Texture upload data and index counts do not match");
		return;
	}

	Ref<TextureUploader> textureUploader = this->m_device->GetTextureUploader();
	size_t begin = 0;
	while (begin < this->m_queuedTextures.size()) {
		size_t end = begin;
		u64 nBatchBytes = 0;

		while (end < this->m_queuedTextures.size()) {
			const u64 nItemBytes = static_cast<u64>(this->m_queuedTextures[end].pixels.size());

			if (nItemBytes > MAX_U32) {
				ASSERT_DESC(false, "A texture exceeds the staging buffer size limit");
			}

			const u64 nAlignedBytes = (nBatchBytes + 3u) & ~u64(3u);
			const u64 nNextBytes = nAlignedBytes + nItemBytes;

			if (end > begin && nNextBytes > MAX_BATCH_BYTES) {
				break;
			}

			if (nNextBytes >= MAX_U32) {
				ASSERT_DESC(false, "Texture upload batch exceeds the staging buffer size limit");
			}

			nBatchBytes = nNextBytes;
			++end;
		}

		Vector<TextureUploadItem> items;
		Vector<u32> indices;

		items.reserve(end - begin);
		indices.reserve(end - begin);

		for (size_t i = begin; i < end; ++i) {
			items.push_back(std::move(this->m_queuedTextures[i]));
			indices.push_back(this->m_queuedTextureIndices[i]);
		}

		PendingTextureBatch batch = {};
		batch.future = textureUploader->QueueUploadBatch(std::move(items));
		batch.textureIndices = std::move(indices);
		this->m_pendingBatches.push_back(std::move(batch));

		begin = end;
	}

	this->m_queuedTextures.clear();
	this->m_queuedTextureIndices.clear();

	bool bUpdatedDescriptors = false;
	for (auto it = this->m_pendingBatches.begin(); it != this->m_pendingBatches.end();) {
		if (it->future.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
			++it;
			continue;
		}

		Vector<GPUTexture::Ptr> textures = it->future.get();

		if (textures.size() != it->textureIndices.size()) {
			ASSERT_DESC(false, "Texture batch result count does not match its indices");
		}

		for (size_t i = 0; i < textures.size(); ++i) {
			ImageViewCreateInfo viewInfo = {};
			viewInfo.image = textures[i];
			viewInfo.format = GPUFormat::RGBA8_UNORM;
			viewInfo.viewType = EImageViewType::TYPE_2D;

			Ref<ImageView> view = this->m_device->CreateImageView(viewInfo);

			DescriptorImageInfo imageInfo = {};
			imageInfo.texture = textures[i];
			imageInfo.imageView = view;
			imageInfo.sampler = this->m_defaultSampler;

			this->m_bindlessSet->WriteTexture(0, it->textureIndices[i], imageInfo);

			this->m_textures.push_back(textures[i]);
			this->m_imageViews.push_back(view);
		}

		bUpdatedDescriptors = true;

		it = this->m_pendingBatches.erase(it);
	}

	if (bUpdatedDescriptors) {
		this->m_bindlessSet->UpdateWrites();
	}
}