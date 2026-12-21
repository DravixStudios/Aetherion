#include "Core/Renderer/Rendering/DeferredRenderer.h"
#include "Core/Scene/SceneManager.h"
#include <Shared.Common.h>

#include <glm/gtc/quaternion.hpp>
#include <imgui/imgui.h>

/**
 * Deferred renderer initialization
 *
 * @param device Logical device
 * @param swapchain Swap chain
 * @param nFramesInFlight Frames in flight count
 * @param pWindow Output window
 */
void DeferredRenderer::Init(Ref<Device> device, Ref<Swapchain> swapchain,
                            uint32_t nFramesInFlight, GLFWwindow *pWindow)
{
  m_device = device;
  m_nFramesInFlight = nFramesInFlight;
  m_pWindow = pWindow;

  Extent2D ext = swapchain->GetExtent();
  if (ext.width == 0 || ext.height == 0)
  {
    Logger::Warn(
        "DeferredRenderer::Init: Swapchain extent is 0x0, forcing 1x1");
    ext.width = 1;
    ext.height = 1;
  }

  Logger::Info("DeferredRenderer::Init: Initializing with dimensions {}x{}",
               ext.width, ext.height);

  /* Render graph initialization */
  m_graph.Setup(device, nFramesInFlight);

  CreateScreenquadBuffer();
  LoadSkybox();

  // m_sunExtraction.Init(device, m_skybox, m_skyboxView,
  // m_cubeSampler);

  /* Initialize passes */
  m_cullingPass.Init(device, m_nFramesInFlight);

  ESampleCount sampleCount = ESampleCount::SAMPLE_4; // TODO: Promote to config

  m_gbuffPass.SetSampleCount(sampleCount);
  m_gbuffPass.Init(device);
  m_gbuffPass.Resize(ext.width, ext.height);

  m_bentNormalPass.SetSampleCount(sampleCount);
  m_bentNormalPass.SetDimensions(ext.width, ext.height);
  m_bentNormalPass.SetScreenQuad(m_sqVBO, m_sqIBO, 6);
  m_bentNormalPass.Init(device, m_nFramesInFlight);

  m_shadowPass.SetCullingPass(&m_cullingPass);
  m_shadowPass.Init(device, m_nFramesInFlight);

  m_lightingPass.SetSampleCount(sampleCount);
  m_lightingPass.SetDimensions(ext.width, ext.height);
  m_lightingPass.Init(device, m_nFramesInFlight);

  Ref<DescriptorSet> gbuffSet = m_gbuffPass.GetReadDescriptorSet();

  m_lightingPass.SetGBufferDescriptorSet(gbuffSet);

  m_skyboxPass.SetSampleCount(sampleCount);
  m_skyboxPass.Init(device, m_nFramesInFlight);
  m_skyboxPass.SetDimensions(ext.width, ext.height);

  m_imguiPass.Init(device, m_nFramesInFlight);
  m_imguiPass.SetDimensions(ext.width, ext.height);
  m_imguiPass.SetWindow(m_pWindow);

  m_tonemapPass.Init(device, swapchain, m_nFramesInFlight);
  m_tonemapPass.SetDimensions(ext.width, ext.height);
  m_tonemapPass.SetScreenQuad(m_sqVBO, m_sqIBO, 6);

  m_skyAtmosphere.Init(device, m_nFramesInFlight);
  m_iblGen.Init(device, m_skyAtmosphere.GetSkyboxTexture(),
                      m_skyAtmosphere.GetSkyboxView(),
                      m_cubeSampler, m_sqVBO, m_sqIBO,
                      m_nFramesInFlight);

  /* Create bindless resources */
  CreateBindlessResources();
  CreateSceneDescriptors();
  CreateSkyboxDescriptors();
  UpdateSkyboxDescriptor();

  /* MegaBuffer and MeshUploader initialization */
  m_megaBuffer.Init(device, 1024 * 1024, 3 * 1024 * 1024);
  m_meshUploader.Init(device, &m_megaBuffer, m_bindlessSet,
                            m_defaultSampler);
}

