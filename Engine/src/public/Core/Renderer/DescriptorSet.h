#pragma once
#include "Core/Containers.h"
#include "Core/Renderer/GPUTexture.h"
#include "Core/Renderer/ImageView.h"
#include "Core/Renderer/GPUBuffer.h"
#include "Core/Renderer/DescriptorPool.h"
#include "Core/Renderer/DescriptorSetLayout.h"
#include "Core/Renderer/Sampler.h"

struct DescriptorBufferInfo {
	Ref<GPUBuffer> buffer;
	u32 nOffset = 0;
	u32 nRange = 0; // 0 = whole size (VK_WHOLE_SIZE)
};

struct DescriptorImageInfo {
	Ref<GPUTexture> texture;
	Ref<ImageView> imageView;
	Ref<Sampler> sampler;
	EDescriptorType descriptorType = EDescriptorType::COMBINED_IMAGE_SAMPLER;
};

class DescriptorSet {
public:
	static constexpr const char* CLASS_NAME = "DescriptorSet";

	using Ptr = Ref<DescriptorSet>;

	DescriptorSet() = default;
	virtual ~DescriptorSet() = default;

	virtual void Allocate(Ref<DescriptorPool> pool, Ref<DescriptorSetLayout> layout) = 0;

	virtual void WriteBuffer(
		u32 nBinding, 
		u32 nArrayElement, 
		const DescriptorBufferInfo& bufferInfo
	) = 0;

	virtual void WriteTexture(u32 nBinding, u32 nArrayElement, const DescriptorImageInfo& imageInfo) = 0;

	virtual void WriteBuffers(
		u32 nBinding, 
		u32 nFirstArrayElement, 
		const Vector<DescriptorBufferInfo>& bufferInfos,
		EBufferType bufferType = EBufferType::UNIFORM_BUFFER
	) = 0;

	virtual void WriteTextures(
		u32 nBinding, 
		u32 nFirstArrayElement, 
		const Vector<DescriptorImageInfo>& imageInfos
	) = 0;

	virtual void UpdateWrites() = 0;

	virtual Ref<DescriptorSetLayout> GetLayout() const = 0;
};