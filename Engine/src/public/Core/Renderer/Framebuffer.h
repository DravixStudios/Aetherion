#pragma once
#include "Core/Containers.h"

#include "Core/Renderer/ImageView.h"
#include "Core/Renderer/RenderPass.h"

struct FramebufferCreateInfo
{
  Ref<RenderPass> renderPass;
  Vector<Ref<ImageView>> attachments;
  uint32_t nWidth;
  uint32_t nHeight;
  uint32_t nLayers = 1;
};

class Framebuffer
{
public:
  static constexpr const char *CLASS_NAME = "Framebuffer";

  using Ptr = Ref<Framebuffer>;

  virtual ~Framebuffer() = default;

  virtual void Create(const FramebufferCreateInfo &createInfo) = 0;
};