/**
 * Resizes the passes and the g-buffer manager
 *
 * @param nWidth Width
 * @param nHeight Height
 */
void DeferredRenderer::Resize(uint32_t nWidth, uint32_t nHeight,
                              bool bImGuiCall)
{
  if (nWidth == 0 || nHeight == 0)
  {
    return;
  }

  m_device->WaitIdle();
  m_graph.Invalidate();

  m_gbuffPass.Resize(nWidth, nHeight);
  m_lightingPass.SetDimensions(nWidth, nHeight);
  m_skyboxPass.SetDimensions(nWidth, nHeight);
  m_tonemapPass.SetDimensions(nWidth, nHeight);
  m_bentNormalPass.SetDimensions(nWidth, nHeight);
  if (!bImGuiCall)
    m_imguiPass.Resize(nWidth, nHeight);

  m_lightingPass.SetGBufferDescriptorSet(
      m_gbuffPass.GetReadDescriptorSet());

  UpdateSkyboxDescriptor();
}

/**
 * Invalidates the renderer and its render graph
 */
void DeferredRenderer::Invalidate()
{
  m_graph.Invalidate();
}

/**
 * Executes the full deferred rendering pipeline
 *
 * @param context Graphics context
 * @param swapchain Swapchain
 * @param drawData Collected scene data for drawing
 * @param nImgIdx Current image index for frames-in-flight
 */
