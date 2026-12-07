#include "Core/Renderer/MegaBuffer.h"

/**
* Mega Buffer initialization
* 
* @param device Logical device
* @param nMaxVertices Max vertex count
* @param nMaxIndices Max index count
*/
void
MegaBuffer::Init(Ref<Device> device, u32 nMaxVertices, u32 nMaxIndices) {
	this->m_device = device;
	
	this->m_nInitialMaxVertices = nMaxVertices;
	this->m_nInitialMaxIndices = nMaxIndices;

	const Block block = this->CreateBlock(nMaxVertices, nMaxIndices);
	this->m_blocks.push_back(block);
}

/**
* Upload to the Mega buffer
* 
* @param vertices Vertices
* @param indices Indices
* 
* @returns Mega buffer allocation data
*/
MegaBufferAllocation
MegaBuffer::Upload(const Vector<Vertex>& vertices, const Vector<u32>& indices) {
	const u32 nVertexCount = static_cast<u32>(vertices.size());
	const u32 nIndexCount = static_cast<u32>(indices.size());
	
	/* Check if fits inside of a free memory allocation */
	Vector<Block>& blocks = this->m_blocks;
	for (u32 nBlockIdx = 0; nBlockIdx < blocks.size(); nBlockIdx++) {
		Block& block = blocks[nBlockIdx];

		if (block.freeVertices.empty() || block.freeIndices.empty())
			continue;

		/* Get vertex iterator for free segment */
		Vector<FreeSegment>::const_iterator vertexIter = std::find_if(
			block.freeVertices.begin(),
			block.freeVertices.end(), 
			[nVertexCount](const FreeSegment& segment) {
				return segment.nCount >= nVertexCount;
			}
		);

		if (vertexIter == block.freeVertices.end())
			continue;

		/* Get index iterator for free segment */
		Vector<FreeSegment>::const_iterator indexIter = std::find_if(
			block.freeIndices.begin(),
			block.freeIndices.end(),
			[nIndexCount](const FreeSegment& segment) {
				return segment.nCount >= nIndexCount;
			}
		);

		if (indexIter == block.freeIndices.end())
			continue;

		/* Calculate vertices and indices index */
		const u32 nVertexSegmentIdx = vertexIter - block.freeVertices.begin();
		const u32 nIndexSegmentIdx = indexIter - block.freeIndices.begin();

		const FreeSegment vertexSegment = block.freeVertices[nVertexSegmentIdx];
		const FreeSegment indexSegment = block.freeIndices[nIndexSegmentIdx];
	
		/* Create staging vertex and index buffers */
		BufferCreateInfo bufferInfo = { };
		bufferInfo.pcData = vertices.data();
		bufferInfo.nSize = nVertexCount * sizeof(Vertex);
		bufferInfo.sharingMode = ESharingMode::EXCLUSIVE;
		bufferInfo.type = EBufferType::STAGING_BUFFER;
		bufferInfo.usage = EBufferUsage::TRANSFER_SRC;

		Ref<GPUBuffer> stagingVertex = this->m_device->CreateBuffer(bufferInfo);

		bufferInfo.pcData = indices.data();
		bufferInfo.nSize = nIndexCount * sizeof(u32);

		Ref<GPUBuffer> stagingIndex = this->m_device->CreateBuffer(bufferInfo);

		/* Copy staging buffers */
		block.vertexBuffer->CopyBuffer(
			stagingVertex,
			nVertexCount * sizeof(Vertex), 
			vertexSegment.nCount * sizeof(Vertex)
		);

		block.indexBuffer->CopyBuffer(
			stagingIndex,
			nIndexCount * sizeof(u32),
			indexSegment.nCount * sizeof(u32)
		);

		/* TODO: Modify segments to don't lose all of the segment space */

		/* Create a megabuffer allocation */
		MegaBufferAllocation alloc = { };
		alloc.nBlockIndex = nBlockIdx;
		alloc.nVertexOffset = block.nCurrentVertexOffset;
		alloc.nFirstIndex = block.nCurrentIndexOffset;
		alloc.nIndexCount = nIndexCount;

		return alloc;
	}

	/* Get the last block */
	const Block& currentBlock = this->m_blocks.back();

	const bool bVertexFits = (currentBlock.nCurrentVertexOffset + nVertexCount) <= currentBlock.nMaxVertices;
	const bool bIndexFits = (currentBlock.nCurrentIndexOffset + nIndexCount) <= currentBlock.nMaxIndices;

	/* If it doesn't fit, create a new block with the double of capacity */
	if (!bVertexFits || !bIndexFits) {
		u32 nNewMaxVertices = currentBlock.nMaxVertices * 2;
		u32 nNewMaxIndices = currentBlock.nMaxIndices * 2;

		/* Assert new block can store the mesh */
		nNewMaxVertices = std::max(nNewMaxVertices, nVertexCount);
		nNewMaxIndices = std::max(nNewMaxIndices, nIndexCount);

		this->m_blocks.push_back(this->CreateBlock(nNewMaxVertices, nNewMaxIndices));
	}

	/* Create index and vertex staging buffers */
	BufferCreateInfo bufferInfo = { };
	bufferInfo.pcData = vertices.data();
	bufferInfo.nSize = nVertexCount * sizeof(Vertex);
	bufferInfo.sharingMode = ESharingMode::EXCLUSIVE;
	bufferInfo.type = EBufferType::STAGING_BUFFER;
	bufferInfo.usage = EBufferUsage::TRANSFER_SRC;
	
	Ref<GPUBuffer> stagingVertex = this->m_device->CreateBuffer(bufferInfo);

	bufferInfo.pcData = indices.data();
	bufferInfo.nSize = nIndexCount * sizeof(u32);

	Ref<GPUBuffer> stagingIndex = this->m_device->CreateBuffer(bufferInfo);

	/* Write on the block (it can be a new block) */
	Block& targetBlock = this->m_blocks.back();
	u32 nBlockIdx = static_cast<u32>(this->m_blocks.size() - 1);

	MegaBufferAllocation alloc = { };
	alloc.nBlockIndex = nBlockIdx;
	alloc.nVertexOffset = targetBlock.nCurrentVertexOffset;
	alloc.nFirstIndex = targetBlock.nCurrentIndexOffset;
	alloc.nIndexCount = nIndexCount;

	targetBlock.vertexBuffer->CopyBuffer(
		stagingVertex,
		nVertexCount * sizeof(Vertex), 
		targetBlock.nCurrentVertexOffset * sizeof(Vertex)
	);

	targetBlock.indexBuffer->CopyBuffer(
		stagingIndex, 
		nIndexCount * sizeof(u32), 
		targetBlock.nCurrentIndexOffset * sizeof(u32)
	);

	targetBlock.nCurrentVertexOffset += nVertexCount;
	targetBlock.nCurrentIndexOffset += nIndexCount;

	stagingVertex = Ref<GPUBuffer>();
	stagingIndex = Ref<GPUBuffer>();

	return alloc;
}

