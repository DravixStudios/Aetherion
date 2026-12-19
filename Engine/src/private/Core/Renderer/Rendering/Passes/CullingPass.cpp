#include "Core/Renderer/Rendering/Passes/CullingPass.h"
#include "Core/Renderer/Rendering/RenderGraphBuilder.h"

#include <array>

/**
 * Culling pass initialization
 *
 * @param device Logical device
 */
void CullingPass::Init(Ref<Device> device)
{
  this->m_device = device;
}

/**
 * Culling pass initialization
 *
 * @param device Logical device
 * @param nFramesInFlight Frames in flight count
 */
void CullingPass::Init(Ref<Device> device, uint32_t nFramesInFlight)
{
  this->m_device = device;
  this->m_nFramesInFlight = nFramesInFlight;

  this->CreateResources();
  this->CreateDescriptors();
  this->CreatePipeline();
}

/**
 * Culling pass node setup
 *
 * @param builder Render graph builder
 */
void CullingPass::SetupNode(RenderGraphBuilder &builder)
{
  builder.SetComputeOnly();
}

/**
 * Executes the culling pass
 *
 * @param context Graphics context
 * @param graphCtx Render graph context
 * @param nFrameIndex Current frame index (default = 0)
 */
void CullingPass::Execute(Ref<GraphicsContext> context,
                          RenderGraphContext &graphCtx, uint32_t nFrameIndex)
{
  this->m_frustumBuffer->Reset(nFrameIndex);

  Ref<DescriptorSet> cullingSet = this->m_cullingSets[nFrameIndex];

  context->FillBuffer(this->m_countBuffer, 0, 64 * sizeof(uint32_t), 0);
  context->BufferMemoryBarrier(this->m_countBuffer, EAccess::TRANSFER_WRITE,
                               EAccess::SHADER_WRITE);

  if (this->m_nTotalBatches == 0)
  {
    return;
  }

  context->BindPipeline(this->m_computePipeline);
  context->BindDescriptorSets(0, {this->m_cullingSets[nFrameIndex]});

  const uint32_t nGroups = (this->m_nTotalBatches + 255) / 256;

  const GPUMath::Mat4 viewProj = this->m_viewProj;
  Vector4 frustumPlanes[6];
  this->ExtractFrustumPlanes(viewProj, frustumPlanes);

  /* Copy frustum data */
  FrustumData frustumData = {};
  frustumData.viewProj = GPUMath::Transpose(viewProj);
  memcpy(frustumData.frustumPlanes, frustumPlanes, sizeof(frustumPlanes));

  /* Allocate frustum data on the ring buffer */
  uint32_t nFrustumDataOffset = 0;
  void *pFrustumData =
      this->m_frustumBuffer->Allocate(sizeof(frustumData), nFrustumDataOffset);
  memcpy(pFrustumData, &frustumData, sizeof(frustumData));

  /* Push constants */
  struct
  {
    uint32_t nTotalBatches;
    uint32_t nWvpAlignment;
    uint32_t nMaterialAlignment;
    uint32_t nFrustumOffset;
    uint32_t nFrustumAlignment;
    uint32_t nMaxDrawsPerBlock;
  } pushData;

  pushData.nTotalBatches = this->m_nTotalBatches;
  pushData.nWvpAlignment = this->m_wvpBuffer->GetAlignment();
  pushData.nMaterialAlignment = this->m_materialBuffer->GetAlignment();
  pushData.nFrustumOffset = nFrustumDataOffset;
  pushData.nFrustumAlignment = this->m_frustumBuffer->GetAlignment();
  pushData.nMaxDrawsPerBlock = this->m_nMaxBatchesPerBlock;

  context->PushConstants(this->m_pipelineLayout, EShaderStage::COMPUTE, 0,
                         sizeof(pushData), &pushData);

  context->Dispatch(nGroups, 1, 1);

  context->BufferMemoryBarrier(this->m_indirectBuffer->GetBuffer(),
                               EAccess::SHADER_WRITE,
                               EAccess::INDIRECT_COMMAND_READ);
  context->BufferMemoryBarrier(this->m_countBuffer, EAccess::SHADER_WRITE,
                               EAccess::INDIRECT_COMMAND_READ);
}

