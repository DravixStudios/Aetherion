#include "Core/Renderer/Rendering/Passes/ShadowPass.h"
#include "Core/Renderer/Rendering/RenderGraphBuilder.h"
#include "Core/Renderer/Rendering/RenderGraphContext.h"

#include <algorithm>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>
#include <ranges>

#include "Shared.Common.h"

/**
 * Shadow pass initialization
 *
 * @param device Logical device
 */
void ShadowPass::Init(Ref<Device> device)
{
  this->m_device = device;
}

/**
 * Shadow pass initialization
 *
 * @param device Logical device
 * @param nFramesInFlight Frames in flight count
 */
void ShadowPass::Init(Ref<Device> device, uint32_t nFramesInFlight)
{
  this->m_device = device;
  this->m_nFramesInFlight = nFramesInFlight;
}

/**
 * Resizes the shadow pass
 *
 * @param nWidth New width
 * @param nHeight New height
 */
void ShadowPass::Resize(uint32_t nWidth, uint32_t nHeight)
{
  this->SetDimensions(nWidth, nHeight);
}

/**
 * Shadow pass node setup
 *
 * @param builder Render graph builder
 */
void ShadowPass::SetupNode(RenderGraphBuilder &builder)
{
  builder.SetDimensions(this->m_nWidth, this->m_nHeight);
  builder.SetComputeOnly();
}

/**
 * Executes the shadow pass
 *
 * @param context Graphics context
 * @param graphCtx Render graph context
 * @param nFrameIdx Current frame index
 */
void ShadowPass::Execute(Ref<GraphicsContext> context,
                         RenderGraphContext &graphCtx, uint32_t nFrameIdx)
{
  this->m_shadowFrustumBuffer->Reset(nFrameIdx);

  this->CalculateCascadeSplits();

  struct CascadeShaderData
  {
    GPUMath::Mat4 cascadeViewProj[CSM_CASCADE_COUNT];
    Vector4 cascadeSplits; /* x=split0, y=split1, z=split2, w=split3 */
  } shaderData;

  for (uint32_t i = 0; i < CSM_CASCADE_COUNT; i++)
  {
    shaderData.cascadeViewProj[i] =
        GPUMath::Transpose(this->m_cascades[i].viewProj);
  }

  shaderData.cascadeSplits =
      Vector4(this->m_cascades[0].splitDepth, this->m_cascades[1].splitDepth,
              this->m_cascades[2].splitDepth, this->m_cascades[3].splitDepth);

  this->m_cascadeBuff->Reset(nFrameIdx);

  uint32_t nOffset = 0;
  void *pData = this->m_cascadeBuff->Allocate(sizeof(shaderData), nOffset);
  memcpy(pData, &shaderData, sizeof(shaderData));

  struct ShadowPushConstants
  {
    GPUMath::Mat4 lightViewProj;
    uint32_t nWvpAlignment;
  };

  Viewport vp = {0.f,
                 0.f,
                 static_cast<float>(CSM_SHADOW_MAP_SIZE),
                 static_cast<float>(CSM_SHADOW_MAP_SIZE),
                 0.f,
                 1.f};

  const Rect2D scissor = {{0, 0}, {CSM_SHADOW_MAP_SIZE, CSM_SHADOW_MAP_SIZE}};

  for (uint32_t i = 0; i < CSM_CASCADE_COUNT; i++)
  {
    this->DispatchShadowCulling(context, i, nFrameIdx);

    ClearValue clearValue = {};
    clearValue.depthStencil.depth = 1.f;
    clearValue.depthStencil.stencil = 0;

    RenderPassBeginInfo beginInfo = {};
    beginInfo.renderPass = this->m_shadowRenderPass;
    beginInfo.framebuffer = this->m_cascadeFramebuffers[i];
    beginInfo.renderArea = scissor;
    beginInfo.clearValues = Vector{clearValue};

    context->BeginRenderPass(beginInfo);
    context->BindPipeline(this->m_pipeline);
    context->SetViewport(vp);
    context->SetScissor(scissor);

    ShadowPushConstants pc = {};
    pc.lightViewProj = GPUMath::Transpose(this->m_cascades[i].viewProj);
    pc.nWvpAlignment = this->m_pCullingPass->GetWVPBuffer()->GetAlignment();

    context->PushConstants(this->m_pipelineLayout, EShaderStage::VERTEX, 0,
                           sizeof(GPUMath::Mat4) + sizeof(uint32_t), &pc);

    Ref<GPURingBuffer> indirectBuff = this->m_shadowIndirectBuffers[i];
    indirectBuff->Reset(nFrameIdx);
    context->BindDescriptorSets(0, {this->m_sceneSet});

    const uint32_t nBaseOffset = indirectBuff->GetPerFrameSize() * nFrameIdx;
    uint32_t nCurrentOffset = nBaseOffset;
    MAYBE_UNUSED uint32_t nTotalBatches =
        this->m_pCullingPass->GetTotalBatches();

    for (uint32_t j = 0; j < this->m_nBlockCount; j++)
    {
      Ref<GPUBuffer> VBO = this->m_blocks[j].vertexBuffer;
      Ref<GPUBuffer> IBO = this->m_blocks[j].indexBuffer;

      context->BindVertexBuffers({VBO});
      context->BindIndexBuffer(IBO, EIndexType::UINT32);

      Ref<GPURingBuffer> countBuffer = this->m_shadowCountBuffers[i];
      const uint32_t nCountOffset = nFrameIdx * j * sizeof(uint32_t);

      context->DrawIndexedIndirect(
          indirectBuff->GetBuffer(), nCurrentOffset,
          this->m_shadowCountBuffers[i]->GetBuffer(), nCountOffset,
          this->m_pCullingPass->GetMaxBatchesPerBlock(),
          sizeof(DrawIndexedIndirectCommand));

      nCurrentOffset += this->m_pCullingPass->GetMaxBatchesPerBlock() *
                        sizeof(DrawIndexedIndirectCommand);
    }

    context->EndRenderPass();
  }
}

