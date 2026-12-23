#pragma once
#include "Core/Containers.h"
#include "Core/Renderer/Device.h"
#include "Core/Renderer/GPUTexture.h"
#include "Core/Renderer/ImageView.h"
#include "Core/Renderer/Rendering/ResourceHandle.h"

enum class ETextureSamples : u8
{
	ONE_SAMPLE,
	TWO_SAMPLES,
	FOUR_SAMPLES,
	EIGHT_SAMPLES
};

struct TextureDesc
{
	GPUFormat format;
	u32 nWidth;
	u32 nHeight;
	ETextureUsage usage;
	ETextureSamples samples = ETextureSamples::ONE_SAMPLE;
	const char *debugName = nullptr;
};

class TransientResourcePool
{
  public:
	void Init(Ref<Device> device);

	TextureHandle AcquireTexture(const TextureDesc &desc);
	TextureHandle ImportTexture(Ref<GPUTexture> texture, Ref<ImageView> view);

	Ref<GPUTexture> GetTexture(TextureHandle handle);
	Ref<ImageView> GetImageView(TextureHandle handle);

	void BeginFrame();
	void EndFrame();
	void Invalidate();

  private:
	struct Entry
	{
		TextureDesc desc;
		Ref<GPUTexture> texture;
		Ref<ImageView> view;
		bool bImported = false;
		u32 nLastFrame = 0;
	};

	Ref<Device> m_device;
	Vector<Entry> m_entries;
	u32 m_nFrame = 0;
};