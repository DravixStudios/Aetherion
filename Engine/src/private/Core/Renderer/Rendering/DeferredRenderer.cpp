#include "Core/Renderer/Rendering/DeferredRenderer.h"
#include "Core/Scene/SceneManager.h"
#include <Shared.Common.h>

#include <glm/gtc/quaternion.hpp>
#include <imgui/imgui.h>

static constexpr size_t MESH_UPLOADER_ARENA_SIZE = 16 * MB;

/**
* Deferred renderer initialization
* 
* @param device Logical device
* @param swapchain Swap chain
* @param nFramesInFlight Frames in flight count
* @param pWindow Output window
*/
void
DeferredRenderer::Init(Ref<Device> device, Ref<Swapchain> swapchain, u32 nFramesInFlight, GLFWwindow* pWindow) {
    this->m_device = device;
    this->m_nFramesInFlight = nFramesInFlight;
    this->m_pWindow = pWindow;
    
    Extent2D ext = swapchain->GetExtent();
    if (ext.width == 0 || ext.height == 0) {
        Logger::Warn("DeferredRenderer::Init: Swapchain extent is 0x0, forcing 1x1");
        ext.width = 1;
        ext.height = 1;
    }

    Logger::Info("DeferredRenderer::Init: Initializing with dimensions {}x{}", ext.width, ext.height);

    /* Render graph initialization */
    this->m_graph.Setup(device, nFramesInFlight);

    this->CreateScreenquadBuffer();
    this->LoadSkybox();

    //this->m_sunExtraction.Init(device, this->m_skybox, this->m_skyboxView, this->m_cubeSampler);

    /* Initialize passes */
    this->m_cullingPass.Init(device, this->m_nFramesInFlight);

    ESampleCount sampleCount = ESampleCount::SAMPLE_4; // TODO: Promote to config

    this->m_gbuffPass.SetSampleCount(sampleCount);
    this->m_gbuffPass.Init(device);
    this->m_gbuffPass.Resize(ext.width, ext.height);

    this->m_bentNormalPass.SetSampleCount(sampleCount);
    this->m_bentNormalPass.SetDimensions(ext.width, ext.height);
    this->m_bentNormalPass.SetScreenQuad(this->m_sqVBO, this->m_sqIBO, 6);
    this->m_bentNormalPass.Init(device, this->m_nFramesInFlight);

    this->m_shadowPass.SetCullingPass(&this->m_cullingPass);
    this->m_shadowPass.Init(device, this->m_nFramesInFlight);

    this->m_lightingPass.SetSampleCount(sampleCount);
    this->m_lightingPass.SetDimensions(ext.width, ext.height);
    this->m_lightingPass.Init(device, this->m_nFramesInFlight);

    Ref<DescriptorSet> gbuffSet = this->m_gbuffPass.GetReadDescriptorSet();

    this->m_lightingPass.SetGBufferDescriptorSet(gbuffSet);

    this->m_skyboxPass.SetSampleCount(sampleCount);
    this->m_skyboxPass.Init(device, this->m_nFramesInFlight);
    this->m_skyboxPass.SetDimensions(ext.width, ext.height);

    this->m_imguiPass.Init(device, this->m_nFramesInFlight);
    this->m_imguiPass.SetDimensions(ext.width, ext.height);
    this->m_imguiPass.SetWindow(this->m_pWindow);

    this->m_tonemapPass.Init(device, swapchain, this->m_nFramesInFlight);
    this->m_tonemapPass.SetDimensions(ext.width, ext.height);
    this->m_tonemapPass.SetScreenQuad(this->m_sqVBO, this->m_sqIBO, 6);

    this->m_skyAtmosphere.Init(device, this->m_nFramesInFlight);
    this->m_iblGen.Init(
        device, 
        this->m_skyAtmosphere.GetSkyboxTexture(),
        this->m_skyAtmosphere.GetSkyboxView(), 
        this->m_cubeSampler, 
        this->m_sqVBO, 
        this->m_sqIBO,
        this->m_nFramesInFlight
    );

    /* Create bindless resources */
    this->CreateBindlessResources();
    this->CreateSceneDescriptors();
    this->CreateSkyboxDescriptors();
    this->UpdateSkyboxDescriptor();

    this->m_pMeshUploaderArena = new MemoryArena(MESH_UPLOADER_ARENA_SIZE);
    this->m_pMeshUploader = new(this->m_pMeshUploaderArena) MeshUploader();

    /* MegaBuffer and MeshUploader initialization */
    this->m_megaBuffer.Init(device, 1024 * 1024, 3 * 1024 * 1024);
    this->m_pMeshUploader->Init(device, &this->m_megaBuffer, this->m_bindlessSet, this->m_defaultSampler);
}