void ShadowPass::SetCameraData(const GPUMath::Mat4 &view,
                               const GPUMath::Mat4 &proj, float nearPlane,
                               float farPlane)
{
  this->m_cameraView = view;
  this->m_cameraProj = proj;
  this->m_nearPlane = nearPlane;
  this->m_farPlane = farPlane;
}

void ShadowPass::SetSceneData(Ref<DescriptorSet> sceneSet,
                              Ref<DescriptorSetLayout> sceneSetLayout,
                              const Vector<MegaBuffer::Block> &blocks,
                              uint32_t nBlockCount)
{
  this->m_sceneSet = sceneSet;
  this->m_sceneSetLayout = sceneSetLayout;
  this->m_blocks = blocks;
  this->m_nBlockCount = nBlockCount;

  if (!this->m_bResourcesCreated)
  {
    this->CreateShadowResources();
    this->CreateCullingResources();
    this->CreatePipeline();
  }
}

/**
 * Calculate cascade splits (Logarithmic PSSM)
 */
void ShadowPass::CalculateCascadeSplits()
{
  /*
      PSSM (Practical Split Scheme) combines
      logarithmic and uniform distribution for
      better results

      lambda = blend factor (0 = uniform, 1 = logarithmic)
  */
  static constexpr float kLambda = 0.8f;

  float splits[CSM_CASCADE_COUNT + 1];
  splits[0] = this->m_nearPlane;

  for (uint32_t i = 1; i <= CSM_CASCADE_COUNT; i++)
  {
    const float p =
        static_cast<float>(i) / static_cast<float>(CSM_CASCADE_COUNT);

    const float logSplit =
        this->m_nearPlane * std::pow(this->m_farPlane / this->m_nearPlane, p);

    const float uniformSplit =
        this->m_nearPlane + (this->m_farPlane - this->m_nearPlane) * p;

    splits[i] = kLambda * logSplit + (1.f - kLambda) * uniformSplit;
  }

  for (uint32_t i = 0; i < CSM_CASCADE_COUNT; i++)
  {
    this->m_cascades[i].splitDepth = splits[i + 1];
    this->CalculateCascadeViewProj(i, splits[i], splits[i + 1]);
  }
}

