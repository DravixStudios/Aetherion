#pragma once
#include "Utils.h"
#include "Core/Renderer/Device.h"
#include "Core/Renderer/GPUBuffer.h"

struct MegaBufferAllocation {
	u32 nBlockIndex;
	u32 nVertexOffset;
	u32 nFirstIndex;
	u32 nIndexCount;
};


class MegaBuffer {
public:
	struct FreeSegment {
		u32 nOffset;
		u32 nCount;
	};

	struct Block {
		Ref<GPUBuffer> vertexBuffer;
		Ref<GPUBuffer> indexBuffer;

		u32 nMaxVertices = 0;
		u32 nMaxIndices = 0;

		u32 nCurrentVertexOffset = 0;
		u32 nCurrentIndexOffset = 0;

		Vector<FreeSegment> freeVertices;
		Vector<FreeSegment> freeIndices;
	};

	void Init(Ref<Device> device, u32 nMaxVertices, u32 nMaxIndices);
	MegaBufferAllocation Upload(const Vector<Vertex>& vertices, const Vector<u32>& indices);

	void Free(const MegaBufferAllocation& alloc);

	const Vector<Block>& GetBlocks() const { return this->m_blocks; }
	u32 GetBlockCount() const { return static_cast<u32>(this->m_blocks.size()); }
private:
	Ref<Device> m_device;

	Vector<Block> m_blocks;

	u32 m_nInitialMaxVertices = 0;
	u32 m_nInitialMaxIndices = 0;

	Block CreateBlock(u32 nMaxVertices, u32 nMaxIndices);
};