void CullingPass::CreatePipeline()
{
  /* Compile shader */
  Ref<Shader> computeShader = Shader::CreateShared();
  computeShader->LoadFromGLSL("shaders/GPUCulling.comp", EShaderStage::COMPUTE);

  /* Push constants */
  PushConstantRange pushRange = {};
  pushRange.stage = EShaderStage::COMPUTE;
  pushRange.nOffset = 0;
  pushRange.nSize = 6 * sizeof(uint32_t);

  ComputePipelineCreateInfo pipelineInfo = {};
  pipelineInfo.shader = computeShader;
  pipelineInfo.descriptorSetLayouts = {this->m_setLayout};
  pipelineInfo.pushConstantRanges = {pushRange};

  this->m_computePipeline = this->m_device->CreateComputePipeline(pipelineInfo);
  this->m_pipelineLayout = this->m_computePipeline->GetLayout();
}

/**
 * Creates culling pass resources
 */
void CullingPass::CreateResources()
{
  static constexpr uint32_t MAX_OBJECT = 131072;    // Max objects (2^17)
  static constexpr uint32_t MAX_MATERIALS = 131072; // Max objects (2^17)
  static constexpr uint32_t MAX_BATCHES = 131072;   // Max objects (2^17)
  static constexpr uint32_t MAX_DRAWS = 131072;     // Max objects (2^17)

  /*
      ObjectInstanceData ring buffer

      Alignment: 8 (2 uint32_t)
  */
  RingBufferCreateInfo instanceInfo = {};
  instanceInfo.nAlignment = 8;
  instanceInfo.nFramesInFlight = this->m_nFramesInFlight;
  instanceInfo.nBufferSize = MAX_OBJECT * sizeof(ObjectInstanceData);
  instanceInfo.usage = EBufferUsage::STORAGE_BUFFER;

  this->m_instanceBuffer = this->m_device->CreateRingBuffer(instanceInfo);

  /* MaterialInstanceData ring buffer */
  RingBufferCreateInfo materialInfo = {};
  materialInfo.nAlignment = 64;
  materialInfo.nFramesInFlight = this->m_nFramesInFlight;
  materialInfo.nBufferSize = MAX_MATERIALS * sizeof(MaterialInstanceData);
  materialInfo.usage = EBufferUsage::STORAGE_BUFFER;

  this->m_materialBuffer = this->m_device->CreateRingBuffer(materialInfo);

  /* DrawIndexedIndirectCommand ring buffer */
  RingBufferCreateInfo indirectInfo = {};
  indirectInfo.nAlignment = 32;
  indirectInfo.nFramesInFlight = this->m_nFramesInFlight;
  indirectInfo.nBufferSize = MAX_DRAWS * sizeof(DrawIndexedIndirectCommand);
  indirectInfo.usage =
      EBufferUsage::STORAGE_BUFFER | EBufferUsage::INDIRECT_BUFFER;

  this->m_indirectBuffer = this->m_device->CreateRingBuffer(indirectInfo);

  /* WVP Ring buffer */
  RingBufferCreateInfo wvpInfo = {};
  wvpInfo.nAlignment = 256;
  wvpInfo.nBufferSize = 2 * 1024 * 1024;
  wvpInfo.nFramesInFlight = this->m_nFramesInFlight;
  wvpInfo.usage = EBufferUsage::STORAGE_BUFFER;

  this->m_wvpBuffer = this->m_device->CreateRingBuffer(wvpInfo);

  /* DrawBatch ring buffer */
  RingBufferCreateInfo batchInfo = {};
  batchInfo.nAlignment = 16;
  batchInfo.nBufferSize = sizeof(DrawBatch) * MAX_BATCHES;
  batchInfo.nFramesInFlight = this->m_nFramesInFlight;
  batchInfo.usage = EBufferUsage::STORAGE_BUFFER;

  this->m_batchBuffer = this->m_device->CreateRingBuffer(batchInfo);

  /* Draw count buffer (4 bytes, max 64 blocks) */
  BufferCreateInfo countInfo = {};
  countInfo.sharingMode = ESharingMode::EXCLUSIVE;
  countInfo.nSize = sizeof(uint32_t) * 64;
  countInfo.usage = EBufferUsage::STORAGE_BUFFER | EBufferUsage::TRANSFER_DST |
                    EBufferUsage::INDIRECT_BUFFER;
  countInfo.type = EBufferType::STORAGE_BUFFER;

  this->m_countBuffer = this->m_device->CreateBuffer(countInfo);

  /* Frustum data ring buffer */
  const uint32_t nFrustumDataSize = sizeof(FrustumData);
  const uint32_t nAlignedFrustumSize = NextPowerOf2(nFrustumDataSize);

  RingBufferCreateInfo frustumInfo = {};
  frustumInfo.nAlignment = nAlignedFrustumSize;
  frustumInfo.usage = EBufferUsage::STORAGE_BUFFER;
  frustumInfo.nFramesInFlight = this->m_nFramesInFlight;
  frustumInfo.nBufferSize = nAlignedFrustumSize * this->m_nFramesInFlight;

  this->m_frustumBuffer = this->m_device->CreateRingBuffer(frustumInfo);

  /* Initialize FrameIndirectData */
  this->m_frameData.resize(this->m_nFramesInFlight);
  for (FrameIndirectData &frameData : this->m_frameData)
  {
    frameData.instanceDataOffset = 0;
    frameData.batchDataOffset = 0;
    frameData.indirectDrawOffset = 0;
    frameData.objectCount = 0;
    frameData.wvpOffset = 0;
  }

  Logger::Debug("CullingPass::CreateResources: Culling pass resources created");
}