/**
 * Calculates the stable view-projection matrix for a shadow cascade.
 *
 * Steps:
 * - Construct the cascade sub-frustum in world space.
 * - Compute the bounding sphere (center and radius) enclosing the sub-frustum.
 * - Construct a light view matrix looking at the sphere center from the sun
 * direction.
 * - Create a rotation-invariant orthographic projection centered on the sphere.
 * - Apply texel snapping to the projection matrix to eliminate shimmering
 * during translation.
 *
 * @param nCascadeIdx Cascade index
 * @param nearSplit Near split
 * @param farSplit Far split
 */
void ShadowPass::CalculateCascadeViewProj(uint32_t nCascadeIdx, float nearSplit,
                                          float farSplit)
{
  /* Calculate local center */
  const float tanHalfFOVY = 1.f / std::abs(this->m_cameraProj[1][1]);
  const float aspect =
      std::abs(this->m_cameraProj[1][1] / this->m_cameraProj[0][0]);

  const float hn = nearSplit * tanHalfFOVY;
  const float wn = hn * aspect;
  const float hf = farSplit * tanHalfFOVY;
  const float wf = hf * aspect;

  const Vector3 localCorners[8] = {
      {-wn, hn, -nearSplit}, {wn, hn, -nearSplit},
      {wn, -hn, -nearSplit}, {-wn, -hn, -nearSplit},

      {-wf, hf, -farSplit},  {wf, hf, -farSplit},
      {wf, -hf, -farSplit},  {-wf, -hf, -farSplit},

  };

  Vector3 localCenter(0.f);
  for (const Vector3 &corner : localCorners)
  {
    localCenter += corner;
  }

  localCenter /= 8.f;

  float radius = 0.f;
  for (const Vector3 &corner : localCorners)
  {
    radius = std::max(radius, Vector3::Distance(localCenter, corner));
  }

  const GPUMath::Mat4 cameraWorld = GPUMath::Inverse(this->m_cameraView);
  const Vector3 worldCenter = Vector3(cameraWorld * Vector4(localCenter, 1.f));

  /* Stable light direction and view matrix */
  const Vector3 lightDir = Vector3::Normalize(this->m_sunDirection);
  const Vector3 up = (std::abs(lightDir.y) > .99f) ? Vector3(0.f, 0.f, 1.f)
                                                   : Vector3(0.f, 1.f, 0.f);

  const GPUMath::Mat4 lightView =
      GPUMath::LookAt(worldCenter + lightDir * radius, worldCenter, up);

  /* Orthographic projection centered on the sphere */
  GPUMath::Mat4 lightOrtho = GPUMath::OrthographicRH(
      2.f * radius, 2.f * radius, -radius * 10.f, radius * 10.f);

  /* Correction Matrix (Flip Y + Map Z 0..1) */
  const GPUMath::Mat4 correction =
      GPUMath::Mat4(1.0f, 0.0f, 0.0f, 0.0f, 0.0f, -1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                    0.5f, 0.5f, 0.0f, 0.0f, 0.0f, 1.0f);
  lightOrtho = correction * lightOrtho;

  /*  Eliminate shimmering by snapping the light-space origin to texel
   * increments */
  const GPUMath::Mat4 shadowMatrix = lightOrtho * lightView;
  Vector4 shadowOrigin = shadowMatrix * Vector4(0.f, 0.f, 0.f, 1.f);

  const float shadowMapSize = static_cast<float>(CSM_SHADOW_MAP_SIZE);
  shadowOrigin *= shadowMapSize / 2.f;

  const Vector4 roundedOrigin = Vector4::Round(shadowOrigin);
  Vector4 roundOffset = roundedOrigin - shadowOrigin;
  roundOffset = roundOffset * (2.f / shadowMapSize);
  roundOffset.z = 0.f;
  roundOffset.w = 0.f;

  lightOrtho[0].Set(3, lightOrtho[0][3] + roundOffset.x);
  lightOrtho[1].Set(3, lightOrtho[1][3] + roundOffset.y);
  lightOrtho[2].Set(3, lightOrtho[2][3] + roundOffset.z);
  lightOrtho[3].Set(3, lightOrtho[3][3] + roundOffset.w);

  this->m_cascades[nCascadeIdx].viewProj = lightOrtho * lightView;

  /*
      HOLD ON! If you're here, it's because you're researching about
      how Aetherion calculates it's shadow cascades...

      Take a break and listen to this banger:
      https://open.spotify.com/track/2b0Aosp8Qa3Gt3AVvp2DJl?si=b9e99bb1c8864d78
  */
}