/**
* Resizes the passes and the g-buffer manager
* 
* @param nWidth Width
* @param nHeight Height
*/
void
DeferredRenderer::Resize(u32 nWidth, u32 nHeight, bool bImGuiCall) {
    if (nWidth == 0 || nHeight == 0) {
        return;
    }

    this->m_device->WaitIdle();
    this->m_graph.Invalidate();

    this->m_gbuffPass.Resize(nWidth, nHeight);
    this->m_lightingPass.SetDimensions(nWidth, nHeight);
    this->m_skyboxPass.SetDimensions(nWidth, nHeight);
    this->m_tonemapPass.SetDimensions(nWidth, nHeight);
    this->m_bentNormalPass.SetDimensions(nWidth, nHeight);
    if (!bImGuiCall) this->m_imguiPass.Resize(nWidth, nHeight);

    this->m_lightingPass.SetGBufferDescriptorSet(this->m_gbuffPass.GetReadDescriptorSet());

    this->UpdateSkyboxDescriptor();
}

/**
* Invalidates the renderer and its render graph
*/
void
DeferredRenderer::Invalidate() {
    this->m_graph.Invalidate();
}

/**
* Executes the full deferred rendering pipeline
* 
* @param context Graphics context
* @param swapchain Swapchain
* @param drawData Collected scene data for drawing
* @param nImgIdx Current image index for frames-in-flight
*/
void
DeferredRenderer::Render(
	Ref<GraphicsContext> context,
	Ref<Swapchain> swapchain,
	const CollectedDrawData& drawData,
	u32 nImgIdx
) {
    if (this->m_imguiPass.HasPendingResize()) {
        ImVec2 sz = this->m_imguiPass.GetPendingSize();
        u32 nNewWidth = static_cast<u32>(sz.x);
        u32 nNewHeight = static_cast<u32>(sz.y);
        this->Resize(nNewWidth, nNewHeight, true);
        SceneManager::GetInstance()->SetDimensions(nNewWidth, nNewHeight);
        this->m_imguiPass.ClearPendingResize();
    }

    this->m_graph.Reset(nImgIdx);

    TextureHandle backBuffer = this->m_graph.ImportBackbuffer(
        swapchain->GetImage(nImgIdx),
        swapchain->GetImageView(nImgIdx)
    );

    if (this->m_imguiPass.SunChanged()) {
        const Vector3 forward = Vector3(0.f, 0.f, 1.f);
        const Vector3 sunRotation = this->m_imguiPass.GetSunRotation();

        const Quaternion q = Quaternion::FromEulerXYZ(GPUMath::ToRadians(Vector3(-sunRotation.x, sunRotation.y, sunRotation.z)));
        const Vector3 sunDir = Vector3::Normalize(q * forward);

        this->m_skyAtmosphere.SetSunDirection(sunDir);
        this->m_skyAtmosphere.SetViewProjection(drawData.view, drawData.proj);
        this->m_skyAtmosphere.Update(context, nImgIdx);
        this->m_shadowPass.SetSunDirection(sunDir);

        this->m_iblGen.Generate(context, nImgIdx);
        this->m_bIBLGenerated = true;

        this->m_sunDirection = sunDir;
        this->m_bSunBelowHorizon = sunDir.y < 0.f;
        
        this->m_imguiPass.NotifySunUpdated();
    }

    this->UploadSceneData(drawData, nImgIdx);

    this->m_cullingPass.SetViewProj(drawData.viewProj);

    this->UpdateSceneDescriptors(nImgIdx);

    /* Import G-Buffer resources */
    this->m_gbuffPass.ImportResources(this->m_graph);
   
    const Vector<MegaBuffer::Block>& blocks = this->m_megaBuffer.GetBlocks();
    const u32 nBlockCount = this->m_megaBuffer.GetBlockCount();

    Vector<u32> batchesPerBlock(nBlockCount, 0);
    for (const DrawBatch& batch : drawData.batches) {
        if (batch.nBlockIdx < nBlockCount) {
            batchesPerBlock[batch.nBlockIdx]++;
        }
    }

    u32 nMaxBatchesPerBlock = 0;
    for (u32 nCount : batchesPerBlock) {
        nMaxBatchesPerBlock = std::max(nMaxBatchesPerBlock, nCount);
    }
    nMaxBatchesPerBlock = std::max(nMaxBatchesPerBlock, 1u);

    this->m_cullingPass.SetTotalBlocks(nBlockCount);
    this->m_cullingPass.SetBatchesPerBlock(nMaxBatchesPerBlock);

    this->m_graph.AddNode("Culling",
        [&](RenderGraphBuilder& builder) { this->m_cullingPass.SetupNode(builder); },
        [&](Ref<GraphicsContext> context, RenderGraphContext& graphCtx) {
            this->m_cullingPass.Execute(context, graphCtx, nImgIdx);
        }
    );
    
    this->m_gbuffPass.SetSceneData(
        this->m_sceneSets[nImgIdx],
        this->m_sceneSetLayout,
        this->m_bindlessSet,
        this->m_bindlessLayout,
        blocks,
        nBlockCount,
        this->m_cullingPass.GetCountBuffer(),
        this->m_cullingPass.GetIndirectBuffer(),
        this->m_cullingPass.GetIndirectBuffer()->GetPerFrameSize() * nImgIdx,
        drawData.nTotalBatches,
        nMaxBatchesPerBlock,
        this->m_cullingPass.GetWVPBuffer()->GetAlignment(),
        this->m_cullingPass.GetMaterialBuffer()->GetAlignment()
    );

    /* 1. G-Buffer pass (Indirect) */
    this->m_graph.AddNode("GBuffer",
        [&](RenderGraphBuilder& builder) { this->m_gbuffPass.SetupNode(builder); },
        [&](Ref<GraphicsContext> context, RenderGraphContext& graphCtx) { 
            this->m_gbuffPass.Execute(context, graphCtx);
        }
    );

    /* 1.5. Bent normal pass */
    this->m_bentNormalPass.SetInput(this->m_gbuffPass.GetOutput().normal, this->m_gbuffPass.GetOutput().depth);
    this->m_bentNormalPass.SetOutput(this->m_gbuffPass.GetOutput().bentNormal);
    this->m_bentNormalPass.SetCameraData(drawData.view, drawData.proj);
    this->m_graph.AddNode("BentNormalPass", 
        [&](RenderGraphBuilder& builder) { this->m_bentNormalPass.SetupNode(builder); },
        [&](Ref<GraphicsContext> context, RenderGraphContext& graphCtx) {
            this->m_bentNormalPass.Execute(context, graphCtx, nImgIdx);
        }
    );

    /* 2. Shadow pass (Cascade shadow map) */
    this->m_shadowPass.SetSceneData(
        this->m_sceneSets[nImgIdx],
        this->m_sceneSetLayout,
        blocks,
        nBlockCount
    );
    this->m_shadowPass.SetCameraData(
        drawData.view,
        drawData.proj,
        3.f,
        1000.f
    );

    this->m_graph.AddNode("ShadowPass",
        [&](RenderGraphBuilder& builder) { this->m_shadowPass.SetupNode(builder); },
        [&](Ref<GraphicsContext> context, RenderGraphContext& graphCtx) {
            this->m_shadowPass.Execute(context, graphCtx, nImgIdx);
        }
    );

    /* 3. Lighting pass (HDR) */
    /* Sun intensity degradation below horizon */
    float sunIntensityMultiplier = 1.f;
    if (this->m_bSunBelowHorizon) {
        const float sunDirY = this->m_sunDirection.y + .000001f; // Avoid division by zero (shouldn't happen)
        ASSERT_DESC(this->m_sunDirection.y != 0.f, "m_sunDirection.y was 0. Automatically corrected the value");

        const float kSunFadeEnd = std::sin(glm::radians(10.f));
        sunIntensityMultiplier = std::clamp(1.f + (sunDirY / kSunFadeEnd), 0.f, 1.f);
    }

    const float kSunIntensity = 5.f * sunIntensityMultiplier; // TODO: Move this to a sun component

    this->m_lightingPass.SetDebugView(
        this->m_imguiPass.GetCurrentDebugViewType(), 
        this->m_imguiPass.GetCurrentDebugView()
    );

    this->m_lightingPass.SetInput(this->m_gbuffPass.GetOutput());
    this->m_lightingPass.SetCameraData(drawData.cameraPosition, drawData.invViewProj);
    this->m_lightingPass.SetSunData(this->m_sunDirection, kSunIntensity);
    this->m_lightingPass.SetShadowData(
        this->m_shadowPass.GetShadowTexture(),
        this->m_shadowPass.GetShadowArrayView(),
        this->m_shadowPass.GetShadowSampler(),
        this->m_shadowPass.GetCascadeBuffer()
    );

    this->m_lightingPass.SetLightData(
        this->m_iblGen.GetIrradianceView(),
        this->m_iblGen.GetPrefilterView(),
        this->m_iblGen.GetBRDFView(),
        this->m_sqVBO,
        this->m_sqIBO,
        this->m_cubeSampler,
        this->m_defaultSampler,
        6
    );

    this->m_lightingPass.SetGBufferDescriptorSet(this->m_gbuffPass.GetReadDescriptorSet());

    this->m_graph.AddNode("Lighting",
        [&](RenderGraphBuilder& builder) { this->m_lightingPass.SetupNode(builder); },
        [&](Ref<GraphicsContext> context, RenderGraphContext& graphCtx) { 
            this->m_lightingPass.Execute(context, graphCtx, nImgIdx); 
        }
    );

    /* 4. Skybox pass */
    if (this->m_lightingPass.GetOutput().hdrOutput.IsValid()) {
         this->m_skyboxPass.SetInput({ this->m_gbuffPass.GetOutput().depth, this->m_lightingPass.GetOutput().hdrOutput});

        this->m_skyboxPass.SetSkyboxData(
            this->m_skyboxSet,
            this->m_skyboxSetLayout,
            this->m_sqVBO,
            this->m_sqIBO,
            6
        );

        this->m_skyboxPass.UpdateCamera(drawData.view, drawData.proj, drawData.cameraPosition);

        this->m_graph.AddNode("Skybox",
            [&](RenderGraphBuilder& builder) { this->m_skyboxPass.SetupNode(builder); },
            [&](Ref<GraphicsContext> context, RenderGraphContext& graphCtx) {
                this->m_skyboxPass.Execute(context, graphCtx);
            }
        );
    }

    /* 5. Tonemap pass */
    this->m_tonemapPass.SetInput(
        this->m_lightingPass.GetOutput().hdrOutput,
        this->m_lightingPass.GetOutput().bloomThreshold);
    
    this->m_graph.AddNode("Tonemap",
        [&](RenderGraphBuilder& builder) { this->m_tonemapPass.SetupNode(builder); },
        [&](Ref<GraphicsContext> context, RenderGraphContext& graphCtx) {
            this->m_tonemapPass.Execute(context, graphCtx, nImgIdx);
        }
    );

    /* 6. ImGui Pass */
    this->m_imguiPass.SetInput(this->m_tonemapPass.GetOutput(), this->m_graph.GetPool(), nImgIdx);
    this->m_imguiPass.SetOutput(backBuffer);
    this->m_graph.AddNode("ImGui",
        [&](RenderGraphBuilder& builder) { this->m_imguiPass.SetupNode(builder); },
        [&](Ref<GraphicsContext> context, RenderGraphContext& graphCtx) {
            this->m_imguiPass.Execute(context, graphCtx, nImgIdx);
        }
    );

    this->m_graph.Compile();
    this->m_graph.Execute(context);
}

