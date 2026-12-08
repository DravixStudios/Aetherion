#include "Core/Renderer/TextureUploader.h"
#include "Core/Renderer/Device.h"
#include <chrono>
#include <algorithm>

TextureUploader::TextureUploader(Ref<Device> device) : m_device(device) { }

/**
* Initializes the texture uploader
* 
* @param nMaxConcurrentUploads Max concurrent uploads (default = 4)
*/
void
TextureUploader::Init(u32 nMaxConcurrentUploads) {
	this->m_nMaxConcurrentUploads = nMaxConcurrentUploads;

	/* Use hardware concurrency or specified limit */
	const u32 nNumThreads = std::min(
		static_cast<u32>(std::thread::hardware_concurrency()),
		this->m_nMaxConcurrentUploads
	);

	this->m_threadPool = ThreadPool::CreateShared(nNumThreads);
	
	Logger::Info("TextureUploader::Init: Initialized with {} worker threads", nNumThreads);
}

/**
* Queue texture upload job (non-blocking)
*
* @param createInfo Texture create info
* @param pixelData Raw pixel data
* @param debugName Debug name for logging (optional)
*
* @returns Future to retrieve the uploaded texture
*/
std::future<GPUTexture::Ptr>
TextureUploader::QueueUpload(
	const TextureCreateInfo& createInfo, 
	Vector<u8> pixelData, 
	const String& debugName
) {
	/* Submit upload task to thread pool */
	auto future = this->m_threadPool->Submit(
		&TextureUploader::UploadTextureTask,
		this,
		createInfo,
		std::move(pixelData),
		debugName
	);

	return std::move(future);
}

std::future<Vector<GPUTexture::Ptr>> 
TextureUploader::QueueUploadBatch(Vector<TextureUploadItem> items) {
	return this->m_threadPool->Submit(&TextureUploader::UploadTextureBatchTask, this, std::move(items));
}

/**
* Internal upload task executed by thread pool
*
* @param createInfo Texture create info
* @param pixelData Raw pixel data
* @param debugName Debug name for logging
*
* @returns Uploaded texture
*/
GPUTexture::Ptr
TextureUploader::UploadTextureTask(
	const TextureCreateInfo& createInfo,
	Vector<u8> pixelData,
	const String& debugName
) {
	struct ThreadLocalContext {
		Ref<CommandPool> commandPool;
		Ref<UploadContext> uploadContext;
	};

	static thread_local ThreadLocalContext threadContext;

	if (!threadContext.commandPool) {
		CommandPoolCreateInfo poolInfo = { };
		poolInfo.flags = ECommandPoolFlags::RESET_COMMAND_BUFFER;
		
		threadContext.commandPool = this->m_device->CreateCommandPool(poolInfo, EQueueType::GRAPHICS);
		threadContext.uploadContext = CreateRef<UploadContext>();
		threadContext.uploadContext->commandBuffer = threadContext.commandPool->AllocateCommandBuffer();
	}

	try {
		/* Create staging buffer */
		const u32 nBufferSize = pixelData.size();

		BufferCreateInfo bufferInfo = { };
		bufferInfo.pcData = pixelData.data();
		bufferInfo.nSize = nBufferSize;
		bufferInfo.sharingMode = ESharingMode::EXCLUSIVE;
		bufferInfo.type = EBufferType::STAGING_BUFFER;
		bufferInfo.usage = EBufferUsage::TRANSFER_SRC;
		
		Ref<GPUBuffer> stagingBuffer = this->m_device->CreateBuffer(bufferInfo);

		threadContext.uploadContext->commandBuffer->Reset();
		threadContext.uploadContext->commandBuffer->Begin(true);

		/* Create a texture with staging buffer */
		TextureCreateInfo textureInfo = createInfo;
		textureInfo.buffer = stagingBuffer;
		textureInfo.uploadContext = threadContext.uploadContext;

		const GPUTexture::Ptr texture = this->m_device->CreateTexture(textureInfo);

		threadContext.uploadContext->commandBuffer->End();

		/* Create a fence for the thread */
		/* TODO: Avoid waiting for a fence */
		FenceCreateInfo fenceInfo = { };
		fenceInfo.flags = EFenceFlags::SIGNALED;

		Ref<Fence> fence = this->m_device->CreateFence(fenceInfo);
		fence->Reset();

		/* Submit to graphics queue */
		Vector<Ref<CommandBuffer>> commandBuffers = { threadContext.uploadContext->commandBuffer };

		SubmitInfo submitInfo = { };
		submitInfo.commandBuffers = commandBuffers;

		this->m_device->Submit(submitInfo, fence);

		this->m_device->WaitForFence(fence);

		stagingBuffer = Ref<GPUBuffer>();

		return texture;
	}
	catch (const std::exception& e) {
		Logger::Error("TextureUploader::UploadTexture: Failed to upload texture {}: {}", debugName, e.what());
		throw;
	}
}