/**
 * Creates shadow resources
 */
void ShadowPass::CreateShadowResources()
{
  /* Texture array for the cascades */
  TextureCreateInfo texInfo = {};
  texInfo.extent = {CSM_SHADOW_MAP_SIZE, CSM_SHADOW_MAP_SIZE, 1};
  texInfo.format = GPUFormat::D32_FLOAT;
  texInfo.nMipLevels = 1;
  texInfo.nArrayLayers = CSM_CASCADE_COUNT;
  texInfo.samples = ESampleCount::SAMPLE_1;
  texInfo.tiling = ETextureTiling::OPTIMAL;
  texInfo.usage =
      ETextureUsage::DEPTH_STENCIL_ATTACHMENT | ETextureUsage::SAMPLED;
  texInfo.sharingMode = ESharingMode::EXCLUSIVE;
  texInfo.imageType = ETextureDimensions::TYPE_2D;
  texInfo.initialLayout = ETextureLayout::UNDEFINED;

  this->m_shadowArray = this->m_device->CreateTexture(texInfo);

  /* Image view for the whole array */
  ImageViewCreateInfo arrayViewInfo = {};
  arrayViewInfo.image = this->m_shadowArray;
  arrayViewInfo.viewType = EImageViewType::TYPE_2D_ARRAY;
  arrayViewInfo.format = GPUFormat::D32_FLOAT;
  arrayViewInfo.subresourceRange.aspectMask = EImageAspect::DEPTH;
  arrayViewInfo.subresourceRange.nBaseArrayLayer = 0;
  arrayViewInfo.subresourceRange.nLayerCount = CSM_CASCADE_COUNT;
  arrayViewInfo.subresourceRange.nBaseMipLevel = 0;
  arrayViewInfo.subresourceRange.nLevelCount = 1;

  this->m_shadowArrayView = this->m_device->CreateImageView(arrayViewInfo);

  /* One image view per cascade */
  this->m_cascadeViews.resize(CSM_CASCADE_COUNT);
  for (uint32_t i = 0; i < CSM_CASCADE_COUNT; i++)
  {
    ImageViewCreateInfo viewInfo = {};
    viewInfo.format = GPUFormat::D32_FLOAT;
    viewInfo.image = this->m_shadowArray;
    viewInfo.viewType = EImageViewType::TYPE_2D;
    viewInfo.subresourceRange.aspectMask = EImageAspect::DEPTH;
    viewInfo.subresourceRange.nBaseArrayLayer = i;
    viewInfo.subresourceRange.nLayerCount = 1;
    viewInfo.subresourceRange.nBaseMipLevel = 0;
    viewInfo.subresourceRange.nLevelCount = 1;

    this->m_cascadeViews[i] = this->m_device->CreateImageView(viewInfo);
  }

  /* Create shadow sampler */
  SamplerCreateInfo samplerInfo = {};
  samplerInfo.minFilter = EFilter::LINEAR;
  samplerInfo.magFilter = EFilter::LINEAR;
  samplerInfo.mipmapMode = EMipmapMode::MIPMAP_MODE_NEAREST;
  samplerInfo.addressModeU = EAddressMode::CLAMP_TO_BORDER;
  samplerInfo.addressModeV = EAddressMode::CLAMP_TO_BORDER;
  samplerInfo.addressModeW = EAddressMode::CLAMP_TO_BORDER;
  samplerInfo.borderColor = EBorderColor::FLOAT_OPAQUE_WHITE;
  samplerInfo.bCompareEnable = false;
  samplerInfo.compareOp = ECompareOp::NEVER;
  samplerInfo.bAnisotropyEnable = false;
  samplerInfo.minLod = 0.f;
  samplerInfo.maxLod = 1.f;

  this->m_shadowSampler = this->m_device->CreateSampler(samplerInfo);

  /* Shadow render pass */
  AttachmentDescription depthAttachment = {};
  depthAttachment.format = GPUFormat::D32_FLOAT;
  depthAttachment.sampleCount = ESampleCount::SAMPLE_1;
  depthAttachment.initialLayout = EImageLayout::UNDEFINED;
  depthAttachment.finalLayout = EImageLayout::SHADER_READ_ONLY;
  depthAttachment.loadOp = EAttachmentLoadOp::CLEAR;
  depthAttachment.storeOp = EAttachmentStoreOp::STORE;
  depthAttachment.stencilLoadOp = EAttachmentLoadOp::DONT_CARE;
  depthAttachment.stencilStoreOp = EAttachmentStoreOp::DONT_CARE;

  SubpassDescription subpass = {};
  subpass.depthStencilAttachment = {0, EImageLayout::DEPTH_STENCIL_ATTACHMENT};
  subpass.colorAttachments = {};
  subpass.bHasDepthStencil = true;

  SubpassDependency inDependency = {};
  inDependency.nSrcSubpass = SUBPASS_EXTERNAL;
  inDependency.nDstSubpass = 0;
  inDependency.srcStageMask = EPipelineStage::FRAGMENT_SHADER;
  inDependency.dstStageMask = EPipelineStage::EARLY_FRAGMENT_TESTS;
  inDependency.srcAccessMask = EAccess::SHADER_READ;
  inDependency.dstAccessMask = EAccess::DEPTH_STENCIL_WRITE;

  SubpassDependency outDependency = {};
  outDependency.nSrcSubpass = 0;
  outDependency.nDstSubpass = SUBPASS_EXTERNAL;
  outDependency.srcStageMask = EPipelineStage::LATE_FRAGMENT_TESTS;
  outDependency.dstStageMask = EPipelineStage::FRAGMENT_SHADER;
  outDependency.srcAccessMask = EAccess::DEPTH_STENCIL_WRITE;
  outDependency.dstAccessMask = EAccess::SHADER_READ;

  RenderPassCreateInfo rpInfo = {};
  rpInfo.attachments = Vector{depthAttachment};
  rpInfo.subpasses = Vector{subpass};
  rpInfo.dependencies = Vector{inDependency, outDependency};

  this->m_shadowRenderPass = this->m_device->CreateRenderPass(rpInfo);

  /* Create framebuffers */
  this->m_cascadeFramebuffers.resize(CSM_CASCADE_COUNT);
  for (uint32_t i = 0; i < CSM_CASCADE_COUNT; i++)
  {
    FramebufferCreateInfo fbInfo = {};
    fbInfo.renderPass = this->m_shadowRenderPass;
    fbInfo.attachments = {this->m_cascadeViews[i]};
    fbInfo.nWidth = CSM_SHADOW_MAP_SIZE;
    fbInfo.nHeight = CSM_SHADOW_MAP_SIZE;
    fbInfo.nLayers = 1;

    this->m_cascadeFramebuffers[i] = this->m_device->CreateFramebuffer(fbInfo);
  }

  /*
      Cascade data UBO

      CascadeData {
          mat4 cascadeViewProj[4];
          vec4 cascadeSplits;
      }
  */
  const uint32_t nUBOSize =
      sizeof(GPUMath::Mat4) * CSM_CASCADE_COUNT + sizeof(Vector4);
  const uint32_t nAlignedSize = NextPowerOf2(nUBOSize);

  RingBufferCreateInfo uboInfo = {};
  uboInfo.nAlignment = nAlignedSize;
  uboInfo.nBufferSize = nAlignedSize * this->m_nFramesInFlight;
  uboInfo.nFramesInFlight = this->m_nFramesInFlight;
  uboInfo.usage = EBufferUsage::UNIFORM_BUFFER;

  this->m_cascadeBuff = this->m_device->CreateRingBuffer(uboInfo);

  this->m_bResourcesCreated = true;
}

