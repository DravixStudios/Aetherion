#pragma once
#include "Core/Containers.h"

#include "Core/Project/ProjectManager.h"
#include "Core/Renderer/ImGuiImpl.h"
#include "Core/Renderer/Rendering/GraphNode.h"
#include "Core/Renderer/Rendering/Passes/BasePass.h"
#include "Core/Renderer/Rendering/RenderGraphBuilder.h"

#include "Core/Renderer/Rendering/DebugViewDefs.h"

#include "Core/Scene/Scene.h"
#include "Core/Scene/SceneManager.h"

#include <glm/glm.hpp>
#include <imgui/imgui.h>

#define IMGUI_DESCRIPTOR_POOL_SIZE 64

class ImGuiPass : public BasePass
{
public:
  using OnSceneSaveCallback = std::function<void()>;
  using OnDropToViewport = std::function<void(const AssetHandle &)>;

  void Init(Ref<Device> device) override;
  void Init(Ref<Device> device, uint32_t nFramesInFlight);

  void SetupNode(RenderGraphBuilder &builder) override;

  void Execute(Ref<GraphicsContext> context, RenderGraphContext &graphCtx,
               uint32_t nImgIdx = 0) override;
  void Resize(uint32_t nWidth, uint32_t nHeight);

  bool HasPendingResize() const
  {
    return this->m_bPendingResize;
  }
  ImVec2 GetPendingSize() const
  {
    return this->m_pendingSize;
  }
  void ClearPendingResize()
  {
    this->m_bPendingResize = false;
  }

  Vector3 GetSunRotation() const
  {
    return this->m_sunRotation;
  }
  bool SunChanged()
  {
    return this->m_bSunChanged;
  }
  void NotifySunUpdated()
  {
    this->m_bSunChanged = false;
  }

  void SetInput(TextureHandle input, TransientResourcePool &transientPool,
                uint32_t nImgIdx);
  void SetOutput(TextureHandle output);
  void SetWindow(GLFWwindow *pWindow);

  const DebugView GetCurrentDebugView() const
  {
    return this->m_debugView;
  }
  const EDebugViewType GetCurrentDebugViewType() const
  {
    return this->m_debugViewType;
  }

  void SetOnSceneSaveCallback(OnSceneSaveCallback callback)
  {
    this->m_sceneSaveCallback = callback;
  }

  void SetOnDropToViewport(OnDropToViewport callback)
  {
    this->m_dropCallback = callback;
  }

private:
  void ShowAssetBrowser();
  void DrawHierarchyNode(Hierarchy &hierarchy,
                         const Ref<Hierarchy::HierarchyNode> &node);

  void CreateResources();
  void SetupTheme();

  TextureHandle m_input;
  TextureHandle m_output;

  uint32_t m_nFramesInFlight = 0;

  Vector3 m_sunRotation = Vector3(70.f, 70.f, 0.f);
  bool m_bSunChanged = true; // True by default for first calculations

  Ref<DescriptorPool> m_pool;
  Ref<RenderPass> m_renderPass;
  Ref<ImGuiImpl> m_imgui;
  Ref<Sampler> m_sampler;
  Vector<Ref<DescriptorSet>> m_sceneImGuiSets;

  ImVec2 m_viewportSize;
  bool m_bPendingResize = false;
  ImVec2 m_pendingSize = {0, 0};

  DebugView m_debugView = DEFAULT_VIEW;
  EDebugViewType m_debugViewType = EDebugViewType::DEFAULT;

  GLFWwindow *m_pWindow = nullptr;

  OnSceneSaveCallback m_sceneSaveCallback;
  OnDropToViewport m_dropCallback;
};