Vector<GPUTexture::Ptr>
TextureUploader::UploadTextureBatchTask(Vector<TextureUploadItem> items) {
	if (items.empty())
		return {};

	struct ThreadLocalContext {
		Ref<CommandPool> pool;
		Ref<UploadContext> context;
	};

	static thread_local ThreadLocalContext threadContext;

	if (!threadContext.pool) {
		CommandPoolCreateInfo poolInfo = {};
		poolInfo.flags = ECommandPoolFlags::RESET_COMMAND_BUFFER;

		threadContext.pool = this->m_device->CreateCommandPool(poolInfo, EQueueType::PRESENT);
		threadContext.context = CreateRef<UploadContext>();
		threadContext.context->commandBuffer = threadContext.pool->AllocateCommandBuffer();
	}

	Vector<u64> offsets;
	offsets.resize(items.size());

	u64 nTotalBytes = 0;
	for (size_t i = 0; i < items.size(); ++i) {
		nTotalBytes = (nTotalBytes + 3u) & ~u64(3u);
		offsets[i] = nTotalBytes;
		nTotalBytes += items[i].pixels.size();
	}

	ASSERT_DESC(nTotalBytes < MAX_U32, "Texture upload batch exceeds BufferCreateInfo::nSize");

	BufferCreateInfo bufferInfo = {};
	bufferInfo.nSize = static_cast<u32>(nTotalBytes);
	bufferInfo.sharingMode = ESharingMode::EXCLUSIVE;
	bufferInfo.type = EBufferType::STAGING_BUFFER;
	bufferInfo.usage = EBufferUsage::TRANSFER_SRC;

	Ref<GPUBuffer> stagingBuffer = this->m_device->CreateBuffer(bufferInfo);

	/* Copy data for each texture into the staging buffer */
	u8* pDst = static_cast<u8*>(stagingBuffer->Map());
	for (size_t i = 0; i < items.size(); ++i) {
		std::memcpy(pDst + offsets[i], items[i].pixels.data(), items[i].pixels.size());
	}

	stagingBuffer->Unmap();

	Ref<CommandBuffer> cmdBuff = threadContext.context->commandBuffer;
	cmdBuff->Reset();
	cmdBuff->Begin(true);

	Vector<GPUTexture::Ptr> textures;
	textures.reserve(items.size());

	for (size_t i = 0; i < items.size(); ++i) {
		TextureCreateInfo createInfo = items[i].createInfo;
		createInfo.buffer = stagingBuffer;
		createInfo.uploadContext = threadContext.context;
		createInfo.nBufferOffset = offsets[i];
		
		textures.push_back(this->m_device->CreateTexture(createInfo));
	}

	cmdBuff->End();

	FenceCreateInfo fenceInfo = {};
	fenceInfo.flags = EFenceFlags::SIGNALED;

	Ref<Fence> fence = this->m_device->CreateFence(fenceInfo);
	fence->Reset();

	SubmitInfo submitInfo = {};
	submitInfo.commandBuffers = { cmdBuff };
	submitInfo.bIsTransfer = true;

	this->m_device->Submit(submitInfo, fence);
	this->m_device->WaitForFence(fence);

	return textures;
}