void DeferredRenderer::Render(Ref<GraphicsContext> context,
                              Ref<Swapchain> swapchain,
                              const CollectedDrawData &drawData,
                              uint32_t nImgIdx)
{
  if (m_imguiPass.HasPendingResize())
  {
    ImVec2 sz = m_imguiPass.GetPendingSize();
    uint32_t nNewWidth = static_cast<uint32_t>(sz.x);
    uint32_t nNewHeight = static_cast<uint32_t>(sz.y);
    Resize(nNewWidth, nNewHeight, true);
    SceneManager::GetInstance()->SetDimensions(nNewWidth, nNewHeight);
    m_imguiPass.ClearPendingResize();
  }

  m_graph.Reset(nImgIdx);

  TextureHandle backBuffer = m_graph.ImportBackbuffer(
      swapchain->GetImage(nImgIdx), swapchain->GetImageView(nImgIdx));

  if (m_imguiPass.SunChanged())
  {
    const Vector3 forward = Vector3(0.f, 0.f, 1.f);
    const Vector3 sunRotation = m_imguiPass.GetSunRotation();

    const Quaternion q = Quaternion::FromEulerXYZ(GPUMath::ToRadians(
        Vector3(-sunRotation.x, sunRotation.y, sunRotation.z)));
    const Vector3 sunDir = Vector3::Normalize(q * forward);

    m_skyAtmosphere.SetSunDirection(sunDir);
    m_skyAtmosphere.SetViewProjection(drawData.view, drawData.proj);
    m_skyAtmosphere.Update(context, nImgIdx);
    m_shadowPass.SetSunDirection(sunDir);

    m_iblGen.Generate(context, nImgIdx);
    m_bIBLGenerated = true;

    m_sunDirection = sunDir;
    m_bSunBelowHorizon = sunDir.y < 0.f;

    m_imguiPass.NotifySunUpdated();
  }

  UploadSceneData(drawData, nImgIdx);

  m_cullingPass.SetViewProj(drawData.viewProj);

  UpdateSceneDescriptors(nImgIdx);

  /* Import G-Buffer resources */
  m_gbuffPass.ImportResources(m_graph);

  const Vector<MegaBuffer::Block> &blocks = m_megaBuffer.GetBlocks();
  const uint32_t nBlockCount = m_megaBuffer.GetBlockCount();

  Vector<uint32_t> batchesPerBlock(nBlockCount, 0);
  for (const DrawBatch &batch : drawData.batches)
  {
    if (batch.nBlockIdx < nBlockCount)
    {
      batchesPerBlock[batch.nBlockIdx]++;
    }
  }

  uint32_t nMaxBatchesPerBlock = 0;
  for (uint32_t nCount : batchesPerBlock)
  {
    nMaxBatchesPerBlock = std::max(nMaxBatchesPerBlock, nCount);
  }
  nMaxBatchesPerBlock = std::max(nMaxBatchesPerBlock, 1u);

  m_cullingPass.SetTotalBlocks(nBlockCount);
  m_cullingPass.SetBatchesPerBlock(nMaxBatchesPerBlock);

  m_graph.AddNode(
      "Culling",
      [&](RenderGraphBuilder &builder)
      {
        m_cullingPass.SetupNode(builder);
      },
      [&](Ref<GraphicsContext> context, RenderGraphContext &graphCtx)
      {
        m_cullingPass.Execute(context, graphCtx, nImgIdx);
      });

  m_gbuffPass.SetSceneData(
      m_sceneSets[nImgIdx], m_sceneSetLayout, m_bindlessSet,
      m_bindlessLayout, blocks, nBlockCount,
      m_cullingPass.GetCountBuffer(),
      m_cullingPass.GetIndirectBuffer(),
      m_cullingPass.GetIndirectBuffer()->GetPerFrameSize() * nImgIdx,
      drawData.nTotalBatches, nMaxBatchesPerBlock,
      m_cullingPass.GetWVPBuffer()->GetAlignment(),
      m_cullingPass.GetMaterialBuffer()->GetAlignment());

  /* 1. G-Buffer pass (Indirect) */
  m_graph.AddNode(
      "GBuffer",
      [&](RenderGraphBuilder &builder)
      {
        m_gbuffPass.SetupNode(builder);
      },
      [&](Ref<GraphicsContext> context, RenderGraphContext &graphCtx)
      {
        m_gbuffPass.Execute(context, graphCtx);
      });

  /* 1.5. Bent normal pass */
  m_bentNormalPass.SetInput(m_gbuffPass.GetOutput().normal,
                                  m_gbuffPass.GetOutput().depth);
  m_bentNormalPass.SetOutput(m_gbuffPass.GetOutput().bentNormal);
  m_bentNormalPass.SetCameraData(drawData.view, drawData.proj);
  m_graph.AddNode(
      "BentNormalPass",
      [&](RenderGraphBuilder &builder)
      {
        m_bentNormalPass.SetupNode(builder);
      },
      [&](Ref<GraphicsContext> context, RenderGraphContext &graphCtx)
      {
        m_bentNormalPass.Execute(context, graphCtx, nImgIdx);
      });

  /* 2. Shadow pass (Cascade shadow map) */
  m_shadowPass.SetSceneData(m_sceneSets[nImgIdx],
                                  m_sceneSetLayout, blocks, nBlockCount);
  m_shadowPass.SetCameraData(drawData.view, drawData.proj, 3.f, 1000.f);

  m_graph.AddNode(
      "ShadowPass",
      [&](RenderGraphBuilder &builder)
      {
        m_shadowPass.SetupNode(builder);
      },
      [&](Ref<GraphicsContext> context, RenderGraphContext &graphCtx)
      {
        m_shadowPass.Execute(context, graphCtx, nImgIdx);
      });

  /* 3. Lighting pass (HDR) */
  /* Sun intensity degradation below horizon */
  float sunIntensityMultiplier = 1.f;
  if (m_bSunBelowHorizon)
  {
    const float sunDirY = m_sunDirection.y +
                          .000001f; // Avoid division by zero (shouldn't happen)
    ASSERT_DESC(m_sunDirection.y != 0.f,
                "m_sunDirection.y was 0. Automatically corrected the value");

    const float kSunFadeEnd = std::sin(glm::radians(10.f));
    sunIntensityMultiplier =
        std::clamp(1.f + (sunDirY / kSunFadeEnd), 0.f, 1.f);
  }

  const float kSunIntensity =
      5.f * sunIntensityMultiplier; // TODO: Move this to a sun component

  m_lightingPass.SetDebugView(m_imguiPass.GetCurrentDebugViewType(),
                                    m_imguiPass.GetCurrentDebugView());

  m_lightingPass.SetInput(m_gbuffPass.GetOutput());
  m_lightingPass.SetCameraData(drawData.cameraPosition,
                                     drawData.invViewProj);
  m_lightingPass.SetSunData(m_sunDirection, kSunIntensity);
  m_lightingPass.SetShadowData(m_shadowPass.GetShadowTexture(),
                                     m_shadowPass.GetShadowArrayView(),
                                     m_shadowPass.GetShadowSampler(),
                                     m_shadowPass.GetCascadeBuffer());

  m_lightingPass.SetLightData(
      m_iblGen.GetIrradianceView(), m_iblGen.GetPrefilterView(),
      m_iblGen.GetBRDFView(), m_sqVBO, m_sqIBO,
      m_cubeSampler, m_defaultSampler, 6);

  m_lightingPass.SetGBufferDescriptorSet(
      m_gbuffPass.GetReadDescriptorSet());

  m_graph.AddNode(
      "Lighting",
      [&](RenderGraphBuilder &builder)
      {
        m_lightingPass.SetupNode(builder);
      },
      [&](Ref<GraphicsContext> context, RenderGraphContext &graphCtx)
      {
        m_lightingPass.Execute(context, graphCtx, nImgIdx);
      });

  /* 4. Skybox pass */
  if (m_lightingPass.GetOutput().hdrOutput.IsValid())
  {
    m_skyboxPass.SetInput({m_gbuffPass.GetOutput().depth,
                                 m_lightingPass.GetOutput().hdrOutput});

    m_skyboxPass.SetSkyboxData(m_skyboxSet, m_skyboxSetLayout,
                                     m_sqVBO, m_sqIBO, 6);

    m_skyboxPass.UpdateCamera(drawData.view, drawData.proj,
                                    drawData.cameraPosition);

    m_graph.AddNode(
        "Skybox",
        [&](RenderGraphBuilder &builder)
        {
          m_skyboxPass.SetupNode(builder);
        },
        [&](Ref<GraphicsContext> context, RenderGraphContext &graphCtx)
        {
          m_skyboxPass.Execute(context, graphCtx);
        });
  }

  /* 5. Tonemap pass */
  m_tonemapPass.SetInput(m_lightingPass.GetOutput().hdrOutput,
                               m_lightingPass.GetOutput().bloomThreshold);

  m_graph.AddNode(
      "Tonemap",
      [&](RenderGraphBuilder &builder)
      {
        m_tonemapPass.SetupNode(builder);
      },
      [&](Ref<GraphicsContext> context, RenderGraphContext &graphCtx)
      {
        m_tonemapPass.Execute(context, graphCtx, nImgIdx);
      });

  /* 6. ImGui Pass */
  m_imguiPass.SetInput(m_tonemapPass.GetOutput(),
                             m_graph.GetPool(), nImgIdx);
  m_imguiPass.SetOutput(backBuffer);
  m_graph.AddNode(
      "ImGui",
      [&](RenderGraphBuilder &builder)
      {
        m_imguiPass.SetupNode(builder);
      },
      [&](Ref<GraphicsContext> context, RenderGraphContext &graphCtx)
      {
        m_imguiPass.Execute(context, graphCtx, nImgIdx);
      });

  m_graph.Compile();
  m_graph.Execute(context);
}

