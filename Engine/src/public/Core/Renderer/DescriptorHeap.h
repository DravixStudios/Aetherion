#pragma once
#include "Core/Containers.h"
#include "Core/Renderer/GPUTexture.h"
#include "Core/Renderer/GPUBuffer.h"
#include "Core/Renderer/GPUFormat.h"
#include "Core/Renderer/Sampler.h"

enum class EDescriptorHeapType : u8
{
	CBV_SRV_UAV,
	SAMPLER
};

struct DescriptorHeapCreateInfo
{
	EDescriptorHeapType type;
	u32 nNumDescriptors = 0;
	u32 nFramesInFlight = 0;
	bool bShaderVisible = false;
	bool bIsBindless = false;
};

struct CBVInfo
{
	u64 bufferLocation = 0;
	u64 nOffset = 0;
	u32 nSizeInBytes = 0;

	bool IsValid() const
	{
		return (bufferLocation != 0) && (nSizeInBytes != 0);
	}
};

struct SRVInfo
{
	Ref<ImageView> view;

	bool IsValid() const
	{
		return view != nullptr;
	}
};

struct UAVInfo
{
	Ref<GPUTexture> texture;

	GPUFormat format = GPUFormat::UNDEFINED;
	uint nMipSlice = 0;

	bool IsValid() const
	{
		return (texture != nullptr) && (format != GPUFormat::UNDEFINED);
	}
};

struct SamplerInfo
{
	Ref<Sampler> sampler;

	bool IsValid() const
	{
		return sampler != nullptr;
	}
};

class DescriptorHeap
{
  public:
	static constexpr const char *CLASS_NAME = "DescriptorHeap";
	using Ptr = Ref<DescriptorHeap>;

	// Descriptor handle structure definitions
	struct CPUDescriptorHandle
	{
		uintptr_t ptr = 0;

		void Offset(
			uint offset,
			uint increment)
		{
			ptr += static_cast<uintptr_t>(offset) * increment;
		}

		bool IsValid() const
		{
			return ptr != 0;
		}

		bool operator==(const CPUDescriptorHandle& other) const noexcept
		{
			return ptr == other.ptr;
		}
	};

	struct GPUDescriptorHandle
	{
		u64 ptr = 0;

		void Offset(
			uint offset,
			uint increment)
		{
			ptr += static_cast<u64>(offset) * increment;
		}

		bool IsValid() const
		{
			return ptr != 0;
		}

		bool operator==(const GPUDescriptorHandle &other) const noexcept
		{
			return ptr == other.ptr;
		}
	};

	struct Allocation
	{
		CPUDescriptorHandle cpu;
		GPUDescriptorHandle gpu;
		uint index = std::numeric_limits<uint32_t>::max();
		uint generation = 0;

		bool IsValid() const
		{
			return cpu.IsValid() && gpu.IsValid() &&
				   index != std::numeric_limits<uint32_t>::max();
		}

		bool operator==(const Allocation& other) const noexcept
		{
			return (cpu == other.cpu) 
				&& (gpu == other.gpu) 
				&& (index == other.index) 
				&& (generation == other.generation);
		}

		bool operator<(const Allocation& other) const noexcept
		{
			if (index != other.index)
				return index < other.index;
			return generation < other.generation;
		}
	};

	// Abstract class definition
	virtual ~DescriptorHeap() = default;

	virtual void Create(const DescriptorHeapCreateInfo &createInfo) = 0;

	virtual CPUDescriptorHandle GetCPUDescriptorHandle() const = 0;
	virtual GPUDescriptorHandle GetGPUDescriptorHandle() const = 0;

	virtual uint GetDescriptorHandleIncrement() const = 0;

	virtual EDescriptorHeapType GetType() const = 0;
	virtual u32 GetCapacity() const = 0;
	virtual u32 GetAllocatedCount() const = 0;
	virtual bool IsShadervisible() const = 0;
	virtual bool IsBindless() const = 0;
	virtual void Flush() = 0;

	virtual Allocation Allocate() = 0;
	// Free and Write require the allocation to be unused by submitted GPU work.
	virtual void Free(const Allocation &allocation) = 0;

	virtual void Write(const Allocation &allocation, const CBVInfo &info) = 0;
	virtual void Write(const Allocation &allocation, const SRVInfo &info) = 0;
	virtual void Write(const Allocation &allocation, const UAVInfo &info) = 0;
	virtual void Write(const Allocation &allocation, const SamplerInfo &info) = 0;
};

using DescriptorAllocation = DescriptorHeap::Allocation;