void ShadowPass::CreateCullingResources()
{
  static constexpr uint32_t MAX_DRAWS = 131072;

  /* One indirect buffer and count buffer per cascade */
  for (uint32_t i = 0; i < CSM_CASCADE_COUNT; i++)
  {
    /* Create indirect buffer */
    RingBufferCreateInfo indirectInfo = {};
    indirectInfo.usage = EBufferUsage::TRANSFER_DST |
                         EBufferUsage::INDIRECT_BUFFER |
                         EBufferUsage::STORAGE_BUFFER;
    indirectInfo.nAlignment = 32;
    indirectInfo.nFramesInFlight = this->m_nFramesInFlight;
    indirectInfo.nBufferSize = MAX_DRAWS * sizeof(DrawIndexedIndirectCommand);

    this->m_shadowIndirectBuffers[i] =
        this->m_device->CreateRingBuffer(indirectInfo);

    /* Create count buffer */
    RingBufferCreateInfo countInfo = {};
    countInfo.nBufferSize = this->m_nFramesInFlight * 64 * sizeof(uint32_t);
    countInfo.usage = EBufferUsage::STORAGE_BUFFER |
                      EBufferUsage::INDIRECT_BUFFER |
                      EBufferUsage::TRANSFER_DST;
    countInfo.nAlignment = 4;
    countInfo.nFramesInFlight = this->m_nFramesInFlight;

    this->m_shadowCountBuffers[i] =
        this->m_device->CreateRingBuffer(countInfo, false);
  }

  /* Frustum ring buffer */
  const uint32_t nFrustumSize = sizeof(FrustumData);
  const uint32_t nAligned = NextPowerOf2(nFrustumSize);

  RingBufferCreateInfo frustumInfo = {};
  frustumInfo.nAlignment = nAligned;
  frustumInfo.nFramesInFlight = this->m_nFramesInFlight;
  frustumInfo.usage = EBufferUsage::STORAGE_BUFFER;
  frustumInfo.nBufferSize =
      nAligned * CSM_CASCADE_COUNT * this->m_nFramesInFlight;

  this->m_shadowFrustumBuffer = this->m_device->CreateRingBuffer(frustumInfo);

  /* Create descriptor pool */
  DescriptorPoolSize poolSize = {};
  poolSize.nDescriptorCount = 6 * CSM_CASCADE_COUNT * this->m_nFramesInFlight;
  poolSize.type = EDescriptorType::STORAGE_BUFFER;

  DescriptorPoolCreateInfo poolInfo = {};
  poolInfo.nMaxSets = CSM_CASCADE_COUNT * this->m_nFramesInFlight;
  poolInfo.poolSizes = Vector{poolSize};

  this->m_shadowCullingPool = this->m_device->CreateDescriptorPool(poolInfo);

  /* Reuse same layout as CullingPass */
  Ref<DescriptorSetLayout> cullingLayout = this->m_pCullingPass->GetSetLayout();

  this->m_shadowCullingSets.resize(CSM_CASCADE_COUNT);

  std::ranges::for_each(this->m_shadowCullingSets,
                        [this](Vector<Ref<DescriptorSet>> &set)
                        {
                          set.resize(this->m_nFramesInFlight);
                        });

  /*
      Allocate descriptor sets

      Bindings:
       0. Instance data (Reused)
       1. Batch data (Reused)
       2. Output commands (One per cascade)
       3. Draw count (One per cascade)
       4. WVP Data (Reused)
       5. Frustum data (From the Shader pass)
  */

  for (uint32_t i = 0; i < CSM_CASCADE_COUNT; i++)
  {
    /* Define per frame sizes */
    const std::array<uint32_t, 7> frameSizes = {
        this->m_pCullingPass->GetInstanceBuffer()->GetPerFrameSize(), // 0
        this->m_pCullingPass->GetMaterialBuffer()->GetPerFrameSize(), // 1
        this->m_pCullingPass->GetBatchBuffer()->GetPerFrameSize(),    // 2
        this->m_shadowIndirectBuffers[i]->GetPerFrameSize(),          // 3
        this->m_shadowCountBuffers[i]->GetPerFrameSize(),             // 4
        this->m_pCullingPass->GetWVPBuffer()->GetPerFrameSize(),      // 5
        this->m_shadowFrustumBuffer->GetPerFrameSize(),               // 6
    };

    /* Create a descriptor set per frame in flight */
    Vector<Ref<DescriptorSet>> &sets = this->m_shadowCullingSets[i];
    for (uint32_t j = 0; j < this->m_nFramesInFlight; j++)
    {
      sets[j] = this->m_device->CreateDescriptorSet(this->m_shadowCullingPool,
                                                    cullingLayout);

      Ref<DescriptorSet> &set = sets[j];
      /* Binding 0: Instance data */
      set->WriteBuffer(0, 0,
                       {this->m_pCullingPass->GetInstanceBuffer()->GetBuffer(),
                        frameSizes[0] * j, frameSizes[0]});

      /* Binding 1: Material data (Unused) */
      set->WriteBuffer(1, 0,
                       {this->m_pCullingPass->GetMaterialBuffer()->GetBuffer(),
                        frameSizes[1] * j, frameSizes[2]});

      /* Binding 1: Batch data */
      set->WriteBuffer(2, 0,
                       {this->m_pCullingPass->GetBatchBuffer()->GetBuffer(),
                        frameSizes[2] * j, frameSizes[2]});

      /* Binding 2: Output commands */
      set->WriteBuffer(3, 0,
                       {this->m_shadowIndirectBuffers[i]->GetBuffer(),
                        frameSizes[3] * j, frameSizes[3]});

      /* Binding 3: Draw count */
      set->WriteBuffer(4, 0,
                       {this->m_shadowCountBuffers[i]->GetBuffer(),
                        frameSizes[4] * j, frameSizes[4]});

      /* Binding 4: WVP Data */
      set->WriteBuffer(5, 0,
                       {this->m_pCullingPass->GetWVPBuffer()->GetBuffer(),
                        frameSizes[5] * j, frameSizes[5]});

      /* Binding 5: Frustum data */
      set->WriteBuffer(6, 0,
                       {this->m_shadowFrustumBuffer->GetBuffer(),
                        frameSizes[6] * j, frameSizes[6]});

      set->UpdateWrites();
    }
  }
}