/**
 * Uploads scene transformation and instance data to GPU buffers
 *
 * @param data Draw data
 * @param nFrameIdx Current frame index
 */
void DeferredRenderer::UploadSceneData(const CollectedDrawData &data,
                                       uint32_t nFrameIdx)
{
  /* Reset ring buffers */
  m_cullingPass.GetInstanceBuffer()->Reset(nFrameIdx);
  m_cullingPass.GetMaterialBuffer()->Reset(nFrameIdx);
  m_cullingPass.GetBatchBuffer()->Reset(nFrameIdx);
  m_cullingPass.GetWVPBuffer()->Reset(nFrameIdx);

  m_cullingPass.SetTotalBatches(data.nTotalBatches);

  if (data.batches.empty())
    return;

  /* Copy data to ring buffers */
  uint32_t nOffset = 0;

  /* Object instance data */
  void *ptr = m_cullingPass.GetInstanceBuffer()->Allocate(
      static_cast<uint32_t>(data.instances.size() * sizeof(ObjectInstanceData)),
      nOffset);

  memcpy(ptr, data.instances.data(),
         data.instances.size() * sizeof(ObjectInstanceData));

  /* Material instance data */
  ptr = m_cullingPass.GetMaterialBuffer()->Allocate(
      static_cast<uint32_t>(data.materials.size() *
                            sizeof(MaterialInstanceData)),
      nOffset);

  memcpy(ptr, data.materials.data(),
         data.materials.size() * sizeof(MaterialInstanceData));

  /* Draw batches */
  ptr = m_cullingPass.GetBatchBuffer()->Allocate(
      static_cast<uint32_t>(data.batches.size() * sizeof(DrawBatch)), nOffset);

  memcpy(ptr, data.batches.data(), data.batches.size() * sizeof(DrawBatch));

  /* WVP */
  ptr = m_cullingPass.GetWVPBuffer()->Allocate(
      static_cast<uint32_t>(data.wvps.size() * sizeof(WVP)), nOffset);

  memcpy(ptr, data.wvps.data(), data.wvps.size() * sizeof(WVP));

  m_cullingPass.SetTotalBatches(data.nTotalBatches);
}