/**
* Uploads scene transformation and instance data to GPU buffers
* 
* @param data Draw data
* @param nFrameIdx Current frame index
*/
void 
DeferredRenderer::UploadSceneData(const CollectedDrawData& data, u32 nFrameIdx) {
    /* Reset ring buffers */
    this->m_cullingPass.GetInstanceBuffer()->Reset(nFrameIdx);
    this->m_cullingPass.GetMaterialBuffer()->Reset(nFrameIdx);
    this->m_cullingPass.GetBatchBuffer()->Reset(nFrameIdx);
    this->m_cullingPass.GetWVPBuffer()->Reset(nFrameIdx);

    this->m_cullingPass.SetTotalBatches(data.nTotalBatches);

    if (data.batches.empty()) return;

    /* Copy data to ring buffers */
    u32 nOffset = 0;

    /* Object instance data */
    void* ptr = this->m_cullingPass.GetInstanceBuffer()->Allocate(
        static_cast<u32>(data.instances.size() * sizeof(ObjectInstanceData)),
        nOffset
    );

    memcpy(ptr, data.instances.data(), data.instances.size() * sizeof(ObjectInstanceData));

    /* Material instance data */
    ptr = this->m_cullingPass.GetMaterialBuffer()->Allocate(
        static_cast<u32>(data.materials.size() * sizeof(MaterialInstanceData)),
        nOffset
    );

    memcpy(ptr, data.materials.data(), data.materials.size() * sizeof(MaterialInstanceData));

    /* Draw batches */
    ptr = this->m_cullingPass.GetBatchBuffer()->Allocate(
        static_cast<u32>(data.batches.size() * sizeof(DrawBatch)),
        nOffset
    );

    memcpy(ptr, data.batches.data(), data.batches.size() * sizeof(DrawBatch));

    /* WVP */
    ptr = this->m_cullingPass.GetWVPBuffer()->Allocate(
        static_cast<u32>(data.wvps.size() * sizeof(WVP)),
        nOffset
    );

    memcpy(ptr, data.wvps.data(), data.wvps.size() * sizeof(WVP));

    this->m_cullingPass.SetTotalBatches(data.nTotalBatches);
}

