#include "Core/Core.h"
#include "Core/Scene/SceneManager.h"
#include "Core/Renderer/ResourceManager.h"
#include "Core/Project/ProjectManager.h"
#include "Shared.Common.h"

#include <nfd.h>

extern "C" int NFD_SaveDialogU8(char** outPath, const void* filterList, unsigned int filterCount, const char* defaultPath, const char* defaultName);
extern "C" const char* NFD_GetError(void);
extern "C" void NFD_FreePathU8(char* path);

#ifndef GIT_COMMIT
#define GIT_COMMIT "Unknown commit"
#endif

Core* Core::m_instance;

static constexpr size_t FRAME_ARENA_SIZE = 16 * MB; // 16MB for the frame arena

/* Drop callback for GLFW */
void
DropCallback(GLFWwindow* window, int nCount, const char** paths) {
    for (u32 i = 0; i < nCount; i++) {
        const char* path = paths[i];

        ProjectManager* projMgr = ProjectManager::GetInstance();

        if (!projMgr->ProjectLoaded()) {
            return;
        }

        Directory assetsDir = projMgr->GetAssetsDir();
        AssetManager::GetInstance()->ImportAsset(path, assetsDir.name);
    }
}

/* Core constructor */
Core::Core()
    : m_renderBackend(ERenderBackend::VULKAN), 
    m_resMgr(ResourceManager::GetInstance()), m_input(Input::GetInstance()),
    m_sampleCount(ESampleCount::SAMPLE_8), m_nImageCount(3), m_sceneMgr(SceneManager::GetInstance()) {}

/* Core init method */
void 
Core::Init() {
    /* Initialize GLFW */
    if (!glfwInit()) {
        spdlog::error("Error initializing GLFW");
        return;
    }

    /* 
        GLFW Window hints:
            We don't want OpenGL. WE WANT VULKAN!!!!
    */
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);

   
    this->m_pWindow = glfwCreateWindow(WIDTH, HEIGHT, "Aetherion Engine", nullptr, nullptr); // GLFW Window creation
    glfwSetWindowUserPointer(this->m_pWindow, this);

    glfwSetFramebufferSizeCallback(this->m_pWindow, FramebufferSizeCallback);

    /* Assert window is not null */
    if (this->m_pWindow == nullptr) {
        spdlog::error("Window not initialized");
        throw std::runtime_error("Window not initialized");
        return;
    }

    /* 
        Create a new Vulkan renderer instance.
           
        TODO: Change between graphics APIs.
            Note: When implemented many APIs and not only Vulkan.
    */

    switch (this->m_renderBackend) {
        case ERenderBackend::VULKAN:
#ifdef RENDERER_USE_VULKAN
            this->m_renderer = VulkanRenderer::CreateShared().As<Renderer>();
            break;
#else
            Logger::Error("Core::Init: Vulkan not available in this build");
#endif
        case ERenderBackend::D3D11:
        case ERenderBackend::D3D12:
        case ERenderBackend::METAL:
        case ERenderBackend::OPENGL:
            Logger::Error("Core::Init: Using non-implemented graphics APIs");
            return;
    }
    
    /* Create renderer */
    this->m_renderer->Create(this->m_pWindow);

    /* Create logical device */
    this->m_device = this->m_renderer->CreateDevice();

    /* Create a command pool for our Graphics context */
    CommandPoolCreateInfo poolInfo = { };
    poolInfo.flags = ECommandPoolFlags::RESET_COMMAND_BUFFER;
    poolInfo.nQueueFamilyIndex = 0; // 0 because Device will resolve it

    /* Create command pool */
    this->m_pool = this->m_device->CreateCommandPool(poolInfo, EQueueType::GRAPHICS);

    /* Create graphics context */
    this->m_contexts.resize(this->m_nImageCount);
    for (u32 i = 0; i < this->m_nImageCount; i++) {
        this->m_contexts[i] = this->m_device->CreateContext(this->m_pool);
    }
    
    this->CreateSwapchain();
    this->CreateSyncObjects();

    this->m_input->SetWindow(this->m_pWindow);
    glfwSetKeyCallback(this->m_pWindow, Input::KeyCallback);
    glfwSetDropCallback(this->m_pWindow, DropCallback);
    glfwSetMouseButtonCallback(this->m_pWindow, Input::MouseButtonCallback);

    this->m_deferredRenderer.Init(this->m_device, this->m_swapchain, this->m_nImageCount, this->m_pWindow);

    this->m_time = Time::GetInstance();

    this->m_sceneMgr = SceneManager::GetInstance();
    this->m_sceneMgr->Start();
    this->m_sceneMgr->SetDimensions(WIDTH, HEIGHT);

    /* Set window title with build commit */
    const String buildCommit(GIT_COMMIT);
    glfwSetWindowTitle(this->m_pWindow, String("No active project - Aetherion [" + buildCommit + "]").c_str());

    this->SetupCallbacks();
}