/**
 * Creates descriptor set layout and pool for skybox rendering
 */
void DeferredRenderer::CreateSkyboxDescriptors()
{
  Vector<DescriptorSetLayoutBinding> bindings = {
      {0, EDescriptorType::COMBINED_IMAGE_SAMPLER, 1, EShaderStage::FRAGMENT},
      {1, EDescriptorType::COMBINED_IMAGE_SAMPLER, 1, EShaderStage::FRAGMENT}};

  DescriptorSetLayoutCreateInfo layoutInfo = {};
  layoutInfo.bindings = bindings;
  m_skyboxSetLayout =
      m_device->CreateDescriptorSetLayout(layoutInfo);

  DescriptorPoolCreateInfo poolInfo = {};
  poolInfo.nMaxSets = 1;
  poolInfo.poolSizes = {{EDescriptorType::COMBINED_IMAGE_SAMPLER, 2}};
  m_skyboxPool = m_device->CreateDescriptorPool(poolInfo);

  m_skyboxSet = m_device->CreateDescriptorSet(
      m_skyboxPool, m_skyboxSetLayout);
}

/**
 * Updates skybox descriptor set with textures
 */
void DeferredRenderer::UpdateSkyboxDescriptor()
{
  /* Skybox texture */
  DescriptorImageInfo skyboxInfo = {};
  skyboxInfo.imageView = m_skyAtmosphere.GetSkyboxView();
  skyboxInfo.sampler = m_cubeSampler;
  skyboxInfo.texture = m_skyAtmosphere.GetSkyboxTexture();

  /* Depth texture (from GBuffer) */
  DescriptorImageInfo depthInfo = {};
  depthInfo.imageView = m_gbuffPass.GetDepthView();
  depthInfo.sampler = m_defaultSampler;
  depthInfo.texture = m_gbuffPass.GetDepthView()->GetImage();

  m_skyboxSet->WriteTexture(0, 0, skyboxInfo);
  m_skyboxSet->WriteTexture(1, 0, depthInfo);
  m_skyboxSet->UpdateWrites();
}

/**
 * Initializes bindless resource infrastructure (pool, layout, set, sampler)
 */
