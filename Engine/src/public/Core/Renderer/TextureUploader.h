#pragma once
#include "Core/Renderer/GPUTexture.h"
#include "Core/Utils/ThreadPool.h"

#include <future>
#include <mutex>
#include <functional>

class Device;

struct TextureUploadJob {
	std::future<GPUTexture::Ptr> future;
	String debugName;
};

struct TextureUploadItem {
	TextureCreateInfo createInfo;
	Vector<u8> pixels;
};

class TextureUploader {
public:
	using Ptr = Ref<TextureUploader>;

	explicit TextureUploader(Ref<Device> device);
	~TextureUploader() = default;

	void Init(u32 nMaxConcurrentUploads = 4);

	std::future<GPUTexture::Ptr> QueueUpload(
		const TextureCreateInfo& createInfo,
		Vector<u8> pixelData,
		const String& debugName = ""
	);

	std::future<Vector<GPUTexture::Ptr>> QueueUploadBatch(Vector<TextureUploadItem> items);

	static Ptr
	CreateShared(Ref<Device> device) {
		return CreateRef<TextureUploader>(device);
	}

private:
	Ref<Device> m_device;
	Ref<ThreadPool> m_threadPool;
	std::mutex m_jobsMutex;
	u32 m_nMaxConcurrentUploads;

	GPUTexture::Ptr UploadTextureTask(
		const TextureCreateInfo& createInfo,
		Vector<u8> pixelData,
		const String& debugName
	);

	Vector<GPUTexture::Ptr> UploadTextureBatchTask(Vector<TextureUploadItem> items);
};