/**
* Creates descriptor set layout and pool for skybox rendering
*/
void
DeferredRenderer::CreateSkyboxDescriptors() {
    Vector<DescriptorSetLayoutBinding> bindings = {
        { 0, EDescriptorType::COMBINED_IMAGE_SAMPLER, 1, EShaderStage::FRAGMENT },
        { 1, EDescriptorType::COMBINED_IMAGE_SAMPLER, 1, EShaderStage::FRAGMENT }
    };

    DescriptorSetLayoutCreateInfo layoutInfo = { };
    layoutInfo.bindings = bindings;
    this->m_skyboxSetLayout = this->m_device->CreateDescriptorSetLayout(layoutInfo);

    DescriptorPoolCreateInfo poolInfo = { };
    poolInfo.nMaxSets = 1;
    poolInfo.poolSizes = {
        { EDescriptorType::COMBINED_IMAGE_SAMPLER, 2 }
    };
    this->m_skyboxPool = this->m_device->CreateDescriptorPool(poolInfo);

    this->m_skyboxSet = this->m_device->CreateDescriptorSet(this->m_skyboxPool, this->m_skyboxSetLayout);
}

/**
* Updates skybox descriptor set with textures
*/
void
DeferredRenderer::UpdateSkyboxDescriptor() {
    /* Skybox texture */
    DescriptorImageInfo skyboxInfo = { };
    skyboxInfo.imageView = this->m_skyAtmosphere.GetSkyboxView();
    skyboxInfo.sampler = this->m_cubeSampler;
    skyboxInfo.texture = this->m_skyAtmosphere.GetSkyboxTexture();

    /* Depth texture (from GBuffer) */
    DescriptorImageInfo depthInfo = { };
    depthInfo.imageView = this->m_gbuffPass.GetDepthView();
    depthInfo.sampler = this->m_defaultSampler;
    depthInfo.texture = this->m_gbuffPass.GetDepthView()->GetImage();

    this->m_skyboxSet->WriteTexture(0, 0, skyboxInfo);
    this->m_skyboxSet->WriteTexture(1, 0, depthInfo);
    this->m_skyboxSet->UpdateWrites();
}

