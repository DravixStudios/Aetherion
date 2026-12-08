#pragma once
#include <iostream>
#include <spdlog/spdlog.h>
#include "Core/Input.h"
#include "Core/Time.h"

#include "Core/Containers.h"

#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>

#include "Core/Renderer/Renderer.h"
#include "Core/Renderer/Device.h"
#include "Core/Renderer/CommandPool.h"
#include "Core/Renderer/Swapchain.h"
#include "Core/Renderer/Rendering/DeferredRenderer.h"

#include "Core/Renderer/SceneCollector.h"

#ifdef RENDERER_USE_VULKAN
#include "Core/Renderer/Vulkan/VulkanRenderer.h"
#endif

#include "Core/Renderer/Semaphore.h"
#include "Core/Renderer/Fence.h"

#include "Core/Memory/MemoryArena.h"

/* TODO: Custom width */
#define WIDTH 1920
#define HEIGHT 1080

/* Forward declarations */
class SceneManager;
class ResourceManager;

enum class ERenderBackend {
    VULKAN,

    /* TODO */
    D3D12,
    D3D11,
    OPENGL,
    METAL
};

class Core {
public:
    Core();

    void Init();
    void Update();

    Ref<Renderer> GetRenderer() const { return this->m_renderer; }

    static Core* GetInstance();
private:
    ERenderBackend m_renderBackend;

    GLFWwindow* m_pWindow;
    static Core* m_instance;

    Input* m_input;
    Time* m_time;

    SceneManager* m_sceneMgr;
    ResourceManager* m_resMgr;

    Ref<Renderer> m_renderer;

    Ref<Device> m_device;
    Ref<CommandPool> m_pool;
    Vector<Ref<GraphicsContext>> m_contexts;

    Ref<Swapchain> m_swapchain;

    ESampleCount m_sampleCount;
    u32 m_nImageCount;

    DeferredRenderer m_deferredRenderer;

    Vector<Ref<Semaphore>> m_imageAvailableSemaphores;
    Vector<Ref<Semaphore>> m_renderFinishedSemaphores;
    Vector<Ref<Fence>> m_inFlightFences;

    SceneCollector m_sceneCollector;

    Map<u32, MemoryArena*> m_frameArenas;

    u32 m_nImageIndex = 0;

    bool m_bWindowResized = false;

    static void 
    FramebufferSizeCallback(GLFWwindow* pWindow, MAYBE_UNUSED int nWidth, MAYBE_UNUSED int nHeight) {
        Core* core = reinterpret_cast<Core*>(glfwGetWindowUserPointer(pWindow));
        if (core) {
            core->m_bWindowResized = true;
        }
    }

    void CreateSwapchain();
    void CreateSyncObjects();

    void SetupCallbacks();
    void SetupSceneCallbacks();
};