/**
 * Dispatches shadow culling
 *
 * @param context Graphics context
 * @param nCascadeIdx Cascade index
 * @param nFrameIdx Frame index
 */
void ShadowPass::DispatchShadowCulling(Ref<GraphicsContext> context,
                                       uint32_t nCascadeIdx, uint32_t nFrameIdx)
{
  /* Reset count buffer to 0 */
  Ref<GPUBuffer> countBuffer =
      this->m_shadowCountBuffers[nCascadeIdx]->GetBuffer();
  const uint32_t nCountStride = 64 * sizeof(uint32_t);
  const uint32_t nCountOffset = nFrameIdx * nCountStride;
  context->FillBuffer(countBuffer, nCountOffset, nCountStride, 0);
  context->BufferMemoryBarrier(countBuffer, EAccess::TRANSFER_WRITE,
                               EAccess::SHADER_WRITE);

  if (this->m_pCullingPass->GetTotalBatches() == 0)
  {
    return;
  }

  const CascadeData cascade = this->m_cascades[nCascadeIdx];

  /* Calculate frustum planes for this cascade */
  Vector4 frustumPlanes[6];
  this->ExtractFrustumPlanes(cascade.viewProj, frustumPlanes);

  FrustumData frustumData = {};
  frustumData.viewProj = GPUMath::Transpose(cascade.viewProj);
  memcpy(frustumData.frustumPlanes, frustumPlanes, sizeof(frustumPlanes));

  /* Upload frustum data to the ring buffer */
  uint32_t nFrustumOffset = 0;
  void *pFrustumData = this->m_shadowFrustumBuffer->Allocate(
      sizeof(frustumData), nFrustumOffset);

  memcpy(pFrustumData, &frustumData, sizeof(frustumData));

  context->BindPipeline(this->m_pCullingPass->GetPipeline());
  context->BindDescriptorSets(
      0, {this->m_shadowCullingSets[nCascadeIdx][nFrameIdx]});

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

  pushData.nTotalBatches = this->m_pCullingPass->GetTotalBatches();
  pushData.nWvpAlignment = this->m_pCullingPass->GetWVPBuffer()->GetAlignment();
  pushData.nMaterialAlignment =
      this->m_pCullingPass->GetMaterialBuffer()->GetAlignment();
  pushData.nFrustumOffset = nFrustumOffset;
  pushData.nFrustumAlignment = this->m_shadowFrustumBuffer->GetAlignment();
  pushData.nMaxDrawsPerBlock = this->m_pCullingPass->GetMaxBatchesPerBlock();

  context->PushConstants(this->m_pCullingPass->GetPipelineLayout(),
                         EShaderStage::COMPUTE, 0, sizeof(pushData), &pushData);

  const uint32_t nGroups = (pushData.nTotalBatches + 255) / 256;
  context->Dispatch(nGroups, 1, 1);

  context->BufferMemoryBarrier(
      this->m_shadowIndirectBuffers[nCascadeIdx]->GetBuffer(),
      EAccess::SHADER_WRITE, EAccess::INDIRECT_COMMAND_READ);

  context->BufferMemoryBarrier(
      this->m_shadowCountBuffers[nCascadeIdx]->GetBuffer(),
      EAccess::SHADER_WRITE, EAccess::INDIRECT_COMMAND_READ);
}