/**
* Initializes bindless resource infrastructure (pool, layout, set, sampler)
*/
void
DeferredRenderer::CreateBindlessResources() {
    /* Descriptor pool for bindless textures */
    DescriptorPoolCreateInfo poolInfo = { };
    poolInfo.nMaxSets = 1;
    poolInfo.poolSizes = {
        { EDescriptorType::COMBINED_IMAGE_SAMPLER, 4096 }
    };
    poolInfo.bUpdateAfterBind = true;
    this->m_bindlessPool = this->m_device->CreateDescriptorPool(poolInfo);

    /* Bindless descriptor set layout */
    DescriptorSetLayoutCreateInfo layoutInfo = { };
    layoutInfo.bUpdateAfterBind = true;
    layoutInfo.bindings = {
        { 0, EDescriptorType::COMBINED_IMAGE_SAMPLER, 4096, EShaderStage::FRAGMENT, true }
    };
    this->m_bindlessLayout = this->m_device->CreateDescriptorSetLayout(layoutInfo);

    /* Bindless descriptor set */
    this->m_bindlessSet = this->m_device->CreateDescriptorSet(this->m_bindlessPool, this->m_bindlessLayout);

    /* Default sampler */
    SamplerCreateInfo samplerInfo = { };
    samplerInfo.magFilter = EFilter::LINEAR;
    samplerInfo.minFilter = EFilter::LINEAR;
    samplerInfo.mipmapMode = EMipmapMode::MIPMAP_MODE_LINEAR;
    samplerInfo.addressModeU = EAddressMode::REPEAT;
    samplerInfo.addressModeV = EAddressMode::REPEAT;
    samplerInfo.addressModeW = EAddressMode::REPEAT;
    samplerInfo.bAnisotropyEnable = true;
    samplerInfo.maxAnisotropy = 16.f;
    this->m_defaultSampler = this->m_device->CreateSampler(samplerInfo);
}

