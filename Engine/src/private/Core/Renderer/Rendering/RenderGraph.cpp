#include "Core/Renderer/Rendering/RenderGraph.h"
#include "Shared.Common.h"

/**
 * Setups the render graph
 * @param device Logical device
 */
void RenderGraph::Setup(Ref<Device> device, uint32_t nFramesInFlight)
{
  m_device = device;
  m_pool.Init(device);
  m_nFramesInFlight = nFramesInFlight;
}

/**
 * Imports a back buffer
 *
 * @param image Back buffer image
 * @param view Back buffer image view
 *
 * @returns Texture handle
 */
TextureHandle RenderGraph::ImportBackbuffer(Ref<GPUTexture> image,
                                            Ref<ImageView> view)
{
  return m_pool.ImportTexture(image, view);
}

/**
 * Imports a texture
 *
 * @param image Image to import
 * @param view Image view to import
 *
 * @returns Texture handle
 */
TextureHandle RenderGraph::ImportTexture(Ref<GPUTexture> image,
                                         Ref<ImageView> view)
{
  return m_pool.ImportTexture(image, view);
}

/**
 * Compiles the render graph
 */
void RenderGraph::Compile()
{
  if (!m_bCompiled)
  {
    CreateRenderPasses();
    CreateFramebuffers();
    m_bCompiled = true;
  }
}

/**
 * Creates the render passes
 */
void RenderGraph::CreateRenderPasses()
{
  Map<TextureHandle, EImageLayout> lastLayouts;

  for (GraphNode &node : m_nodes)
  {
    if (node.bIsComputeOnly)
    {
      continue;
    }

    // Reuse cached render pass if available
    if (node.renderPass)
    {
      // Still need to update layouts for subsequent nodes
      for (uint32_t i = 0; i < node.colorOutputs.size(); ++i)
      {
        lastLayouts[node.colorOutputs[i]] = node.colorFinalLayouts[i];
      }
      if (node.bHasDepth)
      {
        lastLayouts[node.depthOutput] = node.depthFinalLayout;
      }
      continue;
    }

    RenderPassCreateInfo rpInfo = {};

    /* Color attachments */
    for (uint32_t i = 0; i < node.colorOutputs.size(); ++i)
    {
      const TextureHandle &color = node.colorOutputs[i];
      Ref<ImageView> view = m_pool.GetImageView(color);
      ASSERT_DESC(color.IsValid(), "Invalid texture handle");
      ASSERT_DESC(view != nullptr, "Image view was null");

      EImageLayout initialLayout = EImageLayout::UNDEFINED;
      if (node.colorLoadOps[i] == EAttachmentLoadOp::LOAD)
      {
        if (lastLayouts.count(color))
        {
          initialLayout = lastLayouts[color];
        }
      }

      Ref<GPUTexture> tex = view->GetImage();
      ESampleCount sampleCount =
          tex ? tex->GetSamples() : ESampleCount::SAMPLE_1;

      AttachmentDescription attachment = {};
      attachment.format = view->GetFormat();
      attachment.sampleCount = sampleCount;
      attachment.initialLayout = initialLayout;
      attachment.finalLayout = node.colorFinalLayouts[i];
      attachment.loadOp = node.colorLoadOps[i];
      attachment.storeOp = EAttachmentStoreOp::STORE;
      attachment.stencilLoadOp = EAttachmentLoadOp::DONT_CARE;
      attachment.stencilStoreOp = EAttachmentStoreOp::DONT_CARE;

      rpInfo.attachments.push_back(attachment);

      // Update last known layout
      lastLayouts[color] = node.colorFinalLayouts[i];
    }

    /* Depth attachment */
    if (node.bHasDepth)
    {
      Ref<ImageView> depthView = m_pool.GetImageView(node.depthOutput);

      EImageLayout initialLayout = EImageLayout::UNDEFINED;
      if (node.depthLoadOp == EAttachmentLoadOp::LOAD)
      {
        if (lastLayouts.count(node.depthOutput))
        {
          initialLayout = lastLayouts[node.depthOutput];
        }
      }

      Ref<GPUTexture> depthTex = depthView->GetImage();
      ESampleCount depthSampleCount =
          depthTex ? depthTex->GetSamples() : ESampleCount::SAMPLE_1;

      AttachmentDescription depthAttachment = {};
      depthAttachment.format = depthView->GetFormat();
      depthAttachment.sampleCount = depthSampleCount;
      depthAttachment.initialLayout = initialLayout;
      depthAttachment.finalLayout = node.depthFinalLayout;
      depthAttachment.loadOp = node.depthLoadOp;
      depthAttachment.storeOp = EAttachmentStoreOp::STORE;
      depthAttachment.stencilLoadOp = EAttachmentLoadOp::DONT_CARE;
      depthAttachment.stencilStoreOp = EAttachmentStoreOp::DONT_CARE;

      rpInfo.attachments.push_back(depthAttachment);

      // Update last known layout
      lastLayouts[node.depthOutput] = node.depthFinalLayout;
    }

    /* Subpass */
    SubpassDescription subpass = {};
    for (uint32_t i = 0; i < node.colorOutputs.size(); ++i)
    {
      subpass.colorAttachments.push_back({i, EImageLayout::COLOR_ATTACHMENT});
    }

    if (node.bHasDepth)
    {
      subpass.bHasDepthStencil = true;
      subpass.depthStencilAttachment = {
          static_cast<uint32_t>(node.colorOutputs.size()),
          EImageLayout::DEPTH_STENCIL_ATTACHMENT};
    }

    rpInfo.subpasses.push_back(subpass);
    rpInfo.dependencies = GetDefaultSubpassDependencies(node.bHasDepth);

    node.renderPass = m_device->CreateRenderPass(rpInfo);

    m_cachedRenderPasses[String(node.name)] = node.renderPass;
  }
}

