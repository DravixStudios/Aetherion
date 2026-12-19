#pragma once
#include "Core/Containers.h"
#include "Core/Renderer/Fence.h"
#include "Core/Renderer/GraphicsContext.h"
#include "Core/Renderer/Pipeline.h"
#include "Core/Renderer/RenderPass.h"
#include "Core/Renderer/Semaphore.h"
#include "Core/Renderer/Swapchain.h"

#include <GLFW/glfw3.h>
#include <imgui/imgui.h>

struct ImGuiImplCreateInfo
{
  GLFWwindow *pWindow = nullptr;
  Ref<RenderPass> renderPass;
  Ref<DescriptorPool> descriptorPool;
  uint32_t nFramesInFlight;
};

class ImGuiImpl
{
public:
  static constexpr const char *CLASS_NAME = "ImGuiImpl";

  using Ptr = Ref<ImGuiImpl>;

  virtual ~ImGuiImpl() = default;

  virtual void Create(const ImGuiImplCreateInfo &createInfo) = 0;

  virtual void NewFrame() = 0;
  virtual void Render(Ref<GraphicsContext> context) = 0;

  virtual Ref<DescriptorSet> AddTexture(Ref<Sampler> sampler,
                                        Ref<ImageView> imageView,
                                        EImageLayout imageLayout) = 0;

  virtual void RemoveTexture(Ref<DescriptorSet> set) = 0;

  virtual void Image(Ref<DescriptorSet> descriptorSet, ImVec2 imageSize) = 0;
  virtual bool ImageButton(Ref<DescriptorSet> descriptorSet,
                           const String &label, ImVec2 size) = 0;
};