/**
* Uploads a mesh to the global mega-buffer
*
* @param meshData Mesh source data
*/
void
DeferredRenderer::UploadMesh(const MeshData& meshData) {
    if (!meshData.bLoaded) return;

    const String& name = meshData.name;
    if (this->m_uploadedMeshes.count(name) > 0 || this->m_pendingUploadedMeshes.count(name) > 0) return;

    UploadedMesh uploaded = this->m_pMeshUploader->Upload(meshData);
    if (this->m_pMeshUploader->HasPendingUploads()) {
        this->m_pendingUploadedMeshes[name] = std::move(uploaded);
    }
    else {
        this->m_uploadedMeshes[name] = std::move(uploaded);
    }
}

/**
* Unloads a mesh allocation from the mega-buffer
* 
* @param name Mesh name
*/
void 
DeferredRenderer::UnloadMesh(const String& name) {
    if (this->m_uploadedMeshes.count(name) > 0) {
        const UploadedMesh& uploadedMesh = this->m_uploadedMeshes.at(name);

        for (auto& [idx, subMesh] : uploadedMesh.subMeshes) {
            this->m_megaBuffer.Free(subMesh.geometry);
        }

        this->m_uploadedMeshes.erase(name);
    }
}

/**
* Finalizes the mesh uploads
*/
void
DeferredRenderer::FinalizeMeshUploads() {
    this->m_pMeshUploader->FinalizeUploads();

    if (this->m_pMeshUploader->HasPendingUploads()) {
        return;
    }

    for (auto& [name, uploaded] : this->m_pendingUploadedMeshes) {
        this->m_uploadedMeshes[name] = std::move(uploaded);
    }

    this->m_pendingUploadedMeshes.clear();
}