/**
 * Creates the framebuffers
 */
void RenderGraph::CreateFramebuffers()
{
  for (GraphNode &node : m_nodes)
  {
    if (node.bIsComputeOnly)
    {
      continue;
    }

    FramebufferCreateInfo fbInfo = {};
    fbInfo.renderPass = node.renderPass;

    for (TextureHandle &color : node.colorOutputs)
    {
      fbInfo.attachments.push_back(m_pool.GetImageView(color));
    }

    if (node.bHasDepth)
    {
      fbInfo.attachments.push_back(m_pool.GetImageView(node.depthOutput));
    }

    fbInfo.nWidth = node.nWidth;
    fbInfo.nHeight = node.nHeight;

    node.framebuffer = m_device->CreateFramebuffer(fbInfo);

    String nodeName(node.name);
    if (m_cachedFramebuffers[nodeName].size() < m_nFramesInFlight)
    {
      m_cachedFramebuffers[nodeName].resize(m_nFramesInFlight);
    }

    m_cachedFramebuffers[nodeName][m_nFrameIndex] =
        node.framebuffer;
  }
}

/**
 * Executes the render graph
 *
 * @param context Graphics context
 */
void RenderGraph::Execute(Ref<GraphicsContext> context)
{
  RenderGraphContext graphCtx;
  graphCtx.m_pool = &m_pool;

  for (GraphNode &node : m_nodes)
  {
    if (node.bIsComputeOnly)
    {
      node.execute(context, graphCtx);
      context->GlobalBarrier();
      continue;
    }

    /* Prepare the render pass */
    RenderPassBeginInfo beginInfo = {};
    beginInfo.renderPass = node.renderPass;
    beginInfo.framebuffer = node.framebuffer;
    beginInfo.renderArea = {{0, 0}, {node.nWidth, node.nHeight}};

    for (uint32_t i = 0; i < node.colorOutputs.size(); ++i)
    {
      beginInfo.clearValues.push_back(
          ClearValue{ClearColor{0.f, 0.f, 0.f, 1.f}});
    }

    if (node.bHasDepth)
    {
      beginInfo.clearValues.push_back(ClearValue{ClearDepthStencil{1.f, 0}});
    }

    /* Begin the render pass */
    context->BeginRenderPass(beginInfo);

    /* Execute the graph node */
    node.execute(context, graphCtx);

    /* End the render pass */
    context->EndRenderPass();
  }

  m_pool.EndFrame();
}

/**
 * Resets the render graph
 */
void RenderGraph::Reset(uint32_t nFrameIndex)
{
  m_nodes.clear();
  m_pool.BeginFrame();
  m_nFrameIndex = nFrameIndex;
  m_bCompiled = false;
}

/**
 * Invalidates the render graph
 */
void RenderGraph::Invalidate()
{
  m_nodes.clear();
  m_cachedFramebuffers.clear();
  m_cachedRenderPasses.clear();
  m_pool.Invalidate();
  m_bCompiled = false;
}