/* Our core update method */
void 
Core::Update() {
    /* While window should not close */
    while (!glfwWindowShouldClose(this->m_pWindow)) {
        this->m_time->PreUpdate();

        /* Manage window resizing */
        if (this->m_bWindowResized) {
            int nWidth = 0;
            int nHeight = 0;

            glfwGetFramebufferSize(this->m_pWindow, &nWidth, &nHeight);

            /* If window is minimized, wait till has dimensions again */
            while (nWidth == 0 || nHeight == 0) {
                glfwGetFramebufferSize(this->m_pWindow, &nWidth, &nHeight);
                glfwWaitEvents();
            }

            this->m_device->WaitIdle();

            this->m_deferredRenderer.Invalidate();
            this->m_swapchain->Rebuild(static_cast<u32>(nWidth), static_cast<u32>(nHeight));
            this->m_deferredRenderer.Resize(nWidth, nHeight);

            SceneManager::GetInstance()->SetDimensions(nWidth, nHeight);

            this->m_bWindowResized = false;
        }

        this->m_device->WaitForFence(this->m_inFlightFences[this->m_nImageIndex]);
        this->m_inFlightFences[this->m_nImageIndex]->Reset();

        u32 nImgIdx = this->m_swapchain->AcquireNextImage(
            UINT64_MAX, 
            this->m_imageAvailableSemaphores[this->m_nImageIndex],
            Ref<Fence>()
        );

        ASSERT_DESC(nImgIdx < this->m_nImageCount, "Image index was greater than the image count");

        Ref<GraphicsContext> context = this->m_contexts[this->m_nImageIndex];
        Ref<CommandBuffer> commandBuffer = context->GetCommandBuffer();
        commandBuffer->Reset();
        commandBuffer->Begin();

        Scene* currentScene = this->m_sceneMgr->GetCurrentScene();

        for (auto& [name, gameObject] : currentScene->GetObjects()) {
            auto components = gameObject->GetComponents();
            auto it = components.find("MeshComponent");
            if (it != components.end()) {
                Mesh* mesh = dynamic_cast<Mesh*>(it->second);
                if (mesh && mesh->IsLoaded()) {
                    this->m_deferredRenderer.UploadMesh(mesh->GetMeshData());

                    mesh->ClearTextureData();
                }
            }
        }

        this->m_deferredRenderer.FinalizeMeshUploads();

        const auto& meshCache = this->m_deferredRenderer.GetUploadedMeshes();
        this->m_sceneCollector.SetUploadedMeshes(&meshCache);

        /* Create per-frame memory arena */
        if (this->m_frameArenas.count(nImgIdx) == 0) {
            MemoryArena* pArena = new MemoryArena(FRAME_ARENA_SIZE);
            this->m_frameArenas[nImgIdx] = pArena;
        }

        MemoryArena* pFrameArena = this->m_frameArenas[nImgIdx];
        pFrameArena->Reset();

        CollectedDrawData drawData = this->m_sceneCollector.Collect(currentScene, pFrameArena);

        this->m_deferredRenderer.Render(context, this->m_swapchain, drawData, nImgIdx);

        commandBuffer->End();

        SubmitInfo submitInfo = { };
        submitInfo.commandBuffers = { commandBuffer };
        submitInfo.signalSemaphores = { this->m_renderFinishedSemaphores[this->m_nImageIndex] };
        submitInfo.waitSemaphores = { this->m_imageAvailableSemaphores[this->m_nImageIndex] };
        submitInfo.waitStages = { EPipelineStage::TOP_OF_PIPE };

        this->m_device->Submit(submitInfo, this->m_inFlightFences[this->m_nImageIndex]);

        this->m_swapchain->Present(nImgIdx, Vector{ this->m_renderFinishedSemaphores[this->m_nImageIndex] });

        glfwPollEvents(); // Poll GLFW events
        this->m_sceneMgr->Update();
        this->m_input->Close();
        this->m_time->PostUpdate();

        this->m_nImageIndex = (this->m_nImageIndex + 1) % this->m_nImageCount;
    }

    this->m_device->WaitIdle();
}