/**
* Initializes scene-wide descriptor sets and layouts (transformations, instances)
*/
void
DeferredRenderer::CreateSceneDescriptors() {
    /*
        Scene Descriptor layout (Set 0)
        Binding 0: Instance Data (Storage Buffer)
        Binding 1: Material Data (Storage Buffer)
        Binding 5: WVP Data (Storage buffer)
    */
    Vector<DescriptorSetLayoutBinding> bindings = {
        { 0, EDescriptorType::STORAGE_BUFFER, 1, EShaderStage::VERTEX | EShaderStage::FRAGMENT, false },
        { 1, EDescriptorType::STORAGE_BUFFER, 1, EShaderStage::VERTEX | EShaderStage::FRAGMENT, false },
        { 5, EDescriptorType::STORAGE_BUFFER, 1, EShaderStage::VERTEX, false }
    };

    /* Create descriptor set layout */
    DescriptorSetLayoutCreateInfo layoutInfo = { };
    layoutInfo.bindings = bindings;
    
    this->m_sceneSetLayout = this->m_device->CreateDescriptorSetLayout(layoutInfo);

    /* Create Descriptor pool */
    DescriptorPoolCreateInfo poolInfo = { };
    poolInfo.nMaxSets = this->m_nFramesInFlight;
    poolInfo.poolSizes = {
        { EDescriptorType::STORAGE_BUFFER, 3 * this->m_nFramesInFlight }
    };

    this->m_scenePool = this->m_device->CreateDescriptorPool(poolInfo);

    /* Allocate sets */
    this->m_sceneSets.resize(this->m_nFramesInFlight);
    for (u32 i = 0; i < this->m_nFramesInFlight; i++) {
        this->m_sceneSets[i] = this->m_device->CreateDescriptorSet(this->m_scenePool, this->m_sceneSetLayout);
    }
}

/**
* Updates scene descriptor sets for a specific frame index
* 
* @param nImgIdx Frame/Image index
*/
void
DeferredRenderer::UpdateSceneDescriptors(u32 nImgIdx) {
    Ref<DescriptorSet> currentSceneSet = this->m_sceneSets[nImgIdx];

    /* Binding 0: Instance data (from CullingPass) */
    DescriptorBufferInfo instanceInfo = { };
    instanceInfo.buffer = this->m_cullingPass.GetInstanceBuffer()->GetBuffer();
    instanceInfo.nOffset = this->m_cullingPass.GetInstanceBuffer()->GetPerFrameSize() * nImgIdx;
    instanceInfo.nRange = this->m_cullingPass.GetInstanceBuffer()->GetPerFrameSize();

    /* Binding 1: Material data (from CullingPass) */
    DescriptorBufferInfo materialInfo = { };
    materialInfo.buffer = this->m_cullingPass.GetMaterialBuffer()->GetBuffer();
    materialInfo.nOffset = this->m_cullingPass.GetMaterialBuffer()->GetPerFrameSize() * nImgIdx;
    materialInfo.nRange = this->m_cullingPass.GetMaterialBuffer()->GetPerFrameSize();

    /* Binding 5: WVP Data (from CullingPass) */
    DescriptorBufferInfo wvpInfo = { };
    wvpInfo.buffer = this->m_cullingPass.GetWVPBuffer()->GetBuffer();
    wvpInfo.nOffset = this->m_cullingPass.GetWVPBuffer()->GetPerFrameSize() * nImgIdx;
    wvpInfo.nRange = this->m_cullingPass.GetWVPBuffer()->GetPerFrameSize();
    
    currentSceneSet->WriteBuffer(0, 0, instanceInfo);
    currentSceneSet->WriteBuffer(1, 0, materialInfo);
    currentSceneSet->WriteBuffer(5, 0, wvpInfo);
    currentSceneSet->UpdateWrites();
}

