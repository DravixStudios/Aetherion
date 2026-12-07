#pragma once
#include <iostream>

#include "Core/Containers.h"

enum class EBufferType {
	VERTEX_BUFFER,
	STAGING_BUFFER,
	UNIFORM_BUFFER,
	INDEX_BUFFER ,
	STORAGE_BUFFER,
	UNKNOWN_BUFFER 
};

enum class EBufferUsage : u32 {
	NONE = 0,
	TRANSFER_SRC = 1,
	TRANSFER_DST = 1 << 1,
	VERTEX_BUFFER = 1 << 2,
	INDEX_BUFFER = 1 << 3,
	UNIFORM_BUFFER = 1 << 4,
	STORAGE_BUFFER = 1 << 5,
	INDIRECT_BUFFER = 1 << 6
};

inline EBufferUsage
operator|(EBufferUsage a, EBufferUsage b) {
	return static_cast<EBufferUsage>(static_cast<u32>(a) | static_cast<u32>(b));
}

inline EBufferUsage
operator&(EBufferUsage a, EBufferUsage b) {
	return static_cast<EBufferUsage>(static_cast<u32>(a) & static_cast<u32>(b));
}

enum class EIndexType {
	UINT8,
	UINT16,
	UINT32
};

enum class EAccess : u32 {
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
	DEPTH_STENCIL_WRITE =  1 << 10,
	TRANSFER_READ = 1 << 11,
	TRANSFER_WRITE = 1 << 12,
	HOST_READ = 1 << 13,
	HOST_WRITE = 1 << 14,
	MEMORY_READ = 1 << 15,
	MEMORY_WRITE =  1 << 16
};

inline EAccess
operator|(EAccess a, EAccess b) {
	return static_cast<EAccess>(static_cast<u32>(a) | static_cast<u32>(b));
}

inline EAccess
operator&(EAccess a, EAccess b) {
	return static_cast<EAccess>(static_cast<u32>(a) & static_cast<u32>(b));
}

enum class EBufferCreateFlags : u32 {
	SPARSE_BINDING = 1,
	SPARSE_RESIDENCY = 1 << 1,
	SPARSE_ALIASED = 1 << 2,
	PROTECTED = 1 << 3
};

inline EBufferCreateFlags
operator|(EBufferCreateFlags a, EBufferCreateFlags b) {
	return static_cast<EBufferCreateFlags>(static_cast<u32>(a) | static_cast<u32>(b));
}

inline EBufferCreateFlags
operator&(EBufferCreateFlags a, EBufferCreateFlags b) {
	return static_cast<EBufferCreateFlags>(static_cast<u32>(a) & static_cast<u32>(b));
}

enum class ESharingMode {
	EXCLUSIVE,
	CONCURRENT
};

struct BufferCreateInfo {
	EBufferCreateFlags flags;
	u32 nSize; // ~0ULL = WHOLE_SIZE
	EBufferUsage usage;
	ESharingMode sharingMode;
	EBufferType type = EBufferType::UNKNOWN_BUFFER;

	const void* pcData = nullptr;
};

class GPUBuffer {
public:
	static constexpr const char* CLASS_NAME = "GPUBuffer";

	using Ptr = Ref<GPUBuffer>;

	virtual ~GPUBuffer() {};
	
	/**
	* Creates the buffer
	* 
	* @param createInfo Buffer create info
	*/
	virtual void Create(const BufferCreateInfo& createInfo, const String& debugName = "GPUBuffer") = 0;

	/**
	* Maps the buffer to CPU
	*
	* @returns A pointer to the map
	*/
	virtual void* Map() = 0;

	/**
	* Unmaps the buffer
	*/
	virtual void Unmap() = 0;

	EBufferType GetBufferType() const { return this->m_bufferType; }

	/**
	* Copies a buffer to this buffer
	* 
	* @param srcBuff Source buffer
	* @param nSize Size of the buffer
	*/
	virtual void CopyBuffer(Ref<GPUBuffer> srcBuff, u32 nSize, u32 nOffset = 0) = 0;
protected:
	EBufferType m_bufferType = EBufferType::UNKNOWN_BUFFER;
	EBufferUsage m_bufferUsage;
};