void DeferredRenderer::CreateBindlessResources()
{
  /* Descriptor pool for bindless textures */
  DescriptorPoolCreateInfo poolInfo = {};
  poolInfo.nMaxSets = 1;
  poolInfo.poolSizes = {{EDescriptorType::COMBINED_IMAGE_SAMPLER, 4096}};
  poolInfo.bUpdateAfterBind = true;
  m_bindlessPool = m_device->CreateDescriptorPool(poolInfo);

  /* Bindless descriptor set layout */
  DescriptorSetLayoutCreateInfo layoutInfo = {};
  layoutInfo.bindings = {{0, EDescriptorType::COMBINED_IMAGE_SAMPLER, 4096,
                          EShaderStage::FRAGMENT, true}};
  m_bindlessLayout =
      m_device->CreateDescriptorSetLayout(layoutInfo);

  /* Bindless descriptor set */
  m_bindlessSet = m_device->CreateDescriptorSet(
      m_bindlessPool, m_bindlessLayout);

  /* Default sampler */
  SamplerCreateInfo samplerInfo = {};
  samplerInfo.magFilter = EFilter::LINEAR;
  samplerInfo.minFilter = EFilter::LINEAR;
  samplerInfo.mipmapMode = EMipmapMode::MIPMAP_MODE_LINEAR;
  samplerInfo.addressModeU = EAddressMode::REPEAT;
  samplerInfo.addressModeV = EAddressMode::REPEAT;
  samplerInfo.addressModeW = EAddressMode::REPEAT;
  samplerInfo.bAnisotropyEnable = true;
  samplerInfo.maxAnisotropy = 16.f;
  m_defaultSampler = m_device->CreateSampler(samplerInfo);
}

/**
 * Uploads a mesh to the global mega-buffer
 *
 * @param meshData Mesh source data
 */
void DeferredRenderer::UploadMesh(const MeshData &meshData)
{
  if (!meshData.bLoaded)
    return;

  const String &name = meshData.name;
  if (m_uploadedMeshes.count(name) > 0)
    return;

  UploadedMesh uploaded = m_meshUploader.Upload(meshData);
  m_uploadedMeshes[name] = uploaded;
}

/**
 * Unloads a mesh allocation from the mega-buffer
 *
 * @param name Mesh name
 */
void DeferredRenderer::UnloadMesh(const String &name)
{
  if (m_uploadedMeshes.count(name) > 0)
  {
    const UploadedMesh &uploadedMesh = m_uploadedMeshes.at(name);

    for (auto &[idx, subMesh] : uploadedMesh.subMeshes)
    {
      m_megaBuffer.Free(subMesh.geometry);
    }

    m_uploadedMeshes.erase(name);
  }
}

/**
 * Initializes scene-wide descriptor sets and layouts (transformations,
 * instances)
 */
void DeferredRenderer::CreateSceneDescriptors()
{
  /*
      Scene Descriptor layout (Set 0)
      Binding 0: Instance Data (Storage Buffer)
      Binding 1: Material Data (Storage Buffer)
      Binding 5: WVP Data (Storage buffer)
  */
  Vector<DescriptorSetLayoutBinding> bindings = {
      {0, EDescriptorType::STORAGE_BUFFER, 1,
       EShaderStage::VERTEX | EShaderStage::FRAGMENT, false},
      {1, EDescriptorType::STORAGE_BUFFER, 1,
       EShaderStage::VERTEX | EShaderStage::FRAGMENT, false},
      {5, EDescriptorType::STORAGE_BUFFER, 1, EShaderStage::VERTEX, false}};

  /* Create descriptor set layout */
  DescriptorSetLayoutCreateInfo layoutInfo = {};
  layoutInfo.bindings = bindings;

  m_sceneSetLayout =
      m_device->CreateDescriptorSetLayout(layoutInfo);

  /* Create Descriptor pool */
  DescriptorPoolCreateInfo poolInfo = {};
  poolInfo.nMaxSets = m_nFramesInFlight;
  poolInfo.poolSizes = {
      {EDescriptorType::STORAGE_BUFFER, 3 * m_nFramesInFlight}};

  m_scenePool = m_device->CreateDescriptorPool(poolInfo);

  /* Allocate sets */
  m_sceneSets.resize(m_nFramesInFlight);
  for (uint32_t i = 0; i < m_nFramesInFlight; i++)
  {
    m_sceneSets[i] = m_device->CreateDescriptorSet(
        m_scenePool, m_sceneSetLayout);
  }
}

