#pragma once
#include "Core/Containers.h"

enum class EDescriptorHeapType : u8
{
	CBV_SRV_UAV,
	SAMPLER
};

struct DescriptorHeapCreateInfo
{
	EDescriptorHeapType type;
	u32 nNumDescriptors = 0;
	bool bShaderVisible = false;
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

		bool IsValid()
		{
			return ptr != 0;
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

		bool IsValid()
		{
			return ptr != 0;
		}
	};

	// Abstract class definition
	virtual ~DescriptorHeap() = 0;

	virtual void Create(const DescriptorHeapCreateInfo &createInfo) = 0;

	virtual CPUDescriptorHandle GetCPUDescriptorHandle() const = 0;
	virtual GPUDescriptorHandle GetGPUDescriptorHandle() const = 0;

	virtual u32 GetDescriptorHandleIncrement() const = 0;
};