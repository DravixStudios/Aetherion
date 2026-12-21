#include "Core/Renderer/Rendering/Passes/TonemapPass.h"
#include "Core/Renderer/Rendering/RenderGraphContext.h"
#include "Core/Renderer/Rendering/TransientResourcePool.h"

/**
 * Initializes the pass (Base implementation)
 */
void TonemapPass::Init(Ref<Device> device)
{
  m_device = device;
}

/**
 * Initializes the pass
 */
void TonemapPass::Init(Ref<Device> device, Ref<Swapchain> swapchain,
                       uint32_t nFramesInFlight)
{
  m_device = device;
  m_nFramesInFlight = nFramesInFlight;

  /* Create sampler */
  SamplerCreateInfo samplerInfo = {};
  samplerInfo.magFilter = EFilter::LINEAR;
  samplerInfo.minFilter = EFilter::LINEAR;
  samplerInfo.mipmapMode = EMipmapMode::MIPMAP_MODE_LINEAR;
  samplerInfo.addressModeU = EAddressMode::CLAMP_TO_EDGE;
  samplerInfo.addressModeV = EAddressMode::CLAMP_TO_EDGE;
  samplerInfo.addressModeW = EAddressMode::CLAMP_TO_EDGE;

  m_sampler = device->CreateSampler(samplerInfo);

  CreateDescriptorSets();
  CreatePipeline(GPUFormat::BGRA8_UNORM);
}

/**
 * Setups the node
 */
void TonemapPass::SetupNode(RenderGraphBuilder &builder)
{
  builder.ReadTexture(m_input.hdrInput);
  builder.ReadTexture(m_input.emissiveInput);

  TextureDesc sceneDesc = {};
  sceneDesc.format = GPUFormat::BGRA8_UNORM;
  sceneDesc.nWidth = m_nWidth;
  sceneDesc.nHeight = m_nHeight;
  sceneDesc.usage = ETextureUsage::COLOR_ATTACHMENT | ETextureUsage::SAMPLED;

  m_output =
      builder.CreateColorOutput(sceneDesc, EImageLayout::SHADER_READ_ONLY);

  builder.SetDimensions(m_nWidth, m_nHeight);
}

/**
 * Executes the pass
 */
void TonemapPass::Execute(Ref<GraphicsContext> context,
                          RenderGraphContext &graphCtx, uint32_t nFrameIndex)
{
  /* Get the actual view for the input textures */
  Ref<ImageView> hdrView = graphCtx.GetImageView(m_input.hdrInput);
  Ref<ImageView> emissiveView =
      graphCtx.GetImageView(m_input.emissiveInput);

  /* Update descriptor set with the current view */
  UpdateDescriptorSet(nFrameIndex, hdrView, emissiveView);

  context->BindPipeline(m_pipeline);

  TonemapPushConstants pushConstants = {};
  pushConstants.nSampleCount = 4;

  context->PushConstants(m_pipelineLayout, EShaderStage::FRAGMENT, 0,
                         sizeof(pushConstants), &pushConstants);

  const Viewport vp{0.f,
                    0.f,
                    static_cast<float>(m_nWidth),
                    static_cast<float>(m_nHeight),
                    0.f,
                    1.f};
  context->SetViewport(vp);
  context->SetScissor({{0, 0}, {m_nWidth, m_nHeight}});

  context->BindDescriptorSets(0, {m_sets[nFrameIndex]});
  context->BindVertexBuffers({m_vertexBuffer});
  context->BindIndexBuffer(m_indexBuffer);

  context->DrawIndexed(m_nIndexCount, 1, 0, 0, 0);
}

void TonemapPass::SetInput(TextureHandle hdrInput, TextureHandle emissiveInput)
{
  m_input.hdrInput = hdrInput;
  m_input.emissiveInput = emissiveInput;
}

void TonemapPass::SetScreenQuad(Ref<GPUBuffer> vertexBuffer,
                                Ref<GPUBuffer> indexBuffer,
                                uint32_t nIndexCount)
{
  m_vertexBuffer = vertexBuffer;
  m_indexBuffer = indexBuffer;
  m_nIndexCount = nIndexCount;
}

void TonemapPass::CreateDescriptorSets()
{
  DescriptorSetLayoutBinding hdrBinding = {
      0, EDescriptorType::COMBINED_IMAGE_SAMPLER, 1, EShaderStage::FRAGMENT};
  DescriptorSetLayoutBinding emissiveBinding = {
      1, EDescriptorType::COMBINED_IMAGE_SAMPLER, 1, EShaderStage::FRAGMENT};

  DescriptorSetLayoutCreateInfo layoutInfo = {};
  layoutInfo.bindings = {hdrBinding, emissiveBinding};

  m_setLayout = m_device->CreateDescriptorSetLayout(layoutInfo);

  /* Pool */
  DescriptorPoolCreateInfo poolInfo = {};
  poolInfo.nMaxSets = m_nFramesInFlight;
  poolInfo.poolSizes = {
      {EDescriptorType::COMBINED_IMAGE_SAMPLER, 2 * m_nFramesInFlight}};

  m_pool = m_device->CreateDescriptorPool(poolInfo);

  /* Sets */
  m_sets.resize(m_nFramesInFlight);
  for (uint32_t i = 0; i < m_nFramesInFlight; i++)
  {
    m_sets[i] =
        m_device->CreateDescriptorSet(m_pool, m_setLayout);
  }
}