/**
 * Culling pass descriptor creation
 */
void CullingPass::CreateDescriptors()
{
  Vector<DescriptorSetLayoutBinding> bindings(7);

  /* Binding 0: Instance data (ObjectInstanceData) */
  bindings[0].nBinding = 0;
  bindings[0].nDescriptorCount = 1;
  bindings[0].stageFlags = EShaderStage::COMPUTE | EShaderStage::VERTEX;
  bindings[0].descriptorType = EDescriptorType::STORAGE_BUFFER;

  /* Binding 1: Material data (MaterialInstanceData) */
  bindings[1].nBinding = 1;
  bindings[1].nDescriptorCount = 1;
  bindings[1].stageFlags =
      EShaderStage::COMPUTE | EShaderStage::VERTEX | EShaderStage::FRAGMENT;
  bindings[1].descriptorType = EDescriptorType::STORAGE_BUFFER;

  /* Binding 2: Draw batches (DrawBatch) */
  bindings[2].nBinding = 2;
  bindings[2].nDescriptorCount = 1;
  bindings[2].stageFlags = EShaderStage::COMPUTE;
  bindings[2].descriptorType = EDescriptorType::STORAGE_BUFFER;

  /* Binding 3: Output commands (DrawIndexedIndirectCommand) */
  bindings[3].nBinding = 3;
  bindings[3].nDescriptorCount = 1;
  bindings[3].stageFlags = EShaderStage::COMPUTE;
  bindings[3].descriptorType = EDescriptorType::STORAGE_BUFFER;

  /* Binding 4: Draw count */
  bindings[4].nBinding = 4;
  bindings[4].nDescriptorCount = 1;
  bindings[4].stageFlags = EShaderStage::COMPUTE;
  bindings[4].descriptorType = EDescriptorType::STORAGE_BUFFER;

  /* Binding 5: WVP Ring buffer (read only) */
  bindings[5].nBinding = 5;
  bindings[5].nDescriptorCount = 1;
  bindings[5].stageFlags = EShaderStage::COMPUTE | EShaderStage::VERTEX;
  bindings[5].descriptorType = EDescriptorType::STORAGE_BUFFER;

  /* Binding 6: Frustum data ring buffer */
  bindings[6].nBinding = 6;
  bindings[6].nDescriptorCount = 1;
  bindings[6].stageFlags = EShaderStage::COMPUTE;
  bindings[6].descriptorType = EDescriptorType::STORAGE_BUFFER;

  /* Create descriptor set layout */
  DescriptorSetLayoutCreateInfo layoutInfo = {};
  layoutInfo.bindings = bindings;

  this->m_setLayout = this->m_device->CreateDescriptorSetLayout(layoutInfo);

  Logger::Debug("CullingPass::CreateDescriptors: Culling pass descriptor set "
                "layout created");

  /* Create descriptor pool */
  DescriptorPoolSize poolSize = {};
  poolSize.type = EDescriptorType::STORAGE_BUFFER;
  poolSize.nDescriptorCount = 7 * this->m_nFramesInFlight;

  DescriptorPoolCreateInfo poolInfo = {};
  poolInfo.nMaxSets = this->m_nFramesInFlight;
  poolInfo.poolSizes = {poolSize};

  this->m_pool = this->m_device->CreateDescriptorPool(poolInfo);

  /* Allocate descriptor sets */
  this->m_cullingSets.resize(this->m_nFramesInFlight);

  for (uint32_t i = 0; i < this->m_nFramesInFlight; i++)
  {
    this->m_cullingSets[i] =
        this->m_device->CreateDescriptorSet(this->m_pool, this->m_setLayout);
  }

  /* Writes descriptor sets */
  Vector<DescriptorBufferInfo> bufferInfos(7);

  std::array<uint32_t, 7> frameSizes = {
      this->m_instanceBuffer->GetPerFrameSize(), // 0
      this->m_materialBuffer->GetPerFrameSize(), // 1
      this->m_batchBuffer->GetPerFrameSize(),    // 2
      this->m_indirectBuffer->GetPerFrameSize(), // 3
      0,                                         // 4 (Is not per frame)
      this->m_wvpBuffer->GetPerFrameSize(),      // 5
      this->m_frustumBuffer->GetPerFrameSize(),  // 6
  };

  /* Binding 0: Instance data */
  bufferInfos[0].buffer = this->m_instanceBuffer->GetBuffer();
  bufferInfos[0].nOffset = 0;
  bufferInfos[0].nRange = this->m_instanceBuffer->GetPerFrameSize();

  /* Binding 1: Material data */
  bufferInfos[1].buffer = this->m_materialBuffer->GetBuffer();
  bufferInfos[1].nOffset = 0;
  bufferInfos[1].nRange = this->m_materialBuffer->GetPerFrameSize();

  /* Binding 2: Batch data */
  bufferInfos[2].buffer = this->m_batchBuffer->GetBuffer();
  bufferInfos[2].nOffset = 0;
  bufferInfos[2].nRange = this->m_batchBuffer->GetPerFrameSize();

  /* Binding 3: Output commands */
  bufferInfos[3].buffer = this->m_indirectBuffer->GetBuffer();
  bufferInfos[3].nOffset = 0;
  bufferInfos[3].nRange = this->m_indirectBuffer->GetPerFrameSize();

  /* Binding 4: Draw count */
  bufferInfos[4].buffer = this->m_countBuffer;
  bufferInfos[4].nOffset = 0;
  bufferInfos[4].nRange = 64 * sizeof(uint32_t);

  /* Binding 5: WVP Buffer */
  bufferInfos[5].buffer = this->m_wvpBuffer->GetBuffer();
  bufferInfos[5].nOffset = 0;
  bufferInfos[5].nRange = this->m_wvpBuffer->GetPerFrameSize();

  /* Binding 6: Frustum buffer */
  bufferInfos[6].buffer = this->m_frustumBuffer->GetBuffer();
  bufferInfos[6].nOffset = 0;
  bufferInfos[6].nRange = this->m_frustumBuffer->GetPerFrameSize();

  for (uint32_t i = 0; i < this->m_nFramesInFlight; i++)
  {
    Ref<DescriptorSet> set = this->m_cullingSets[i];

    for (uint32_t j = 0; j < 7; j++)
    {
      DescriptorBufferInfo &bufferInfo = bufferInfos[j];
      bufferInfo.nOffset = frameSizes[j] * i;
      set->WriteBuffer(j, 0, bufferInfo);
    }
    set->UpdateWrites();
  }
}