/**
 * Updates scene descriptor sets for a specific frame index
 *
 * @param nImgIdx Frame/Image index
 */
void DeferredRenderer::UpdateSceneDescriptors(uint32_t nImgIdx)
{
  Ref<DescriptorSet> currentSceneSet = m_sceneSets[nImgIdx];

  /* Binding 0: Instance data (from CullingPass) */
  DescriptorBufferInfo instanceInfo = {};
  instanceInfo.buffer = m_cullingPass.GetInstanceBuffer()->GetBuffer();
  instanceInfo.nOffset =
      m_cullingPass.GetInstanceBuffer()->GetPerFrameSize() * nImgIdx;
  instanceInfo.nRange =
      m_cullingPass.GetInstanceBuffer()->GetPerFrameSize();

  /* Binding 1: Material data (from CullingPass) */
  DescriptorBufferInfo materialInfo = {};
  materialInfo.buffer = m_cullingPass.GetMaterialBuffer()->GetBuffer();
  materialInfo.nOffset =
      m_cullingPass.GetMaterialBuffer()->GetPerFrameSize() * nImgIdx;
  materialInfo.nRange =
      m_cullingPass.GetMaterialBuffer()->GetPerFrameSize();

  /* Binding 5: WVP Data (from CullingPass) */
  DescriptorBufferInfo wvpInfo = {};
  wvpInfo.buffer = m_cullingPass.GetWVPBuffer()->GetBuffer();
  wvpInfo.nOffset =
      m_cullingPass.GetWVPBuffer()->GetPerFrameSize() * nImgIdx;
  wvpInfo.nRange = m_cullingPass.GetWVPBuffer()->GetPerFrameSize();

  currentSceneSet->WriteBuffer(0, 0, instanceInfo);
  currentSceneSet->WriteBuffer(1, 0, materialInfo);
  currentSceneSet->WriteBuffer(5, 0, wvpInfo);
  currentSceneSet->UpdateWrites();
}

/**
 * Loads the skybox
 */
