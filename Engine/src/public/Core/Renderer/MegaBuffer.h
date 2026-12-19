#pragma once
#include "Core/Renderer/Device.h"
#include "Core/Renderer/GPUBuffer.h"
#include "Utils.h"

struct MegaBufferAllocation
{
  uint32_t nBlockIndex;
  uint32_t nVertexOffset;
  uint32_t nFirstIndex;
  uint32_t nIndexCount;
};

class MegaBuffer
{
public:
  struct FreeSegment
  {
    uint32_t nOffset;
    uint32_t nCount;
  };

  struct Block
  {
    Ref<GPUBuffer> vertexBuffer;
    Ref<GPUBuffer> indexBuffer;

    uint32_t nMaxVertices = 0;
    uint32_t nMaxIndices = 0;

    uint32_t nCurrentVertexOffset = 0;
    uint32_t nCurrentIndexOffset = 0;

    Vector<FreeSegment> freeVertices;
    Vector<FreeSegment> freeIndices;
  };

  void Init(Ref<Device> device, uint32_t nMaxVertices, uint32_t nMaxIndices);
  MegaBufferAllocation Upload(const Vector<Vertex> &vertices,
                              const Vector<uint32_t> &indices);

  void Free(const MegaBufferAllocation &alloc);

  const Vector<Block> &GetBlocks() const
  {
    return this->m_blocks;
  }
  uint32_t GetBlockCount() const
  {
    return static_cast<uint32_t>(this->m_blocks.size());
  }

private:
  Ref<Device> m_device;

  Vector<Block> m_blocks;

  uint32_t m_nInitialMaxVertices = 0;
  uint32_t m_nInitialMaxIndices = 0;

  Block CreateBlock(uint32_t nMaxVertices, uint32_t nMaxIndices);
};