void TonemapPass::UpdateDescriptorSet(uint32_t nFrameIndex,
                                      Ref<ImageView> hdrView,
                                      Ref<ImageView> emissiveView)
{
  // TODO: Bulk texture write
  DescriptorImageInfo hdrInfo = {};
  hdrInfo.imageView = hdrView;
  hdrInfo.sampler = m_sampler;
  hdrInfo.texture = hdrView->GetImage();

  DescriptorImageInfo emissiveInfo = {};
  emissiveInfo.imageView = emissiveView;
  emissiveInfo.sampler = m_sampler;
  emissiveInfo.texture = emissiveView->GetImage();

  m_sets[nFrameIndex]->WriteTexture(0, 0, hdrInfo);
  m_sets[nFrameIndex]->WriteTexture(1, 0, emissiveInfo);
  m_sets[nFrameIndex]->UpdateWrites();
}

void TonemapPass::CreatePipeline(GPUFormat format)
{
  /* Shaders */
  Ref<Shader> vert = Shader::CreateShared();
  vert->LoadFromGLSL("shaders/TonemapPass.vert", EShaderStage::VERTEX);

  Ref<Shader> frag = Shader::CreateShared();
  frag->LoadFromGLSL("shaders/TonemapPass.frag", EShaderStage::FRAGMENT);

  PushConstantRange pushRange = {};
  pushRange.nSize = sizeof(TonemapPushConstants);
  pushRange.stage = EShaderStage::FRAGMENT;

  GraphicsPipelineCreateInfo pipelineInfo = {};
  pipelineInfo.shaders = {vert, frag};

  /* Vertex Input */
  pipelineInfo.vertexBindings = {{0, sizeof(ScreenQuadVertex), false}};
  pipelineInfo.vertexAttributes = {
      {0, 0, GPUFormat::RGB32_FLOAT, offsetof(ScreenQuadVertex, position)},
      {1, 0, GPUFormat::RG32_FLOAT, offsetof(ScreenQuadVertex, texCoord)}};

  /* Input Assembly etc. */
  pipelineInfo.rasterizationState.cullMode = ECullMode::NONE;
  pipelineInfo.rasterizationState.frontFace = EFrontFace::COUNTER_CLOCKWISE;

  pipelineInfo.depthStencilState.bDepthTestEnable = false;
  pipelineInfo.depthStencilState.bDepthWriteEnable = false;

  /* Blending - Disabled, we overwrite backbuffer */
  ColorBlendAttachment colorBlend = {};
  colorBlend.bBlendEnable = false;
  colorBlend.bWriteR = colorBlend.bWriteG = colorBlend.bWriteB =
      colorBlend.bWriteA = true;

  pipelineInfo.colorBlendState.attachments = {colorBlend};

  /* Layout */
  PipelineLayoutCreateInfo plInfo = {};
  plInfo.setLayouts = {m_setLayout};
  plInfo.pushConstantRanges = {pushRange};
  m_pipelineLayout = m_device->CreatePipelineLayout(plInfo);

  pipelineInfo.pipelineLayout = m_pipelineLayout;

  /* Compatible RenderPass */
  RenderPassCreateInfo rpInfo = {};
  rpInfo.dependencies = GetDefaultSubpassDependencies(false);

  AttachmentDescription colorAttachment = {};
  colorAttachment.format = format;
  colorAttachment.sampleCount = ESampleCount::SAMPLE_1;
  colorAttachment.initialLayout = EImageLayout::UNDEFINED;
  colorAttachment.finalLayout = EImageLayout::SHADER_READ_ONLY;
  colorAttachment.loadOp = EAttachmentLoadOp::CLEAR;
  colorAttachment.storeOp = EAttachmentStoreOp::STORE;

  rpInfo.attachments = {colorAttachment};

  SubpassDescription subpass = {};
  subpass.colorAttachments = {{0, EImageLayout::COLOR_ATTACHMENT}};
  rpInfo.subpasses = {subpass};

  m_compatRenderPass = m_device->CreateRenderPass(rpInfo);

  pipelineInfo.renderPass = m_compatRenderPass;
  pipelineInfo.nSubpass = 0;

  /* Dynamic Rendering Color Formats if used */
  pipelineInfo.colorFormats = {format};

  m_pipeline = m_device->CreateGraphicsPipeline(pipelineInfo);
}
