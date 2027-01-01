#pragma once
#include <iostream>

#include "Core/Containers.h"

enum class EBufferType : u8
{
	VERTEX_BUFFER,
	STAGING_BUFFER,
	UNIFORM_BUFFER,
	INDEX_BUFFER,
	STORAGE_BUFFER,
	UNKNOWN_BUFFER
};

enum class EBufferUsage : u8
{
	NONE = 0,
	TRANSFER_SRC = 1,
	TRANSFER_DST = 1 << 1,
	VERTEX_BUFFER = 1 << 2,
	INDEX_BUFFER = 1 << 3,
	UNIFORM_BUFFER = 1 << 4,
	STORAGE_BUFFER = 1 << 5,
	INDIRECT_BUFFER = 1 << 6,
	SHADER_DEVICE_ADDRESS = 1 << 7
};

inline EBufferUsage
operator|(EBufferUsage a, EBufferUsage b)
{
	return static_cast<EBufferUsage>(static_cast<uint32_t>(a) | static_cast<uint32_t>(b));
}

inline EBufferUsage
operator&(EBufferUsage a, EBufferUsage b)
{
	return static_cast<EBufferUsage>(static_cast<uint32_t>(a) & static_cast<uint32_t>(b));
}

enum class EIndexType
{
	UINT8,
	UINT16,
	UINT32
};

enum class EAccess : u32
{
	NONE = 0,
	INDIRECT_COMMAND_READ = 1,
	INDEX_READ = 1 << 1,
	VERTEX_ATTRIBUTE_READ = 1 << 2,
	UNIFORM_READ = 1 << 3,
	INPUT_ATTACHMENT_READ = 1 << 4,
	SHADER_READ = 1 << 5,
	SHADER_WRITE = 1 << 6,
	COLOR_ATTACHMENT_READ = 1 << 7,
	COLOR_ATTACHMENT_WRITE = 1 << 8,
	DEPTH_STENCIL_READ = 1 << 9,
	DEPTH_STENCIL_WRITE = 1 << 10,
	TRANSFER_READ = 1 << 11,
	TRANSFER_WRITE = 1 << 12,
	HOST_READ = 1 << 13,
	HOST_WRITE = 1 << 14,
	MEMORY_READ = 1 << 15,
	MEMORY_WRITE = 1 << 16
};

inline EAccess operator|(EAccess a, EAccess b)
{
	return static_cast<EAccess>(static_cast<u32>(a) | static_cast<u32>(b));
}

inline EAccess operator&(EAccess a, EAccess b)
{
	return static_cast<EAccess>(static_cast<u32>(a) & static_cast<u32>(b));
}

enum class EBufferCreateFlags : u8
{
	SPARSE_BINDING = 1,
	SPARSE_RESIDENCY = 1 << 1,
	SPARSE_ALIASED = 1 << 2,
	PROTECTED = 1 << 3
};

inline EBufferCreateFlags operator|(EBufferCreateFlags a, EBufferCreateFlags b)
{
	return static_cast<EBufferCreateFlags>(static_cast<u8>(a) | static_cast<u8>(b));
}

inline EBufferCreateFlags operator&(EBufferCreateFlags a, EBufferCreateFlags b)
{
	return static_cast<EBufferCreateFlags>(static_cast<u8>(a) & static_cast<u8>(b));
}

enum class ESharingMode : u8
{
	EXCLUSIVE,
	CONCURRENT
};

enum class EAllocateFlags : u8
{
	ALLOCATE_DEVICE_MASK = 1,
	ALLOCATE_DEVICE_ADDRESS = 1 << 1,
	ALLOCATE_DEVICE_ADDRESS_CAPTURE_REPLAY = 1 << 2,
	ALLOCATE_ZERO_INITIALIZE = 1 << 3,
	NONE = 0
};

inline EAllocateFlags operator|(EAllocateFlags a, EAllocateFlags b)
{
	return static_cast<EAllocateFlags>(static_cast<u8>(a) | static_cast<u8>(b));
}

inline EAllocateFlags operator&(EAllocateFlags a, EAllocateFlags b)
{
	return static_cast<EAllocateFlags>(static_cast<u8>(a) & static_cast<u8>(b));
}

struct MemoryAllocateFlags
{
	EAllocateFlags flags = EAllocateFlags::NONE;
	u32 deviceMask = 0;
};

struct BufferCreateInfo
{
	EBufferCreateFlags flags;
	EBufferUsage usage;
	ESharingMode sharingMode;
	EBufferType type = EBufferType::UNKNOWN_BUFFER;
	u32 nSize; // ~0ULL = WHOLE_SIZE
	MemoryAllocateFlags allocFlags;

	const void *pcData = nullptr;
};

class GPUBuffer
{
  public:
	static constexpr const char *CLASS_NAME = "GPUBuffer";

	using Ptr = Ref<GPUBuffer>;

	virtual ~GPUBuffer() {};

	/**
	 * Creates the buffer
	 *
	 * @param createInfo Buffer create info
	 */
	virtual void Create(const BufferCreateInfo &createInfo, const String &debugName = "GPUBuffer") = 0;

	/**
	 * Maps the buffer to CPU
	 *
	 * @returns A pointer to the map
	 */
	virtual void *Map() = 0;

	/**
	 * Unmaps the buffer
	 */
	virtual void Unmap() = 0;

	virtual u64 GetGPUVirtualAddress() const = 0;

	EBufferType GetBufferType() const
	{
		return this->m_bufferType;
	}

	/**
	 * Copies a buffer to this buffer
	 *
	 * @param srcBuff Source buffer
	 * @param nSize Size of the buffer
	 */
	virtual void CopyBuffer(Ref<GPUBuffer> srcBuff, uint32_t nSize, uint32_t nOffset = 0) = 0;

  protected:
	EBufferType m_bufferType = EBufferType::UNKNOWN_BUFFER;
	EBufferUsage m_bufferUsage;
};