/**
* Loads the skybox
*/
void
DeferredRenderer::LoadSkybox() {
    //void* pData = nullptr;
    //u32 nSize = 0;
    //u32 nFaceSize = 0;
    //bool bSkyboxLoaded = LoadCubemap("zwartkops_curve_afternoon_4k.exr", &pData, nSize, nFaceSize);
    //if (!bSkyboxLoaded) {
    //    Logger::Error("DeferredRenderer::Init: Failed loading skybox");
    //    throw std::runtime_error("DeferredRenderer::Init Failed loading skybox");
    //}

    ///* Create staging buffer */
    //BufferCreateInfo stagingInfo = { };
    //stagingInfo.nSize = nSize;
    //stagingInfo.pcData = pData;
    //stagingInfo.sharingMode = ESharingMode::EXCLUSIVE;
    //stagingInfo.type = EBufferType::STAGING_BUFFER;
    //stagingInfo.usage = EBufferUsage::TRANSFER_SRC;
    //
    //Ref<GPUBuffer> stagingBuff = this->m_device->CreateBuffer(stagingInfo);

    ///* Create texture */
    //TextureCreateInfo textureInfo = { };
    //textureInfo.buffer = stagingBuff;
    //textureInfo.extent = { nFaceSize, nFaceSize, 1 };
    //textureInfo.format = GPUFormat::RGBA32_FLOAT;
    //textureInfo.nMipLevels = 1;
    //textureInfo.nArrayLayers = 6;
    //textureInfo.samples = ESampleCount::SAMPLE_1;
    //textureInfo.usage = ETextureUsage::TRANSFER_DST | ETextureUsage::SAMPLED;
    //textureInfo.sharingMode = ESharingMode::EXCLUSIVE;
    //textureInfo.tiling = ETextureTiling::OPTIMAL;
    //textureInfo.imageType = ETextureDimensions::TYPE_2D;
    //textureInfo.initialLayout = ETextureLayout::UNDEFINED;
    //textureInfo.flags = ETextureFlags::CUBE_COMPATIBLE;

    //this->m_skybox = this->m_device->CreateTexture(textureInfo);

    ///* Create skybox image view */
    //ImageViewCreateInfo viewInfo = { };
    //viewInfo.viewType = EImageViewType::TYPE_CUBE;
    //viewInfo.image = this->m_skybox;
    //viewInfo.format = GPUFormat::RGBA32_FLOAT;
    //viewInfo.subresourceRange.aspectMask = EImageAspect::COLOR;
    //viewInfo.subresourceRange.nBaseArrayLayer = 0;
    //viewInfo.subresourceRange.nLayerCount = 6;
    //viewInfo.subresourceRange.nBaseMipLevel = 0;
    //viewInfo.subresourceRange.nLevelCount = 1;

    //this->m_skyboxView = this->m_device->CreateImageView(viewInfo);

    /* Create cube sampler */
    SamplerCreateInfo samplerInfo = { };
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

    this->m_cubeSampler = this->m_device->CreateSampler(samplerInfo);
}

/**
* Initializes the vertex and index buffers for a screen-aligned quad
*/
void
DeferredRenderer::CreateScreenquadBuffer() {
    Vector<ScreenQuadVertex> sqVertices = {
        { { -1.f, 1.f, 0.f }, { 0.f, 0.f } },
        { { 1.f, 1.f, 0.f }, { 1.f, 0.f } },
        { { -1.f, -1.f, 0.f }, { 0.f, 1.f } },
        { { 1.f, -1.f, 0.f }, { 1.f, 1.f } }
    };

    Vector<u16> sqIndices = {
        0, 1, 2,
        2, 1, 3
    };

    BufferCreateInfo vboInfo = { };
    vboInfo.nSize = sqVertices.size() * sizeof(ScreenQuadVertex);
    vboInfo.pcData = sqVertices.data();
    vboInfo.sharingMode = ESharingMode::EXCLUSIVE;
    vboInfo.type = EBufferType::VERTEX_BUFFER;
    vboInfo.usage = EBufferUsage::VERTEX_BUFFER | EBufferUsage::TRANSFER_DST;
    
    this->m_sqVBO = this->m_device->CreateBuffer(vboInfo);

    BufferCreateInfo iboInfo = { };
    iboInfo.nSize = sqIndices.size() * sizeof(u16);
    iboInfo.pcData = sqIndices.data();
    iboInfo.sharingMode = ESharingMode::EXCLUSIVE;
    iboInfo.type = EBufferType::INDEX_BUFFER;
    iboInfo.usage = EBufferUsage::INDEX_BUFFER | EBufferUsage::TRANSFER_DST;

    this->m_sqIBO = this->m_device->CreateBuffer(iboInfo);
}