Core* 
Core::GetInstance() {
    if (Core::m_instance == nullptr)
        Core::m_instance = new Core();
    return Core::m_instance;
}

/**
* Creates swapchain
*/
void
Core::CreateSwapchain() {
    /* TODO: Image count user-selectable */
    SwapchainCreateInfo scInfo = { };
    scInfo.nImageCount = this->m_nImageCount;
    scInfo.pWindow = this->m_pWindow;
    scInfo.width = WIDTH;
    scInfo.height = HEIGHT;
    scInfo.bEnableDepthStencil = true;

    this->m_swapchain = this->m_device->CreateSwapchain(scInfo);
}

/**
* Creates synchronization objects
*/
void 
Core::CreateSyncObjects() {
    this->m_imageAvailableSemaphores.resize(this->m_nImageCount);
    this->m_renderFinishedSemaphores.resize(this->m_nImageCount);
    this->m_inFlightFences.resize(this->m_nImageCount);

    FenceCreateInfo fenceInfo = { };
    fenceInfo.flags = EFenceFlags::SIGNALED;

    for (u32 i = 0; i < this->m_nImageCount; i++) {
        Ref<Semaphore> renderSemaphore = this->m_device->CreateSemaphore();
        Ref<Semaphore> imageAvailableSemaphore = this->m_device->CreateSemaphore();
        Ref<Fence> inFlightFence = this->m_device->CreateFence(fenceInfo);

        this->m_imageAvailableSemaphores[i] = imageAvailableSemaphore;
        this->m_renderFinishedSemaphores[i] = renderSemaphore;
        this->m_inFlightFences[i] = inFlightFence;
    }


}