void CullingPass::ExtractFrustumPlanes(const GPUMath::Mat4 &viewProj,
                                       Vector4 planes[6])
{
  /* Left plane */
  planes[0] =
      Vector4(viewProj[3][0] + viewProj[0][0], viewProj[3][1] + viewProj[0][1],
              viewProj[3][2] + viewProj[0][2], viewProj[3][3] + viewProj[0][3]);

  /* Right plane */
  planes[1] =
      Vector4(viewProj[3][0] - viewProj[0][0], viewProj[3][1] - viewProj[0][1],
              viewProj[3][2] - viewProj[0][2], viewProj[3][3] - viewProj[0][3]);

  /* Bottom plane */
  planes[2] =
      Vector4(viewProj[3][0] + viewProj[1][0], viewProj[3][1] + viewProj[1][1],
              viewProj[3][2] + viewProj[1][2], viewProj[3][3] + viewProj[1][3]);

  /* Top plane */
  planes[3] =
      Vector4(viewProj[3][0] - viewProj[1][0], viewProj[3][1] - viewProj[1][1],
              viewProj[3][2] - viewProj[1][2], viewProj[3][3] - viewProj[1][3]);

  /* Near plane (Vulkan depth range 0..1) */
  planes[4] =
      Vector4(viewProj[2][0], viewProj[2][1], viewProj[2][2], viewProj[2][3]);

  /* Far plane */
  planes[5] =
      Vector4(viewProj[3][0] - viewProj[2][0], viewProj[3][1] - viewProj[2][1],
              viewProj[3][2] - viewProj[2][2], viewProj[3][3] - viewProj[2][3]);

  /* Normalize planes */
  for (uint32_t i = 0; i < 6; i++)
  {
    const float length =
        Vector3::Length(Vector3(planes[i].x, planes[i].y, planes[i].z));
    planes[i] /= length;
  }
}