/**
 * Creates shadow pass pipeline (depth only)
 */
void ShadowPass::CreatePipeline()
{
  /* Compile shaders */
  Ref<Shader> vertexShader = Shader::CreateShared();
  vertexShader->LoadFromGLSL("shaders/ShadowPass.vert", EShaderStage::VERTEX);

  /* Create pipeline layout */
  PushConstantRange pushRange = {};
  pushRange.nSize = sizeof(GPUMath::Mat4) + sizeof(uint32_t);
  pushRange.stage = EShaderStage::VERTEX;

  PipelineLayoutCreateInfo layoutInfo = {};
  layoutInfo.setLayouts = Vector{this->m_sceneSetLayout};
  layoutInfo.pushConstantRanges = Vector{pushRange};

  this->m_pipelineLayout = this->m_device->CreatePipelineLayout(layoutInfo);

  /* Create pipeline */
  Vector<VertexInputBinding> bindings(1);
  bindings[0].nBinding = 0;
  bindings[0].nStride = sizeof(Vertex);

  Vector<VertexInputAttribute> attribs(1);
  attribs[0].format = GPUFormat::RGB32_FLOAT;
  attribs[0].nLocation = 0;
  attribs[0].nBinding = 0;
  attribs[0].nOffset = offsetof(Vertex, position);

  GraphicsPipelineCreateInfo pipelineInfo = {};
  pipelineInfo.shaders = Vector{vertexShader};
  pipelineInfo.vertexBindings = bindings;
  pipelineInfo.vertexAttributes = attribs;

  pipelineInfo.rasterizationState.cullMode = ECullMode::BACK;
  pipelineInfo.rasterizationState.frontFace = EFrontFace::CLOCKWISE;
  pipelineInfo.rasterizationState.bDepthBiasEnable = true;
  pipelineInfo.rasterizationState.depthBiasConstantFactor = 2.f;
  pipelineInfo.rasterizationState.depthBiasSlopeFactor = 1.2f;
  pipelineInfo.rasterizationState.polygonMode = EPolygonMode::FILL;

  pipelineInfo.depthStencilState.bDepthTestEnable = true;
  pipelineInfo.depthStencilState.bDepthWriteEnable = true;
  pipelineInfo.depthStencilState.depthCompareOp = ECompareOp::LESS_OR_EQUAL;

  /* No color attachments */
  pipelineInfo.colorBlendState.attachments = {};
  pipelineInfo.depthFormat = GPUFormat::D32_FLOAT;

  pipelineInfo.renderPass = this->m_shadowRenderPass;
  pipelineInfo.pipelineLayout = this->m_pipelineLayout;
  pipelineInfo.nSubpass = 0;

  this->m_pipeline = this->m_device->CreateGraphicsPipeline(pipelineInfo);
}

/**
 * Extract frustum planes
 *
 * @param viewProj Camera view projection
 * @param planes Out frustum planes array (size = 6)
 */
void ShadowPass::ExtractFrustumPlanes(const GPUMath::Mat4 &viewProj,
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