void
Core::SetupCallbacks() {
    /* On project opened callback */
    ProjectManager* pProjManager = ProjectManager::GetInstance();
    pProjManager->SetOnProjectOpenedCallback(
        [this, pProjManager](const Project::Asset& projectAsset) {
            const String title = projectAsset.name + " - Aetherion Engine";
            glfwSetWindowTitle(this->m_pWindow, title.c_str());

            const String editorScene = projectAsset.editorScene;
            const String runtimeScene = projectAsset.runtimeScene;

            const Directory projectDir = pProjManager->GetProjectDir();

            String fullScenePath = (fs::path(projectDir.name) / fs::path(editorScene)).string();

            /* Normalize scene path (Windows only) */
#if CURRENT_PLATFORM(PLATFORM_WINDOWS)
            std::replace(
                fullScenePath.begin(),
                fullScenePath.end(),
                '/',
                '\\'
            );
#endif

            /* TODO: Switch between editor and runtime scenes */
            const AssetHandle sceneHandle = AssetHandle::FromPath(fullScenePath, EAssetType::SCENE);

            const AssetVariant sceneAssetVariant = AssetManager::GetInstance()->GetAsset(sceneHandle);

            /* Check if asset variant holds SceneAsset */
            if (const SceneAsset* pSceneAsset = std::get_if<SceneAsset>(&sceneAssetVariant)) {
                const SceneAsset sceneAsset = *pSceneAsset;
                
                /* Add scene to the scene manager and set it as current */
                MAYBE_UNUSED Scene* pScene = this->m_sceneMgr->CreateSceneFromAsset(sceneAsset);
                this->m_sceneMgr->SetCurrentScene(pScene->GetName());

                this->SetupSceneCallbacks();
            }
            else {
                Logger::Error("Core::SetupCallbacks:[OnProjectOpenedCallback]: Not a SceneAsset");
                return;
            }
        }
    );

    /* On scene save callback */
    this->m_deferredRenderer.SetOnSceneSaveCallback([this]() {
        /* Get project manager */
        ProjectManager* projectMgr = ProjectManager::GetInstance();

        /* Check if we have any project loaded */
        if (!projectMgr->ProjectLoaded()) {
            Logger::Error("Core::SetupCallbacks:[OnSceneSaveCallback]: No project open");
            return;
        }

        /* Get current scene and project tree */
        Scene* scene = this->m_sceneMgr->GetCurrentScene();
        ProjectTree projectTree = projectMgr->GetProjectTree();
        Directory projectDir = projectTree.root->dir;

        /*
            Open a NFD Dialog

            TODO: Move this part to a separate class
            or system
        */
        char* outPath = nullptr;

        fs::path projectPath = projectDir.name;
        String sceneName = scene->GetName();
        String sceneFile = sceneName + ".aeth";

        int result = 0;
        try {
            result = NFD_SaveDialogU8(
                &outPath,
                nullptr,
                0,
                projectPath.string().c_str(),
                sceneFile.c_str()
            );
        }
        catch (const std::runtime_error& e) {
            Logger::Error("Core::SetupCallbacks:[OnSceneSaveCallback]: Runtime error in NFD_SaveDialogU8: {}", e.what());
            return;
        }
        catch (const std::exception& e) {
            Logger::Error("Core::SetupCallbacks:[OnSceneSaveCallback]: Exception in NFD_SaveDialogU8: {}", e.what());
            return;
        }
        catch (...) {
            Logger::Error("Core::SetupCallbacks:[OnSceneSaveCallback]: Unknown exception in NFD_SaveDialogU8");
            return;
        }

        /* Check NFD result */
        switch (result) {
        case 1:
            Logger::Debug("Core::SetupCallbacks:[OnSceneSaveCallback]: Saving scene.");
            break;
        case 2:
            Logger::Debug("Core::SetupCallbacks:[OnSceneSaveCallback]: User cancelled dialog");
            return;
        case 0:
        {
            const char* error = NFD_GetError();
            Logger::Error("Core::SetupCallbacks:[OnSceneSaveCallback]: {}", error);
            return;
        }
        }

        String scenePath;
        if (outPath) {
            scenePath = outPath;
            NFD_FreePathU8(outPath);
        }

        /*
            Serialize scene and save it

            TODO: Check that file is correctly saved
        */
        SceneAsset sceneAsset = scene->SerializeScene();

        AssetManager* assetMgr = AssetManager::GetInstance();

        if (!assetMgr->SaveScene(scenePath, sceneAsset)) {
            Logger::Error("Core::SetupCallbacks:[OnSceneSaveCallback]: Failed saving scene {}", scenePath);
            return;
        }

        Logger::Info("Core::SetupCallbacks:[OnSceneSaveCallback]: Scene {} saved at {}", sceneName, scenePath);
    });

    /* On drop to viewport callback */
    this->m_deferredRenderer.SetOnDropToViewportCallback([](const AssetHandle& handle) {
        /* Get required managers */
        MAYBE_UNUSED AssetManager* assetMgr = AssetManager::GetInstance();
        SceneManager* sceneMgr = SceneManager::GetInstance();

        Logger::Debug("Core::SetupCallbacks:[OnDropToViewportCallback]: Dropped asset: {} to viewport", handle.uuid);

        EAssetType assetType = handle.type;

        switch (assetType) {
        case EAssetType::MESH:
        {
            /*
            * If mesh asset dropped to viewport,
            * create a new gameobject with a MeshComponent
            */
            const Name& assetName = ProjectManagerHelpers::GetAssetName(handle);
            GameObject* pObj = new GameObject(String(assetName));
            //pObj->transform.Rotate(Vector3{ 90.f, 0.f, 0.f });
            pObj->transform.scale = Vector3(.05f, .05f, .05f);
            Mesh* pMesh = new Mesh("MeshComponent");
            pMesh->LoadAsset(handle);

            pObj->AddComponent("MeshComponent", pMesh);

            Scene* currentScene = sceneMgr->GetCurrentScene();
            currentScene->AddObject(pObj);

            break;
        }
        default:
            break;
        }
    });

    this->SetupSceneCallbacks();
}

void
Core::SetupSceneCallbacks() {
    Scene* pCurrentScene = this->m_sceneMgr->GetCurrentScene();

    if (pCurrentScene == nullptr) return;

    pCurrentScene->GetHierarchy().SetOnNodeDeleted([this, pCurrentScene](GameObject* pObj) {
        if (pObj == nullptr) return;

        Map<String, Component*> components = pObj->GetComponents();
        if (components.count("MeshComponent") > 0) {
            Mesh* pMeshComponent = dynamic_cast<Mesh*>(components.at("MeshComponent"));
            if (pMeshComponent && pMeshComponent->IsLoaded()) {
                String meshName = pMeshComponent->GetMeshData().name;

                this->m_deferredRenderer.UnloadMesh(meshName);
            }
        }
        pCurrentScene->DeleteObject(pObj);
    });
}