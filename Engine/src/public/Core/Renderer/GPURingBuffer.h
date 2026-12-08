#pragma once
#include <iostream>
#include "Core/Containers.h"

#include "Core/Renderer/GPUBuffer.h"

struct RingBufferCreateInfo {
    u32 nBufferSize;
    u32 nAlignment;
    u32 nFramesInFlight;
    EBufferUsage usage = EBufferUsage::UNIFORM_BUFFER;
};

class GPURingBuffer {
public:
    using Ptr = Ref<GPURingBuffer>;

    static constexpr const char* CLASS_NAME = "GPURingBuffer";

	virtual ~GPURingBuffer() = default;

    virtual void Create(const RingBufferCreateInfo& createInfo, bool persistentlyMapped = true) = 0;
    virtual void* Allocate(u32 nDataSize, u32& outOffset) = 0;
    virtual u32 Align(u32 nValue, u32 nAlignment) = 0;
    virtual void Reset(u32 nImageIndex) = 0;

    virtual u64 GetSize() const = 0;
    virtual u32 GetAlignment() const { return this->m_nAlignment; }

    Ref<GPUBuffer> GetBuffer() const { return this->m_buffer; }

    u32 GetPerFrameSize() const { return this->m_nPerFrameSize; }

protected:
    Ref<GPUBuffer> m_buffer;
    u32 m_nPerFrameSize = 0;

    u32 m_nBufferSize;
    u32 m_nAlignment;
    u32 m_nFramesInFlight;
    EBufferUsage m_usage;
};