void DeferredRenderer::LoadSkybox()
{
  // void* pData = nullptr;
  // uint32_t nSize = 0;
  // uint32_t nFaceSize = 0;
  // bool bSkyboxLoaded = LoadCubemap("zwartkops_curve_afternoon_4k.exr",
  // &pData, nSize, nFaceSize); if (!bSkyboxLoaded) {
  //     Logger::Error("DeferredRenderer::Init: Failed loading skybox");
  //     throw std::runtime_error("DeferredRenderer::Init Failed loading
  //     skybox");
  // }

  ///* Create staging buffer */
  // BufferCreateInfo stagingInfo = { };
  // stagingInfo.nSize = nSize;
  // stagingInfo.pcData = pData;
  // stagingInfo.sharingMode = ESharingMode::EXCLUSIVE;
  // stagingInfo.type = EBufferType::STAGING_BUFFER;
  // stagingInfo.usage = EBufferUsage::TRANSFER_SRC;
  //
  // Ref<GPUBuffer> stagingBuff = m_device->CreateBuffer(stagingInfo);

  ///* Create texture */
  // TextureCreateInfo textureInfo = { };
  // textureInfo.buffer = stagingBuff;
  // textureInfo.extent = { nFaceSize, nFaceSize, 1 };
  // textureInfo.format = GPUFormat::RGBA32_FLOAT;
  // textureInfo.nMipLevels = 1;
  // textureInfo.nArrayLayers = 6;
  // textureInfo.samples = ESampleCount::SAMPLE_1;
  // textureInfo.usage = ETextureUsage::TRANSFER_DST | ETextureUsage::SAMPLED;
  // textureInfo.sharingMode = ESharingMode::EXCLUSIVE;
  // textureInfo.tiling = ETextureTiling::OPTIMAL;
  // textureInfo.imageType = ETextureDimensions::TYPE_2D;
  // textureInfo.initialLayout = ETextureLayout::UNDEFINED;
  // textureInfo.flags = ETextureFlags::CUBE_COMPATIBLE;

  // m_skybox = m_device->CreateTexture(textureInfo);

  ///* Create skybox image view */
  // ImageViewCreateInfo viewInfo = { };
  // viewInfo.viewType = EImageViewType::TYPE_CUBE;
  // viewInfo.image = m_skybox;
  // viewInfo.format = GPUFormat::RGBA32_FLOAT;
  // viewInfo.subresourceRange.aspectMask = EImageAspect::COLOR;
  // viewInfo.subresourceRange.nBaseArrayLayer = 0;
  // viewInfo.subresourceRange.nLayerCount = 6;
  // viewInfo.subresourceRange.nBaseMipLevel = 0;
  // viewInfo.subresourceRange.nLevelCount = 1;

  // m_skyboxView = m_device->CreateImageView(viewInfo);

  /* Create cube sampler */
  SamplerCreateInfo samplerInfo = {};
  samplerInfo.addressModeU = EAddressMode::CLAMP_TO_EDGE;
  samplerInfo.addressModeV = EAddressMode::CLAMP_TO_EDGE;
  samplerInfo.addressModeW = EAddressMode::CLAMP_TO_EDGE;
  samplerInfo.minFilter = EFilter::LINEAR;
  samplerInfo.magFilter = EFilter::LINEAR;
  samplerInfo.bAnisotropyEnable = false;
  samplerInfo.maxAnisotropy = 1.f;
  samplerInfo.bCompareEnable = false;
  samplerInfo.borderColor = EBorderColor::FLOAT_OPAQUE_WHITE;
  samplerInfo.mipmapMode = EMipmapMode::MIPMAP_MODE_LINEAR;
  samplerInfo.minLod = 0.f;
  samplerInfo.maxLod = 1.f;

  m_cubeSampler = m_device->CreateSampler(samplerInfo);
}

/**
 * Initializes the vertex and index buffers for a screen-aligned quad
 */
void DeferredRenderer::CreateScreenquadBuffer()
{
  Vector<ScreenQuadVertex> sqVertices = {{{-1.f, 1.f, 0.f}, {0.f, 0.f}},
                                         {{1.f, 1.f, 0.f}, {1.f, 0.f}},
                                         {{-1.f, -1.f, 0.f}, {0.f, 1.f}},
                                         {{1.f, -1.f, 0.f}, {1.f, 1.f}}};

  Vector<uint16_t> sqIndices = {0, 1, 2, 2, 1, 3};

  BufferCreateInfo vboInfo = {};
  vboInfo.nSize = sqVertices.size() * sizeof(ScreenQuadVertex);
  vboInfo.pcData = sqVertices.data();
  vboInfo.sharingMode = ESharingMode::EXCLUSIVE;
  vboInfo.type = EBufferType::VERTEX_BUFFER;
  vboInfo.usage = EBufferUsage::VERTEX_BUFFER | EBufferUsage::TRANSFER_DST;

  m_sqVBO = m_device->CreateBuffer(vboInfo);

  BufferCreateInfo iboInfo = {};
  iboInfo.nSize = sqIndices.size() * sizeof(uint16_t);
  iboInfo.pcData = sqIndices.data();
  iboInfo.sharingMode = ESharingMode::EXCLUSIVE;
  iboInfo.type = EBufferType::INDEX_BUFFER;
  iboInfo.usage = EBufferUsage::INDEX_BUFFER | EBufferUsage::TRANSFER_DST;

  m_sqIBO = m_device->CreateBuffer(iboInfo);
}