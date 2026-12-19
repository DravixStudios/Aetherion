#include "Core/Renderer/Rendering/Passes/TonemapPass.h"
#include "Core/Renderer/Rendering/RenderGraphContext.h"
#include "Core/Renderer/Rendering/TransientResourcePool.h"

/**
 * Initializes the pass (Base implementation)
 */
void TonemapPass::Init(Ref<Device> device)
{
  this->m_device = device;
}

/**
 * Initializes the pass
 */
void TonemapPass::Init(Ref<Device> device, Ref<Swapchain> swapchain,
                       uint32_t nFramesInFlight)
{
  this->m_device = device;
  this->m_nFramesInFlight = nFramesInFlight;

  /* Create sampler */
  SamplerCreateInfo samplerInfo = {};
  samplerInfo.magFilter = EFilter::LINEAR;
  samplerInfo.minFilter = EFilter::LINEAR;
  samplerInfo.mipmapMode = EMipmapMode::MIPMAP_MODE_LINEAR;
  samplerInfo.addressModeU = EAddressMode::CLAMP_TO_EDGE;
  samplerInfo.addressModeV = EAddressMode::CLAMP_TO_EDGE;
  samplerInfo.addressModeW = EAddressMode::CLAMP_TO_EDGE;

  this->m_sampler = device->CreateSampler(samplerInfo);

  this->CreateDescriptorSets();
  this->CreatePipeline(GPUFormat::BGRA8_UNORM);
}

/**
 * Setups the node
 */
void TonemapPass::SetupNode(RenderGraphBuilder &builder)
{
  builder.ReadTexture(this->m_input.hdrInput);
  builder.ReadTexture(this->m_input.emissiveInput);

  TextureDesc sceneDesc = {};
  sceneDesc.format = GPUFormat::BGRA8_UNORM;
  sceneDesc.nWidth = this->m_nWidth;
  sceneDesc.nHeight = this->m_nHeight;
  sceneDesc.usage = ETextureUsage::COLOR_ATTACHMENT | ETextureUsage::SAMPLED;

  this->m_output =
      builder.CreateColorOutput(sceneDesc, EImageLayout::SHADER_READ_ONLY);

  builder.SetDimensions(this->m_nWidth, this->m_nHeight);
}

/**
 * Executes the pass
 */
void TonemapPass::Execute(Ref<GraphicsContext> context,
                          RenderGraphContext &graphCtx, uint32_t nFrameIndex)
{
  /* Get the actual view for the input textures */
  Ref<ImageView> hdrView = graphCtx.GetImageView(this->m_input.hdrInput);
  Ref<ImageView> emissiveView =
      graphCtx.GetImageView(this->m_input.emissiveInput);

  /* Update descriptor set with the current view */
  this->UpdateDescriptorSet(nFrameIndex, hdrView, emissiveView);

  context->BindPipeline(this->m_pipeline);

  TonemapPushConstants pushConstants = {};
  pushConstants.nSampleCount = 4;

  context->PushConstants(this->m_pipelineLayout, EShaderStage::FRAGMENT, 0,
                         sizeof(pushConstants), &pushConstants);

  const Viewport vp{0.f,
                    0.f,
                    static_cast<float>(this->m_nWidth),
                    static_cast<float>(this->m_nHeight),
                    0.f,
                    1.f};
  context->SetViewport(vp);
  context->SetScissor({{0, 0}, {this->m_nWidth, this->m_nHeight}});

  context->BindDescriptorSets(0, {this->m_sets[nFrameIndex]});
  context->BindVertexBuffers({this->m_vertexBuffer});
  context->BindIndexBuffer(this->m_indexBuffer);

  context->DrawIndexed(this->m_nIndexCount, 1, 0, 0, 0);
}

void TonemapPass::SetInput(TextureHandle hdrInput, TextureHandle emissiveInput)
{
  this->m_input.hdrInput = hdrInput;
  this->m_input.emissiveInput = emissiveInput;
}

void TonemapPass::SetScreenQuad(Ref<GPUBuffer> vertexBuffer,
                                Ref<GPUBuffer> indexBuffer,
                                uint32_t nIndexCount)
{
  this->m_vertexBuffer = vertexBuffer;
  this->m_indexBuffer = indexBuffer;
  this->m_nIndexCount = nIndexCount;
}

void TonemapPass::CreateDescriptorSets()
{
  DescriptorSetLayoutBinding hdrBinding = {
      0, EDescriptorType::COMBINED_IMAGE_SAMPLER, 1, EShaderStage::FRAGMENT};
  DescriptorSetLayoutBinding emissiveBinding = {
      1, EDescriptorType::COMBINED_IMAGE_SAMPLER, 1, EShaderStage::FRAGMENT};

  DescriptorSetLayoutCreateInfo layoutInfo = {};
  layoutInfo.bindings = {hdrBinding, emissiveBinding};

  this->m_setLayout = this->m_device->CreateDescriptorSetLayout(layoutInfo);

  /* Pool */
  DescriptorPoolCreateInfo poolInfo = {};
  poolInfo.nMaxSets = this->m_nFramesInFlight;
  poolInfo.poolSizes = {
      {EDescriptorType::COMBINED_IMAGE_SAMPLER, 2 * this->m_nFramesInFlight}};

  this->m_pool = this->m_device->CreateDescriptorPool(poolInfo);

  /* Sets */
  this->m_sets.resize(this->m_nFramesInFlight);
  for (uint32_t i = 0; i < this->m_nFramesInFlight; i++)
  {
    this->m_sets[i] =
        this->m_device->CreateDescriptorSet(this->m_pool, this->m_setLayout);
  }
}

void TonemapPass::UpdateDescriptorSet(uint32_t nFrameIndex,
                                      Ref<ImageView> hdrView,
                                      Ref<ImageView> emissiveView)
{
  // TODO: Bulk texture write
  DescriptorImageInfo hdrInfo = {};
  hdrInfo.imageView = hdrView;
  hdrInfo.sampler = this->m_sampler;
  hdrInfo.texture = hdrView->GetImage();

  DescriptorImageInfo emissiveInfo = {};
  emissiveInfo.imageView = emissiveView;
  emissiveInfo.sampler = this->m_sampler;
  emissiveInfo.texture = emissiveView->GetImage();

  this->m_sets[nFrameIndex]->WriteTexture(0, 0, hdrInfo);
  this->m_sets[nFrameIndex]->WriteTexture(1, 0, emissiveInfo);
  this->m_sets[nFrameIndex]->UpdateWrites();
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
  plInfo.setLayouts = {this->m_setLayout};
  plInfo.pushConstantRanges = {pushRange};
  this->m_pipelineLayout = this->m_device->CreatePipelineLayout(plInfo);

  pipelineInfo.pipelineLayout = this->m_pipelineLayout;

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

  this->m_compatRenderPass = this->m_device->CreateRenderPass(rpInfo);

  pipelineInfo.renderPass = this->m_compatRenderPass;
  pipelineInfo.nSubpass = 0;

  /* Dynamic Rendering Color Formats if used */
  pipelineInfo.colorFormats = {format};

  this->m_pipeline = this->m_device->CreateGraphicsPipeline(pipelineInfo);
}