void 
MegaBuffer::Free(const MegaBufferAllocation& alloc) {
	if (alloc.nBlockIndex >= this->m_blocks.size()) return;

	Block& block = this->m_blocks[alloc.nBlockIndex];

	block.freeVertices.push_back({ alloc.nVertexOffset, alloc.nIndexCount });
	block.freeIndices.push_back({ alloc.nFirstIndex, alloc.nIndexCount });
}

MegaBuffer::Block
MegaBuffer::CreateBlock(u32 nMaxVertices, u32 nMaxIndices) {
	Block block = { };
	block.nMaxVertices = nMaxVertices,
	block.nMaxIndices = nMaxIndices;

	/* Create VBO */
	BufferCreateInfo vboInfo = { };
	vboInfo.nSize = nMaxVertices * sizeof(Vertex);
	vboInfo.type = EBufferType::VERTEX_BUFFER;
	vboInfo.usage = EBufferUsage::VERTEX_BUFFER | EBufferUsage::TRANSFER_DST;
	vboInfo.sharingMode = ESharingMode::EXCLUSIVE;
	
	block.vertexBuffer = this->m_device->CreateBuffer(vboInfo);

	/* Create IBO */
	BufferCreateInfo iboInfo = { };
	iboInfo.nSize = nMaxIndices * sizeof(u32);
	iboInfo.type = EBufferType::INDEX_BUFFER;
	iboInfo.usage = EBufferUsage::INDEX_BUFFER | EBufferUsage::TRANSFER_DST;
	iboInfo.sharingMode = ESharingMode::EXCLUSIVE;

	block.indexBuffer = this->m_device->CreateBuffer(iboInfo);

	return block;
}