#include "Core/Renderer/Rendering/Passes/LightingPass.h"

ETextureSamples ConvertSamples(ESampleCount sampleCount)
{
  ETextureSamples samples = ETextureSamples::ONE_SAMPLE;

  switch (sampleCount)
  {
  case ESampleCount::SAMPLE_1:
    samples = ETextureSamples::ONE_SAMPLE;
    break;
  case ESampleCount::SAMPLE_2:
    samples = ETextureSamples::TWO_SAMPLES;
    break;
  case ESampleCount::SAMPLE_4:
    samples = ETextureSamples::FOUR_SAMPLES;
    break;
  case ESampleCount::SAMPLE_8:
    samples = ETextureSamples::EIGHT_SAMPLES;
    break;
  default:
    samples = ETextureSamples::ONE_SAMPLE;
    break;
  }

  return samples;
}

/**
 * Lighting pass initialization
 */
void LightingPass::Init(Ref<Device> device)
{
  this->m_device = device;
}

void LightingPass::Init(Ref<Device> device, uint32_t nFramesInFlight)
{
  this->m_device = device;
  this->m_nFramesInFlight = nFramesInFlight;
}

/**
 * Lighting pass node setup
 */
void LightingPass::SetupNode(RenderGraphBuilder &builder)
{
  builder.ReadTexture(this->m_input.albedo);
  builder.ReadTexture(this->m_input.normal);
  builder.ReadTexture(this->m_input.orm);
  builder.ReadTexture(this->m_input.emissive);
  builder.ReadTexture(this->m_input.depth);

  builder.SetDimensions(this->m_nWidth, this->m_nHeight);

  TextureDesc texDesc = {};
  texDesc.format = GPUFormat::RGBA16_FLOAT;
  texDesc.nWidth = this->m_nWidth;
  texDesc.nHeight = this->m_nHeight;
  texDesc.usage = ETextureUsage::COLOR_ATTACHMENT | ETextureUsage::SAMPLED;
  texDesc.samples = ConvertSamples(this->m_sampleCount);

  this->m_output.hdrOutput =
      builder.CreateColorOutput(texDesc, EImageLayout::SHADER_READ_ONLY);
  this->m_output.bloomThreshold =
      builder.CreateColorOutput(texDesc, EImageLayout::SHADER_READ_ONLY);
}

/**
 * Executes the lighting pass
 *
 * @param context Graphics context
 * @param graphCtx Render graph context
 */
void LightingPass::Execute(Ref<GraphicsContext> context,
                           RenderGraphContext &graphCtx, uint32_t nFrameIndex)
{
  context->BindPipeline(this->m_pipeline);

  const Viewport vp{0.f,
                    0.f,
                    static_cast<float>(this->m_nWidth),
                    static_cast<float>(this->m_nHeight),
                    0.f,
                    1.f};
  context->SetViewport(vp);
  context->SetScissor({{0, 0}, {this->m_nWidth, this->m_nHeight}});

  /* Push constants */
  LightingPushConstants pushData = {};
  pushData.invViewProjection = GPUMath::Transpose(m_invViewProjection);
  pushData.cameraPosition = Vector4(this->m_cameraPosition, 1.f);
  pushData.sunDirection = this->m_sunDirection;
  pushData.sunIntensity = this->m_sunIntensity;
  pushData.debugView = (static_cast<uint16_t>(this->m_debugViewType) << 16) |
                       (this->m_debugView & 0xFFFF);
  pushData.sampleCount = static_cast<uint32_t>(this->m_sampleCount);

  context->PushConstants(this->m_pipelineLayout, EShaderStage::FRAGMENT, 0,
                         sizeof(LightingPushConstants), &pushData);

  /* Bind descriptor sets */
  context->BindDescriptorSets(0, {this->m_gbufferSet, this->m_lightSet});
  context->BindDescriptorSets(
      2, {this->m_shadowSet},
      {this->m_cascadeBuff->GetPerFrameSize() * nFrameIndex});

  context->BindVertexBuffers({this->m_vertexBuffer});

  context->BindIndexBuffer(this->m_indexBuffer);
  context->DrawIndexed(this->m_nIndexCount);
}

/**
 * Sets lighting pass input
 *
 * @param gbOutput G-Buffer output
 */
void LightingPass::SetInput(const GBufferPass::Output &gbOutput)
{
  this->m_input.albedo = gbOutput.albedo;
  this->m_input.normal = gbOutput.normal;
  this->m_input.orm = gbOutput.orm;
  this->m_input.emissive = gbOutput.emissive;
  this->m_input.depth = gbOutput.depth;
}

/**
 * Sets the light data
 *
 * @param lightSet Light descriptor set
 * @param vertexBuffer Vertex buffer (For screenquad)
 * @param indexBuffer Index bufer (For screenquad)
 */
void LightingPass::SetLightData(
    Ref<ImageView> irradiance, Ref<ImageView> prefilter, Ref<ImageView> brdf,
    Ref<GPUBuffer> vertexBuffer, Ref<GPUBuffer> indexBuffer,
    Ref<Sampler> cubeSampler, Ref<Sampler> linearSampler, uint32_t nIndexCount)
{
  this->m_irradiance = irradiance;
  this->m_prefilter = prefilter;
  this->m_brdf = brdf;
  this->m_vertexBuffer = vertexBuffer;
  this->m_indexBuffer = indexBuffer;
  this->m_cubeSampler = cubeSampler;
  this->m_linearSampler = linearSampler;
  this->m_nIndexCount = nIndexCount;

  if (this->m_device && !this->m_lightSet)
  {
    this->CreateDescriptorSet();
  }
}

/**
 * Creates lighting descriptor sets
 */
void LightingPass::SetGBufferDescriptorSet(Ref<DescriptorSet> set)
{
  this->m_gbufferSet = set;
}

void LightingPass::SetCameraData(const Vector3 &position,
                                 const GPUMath::Mat4 &invViewProjection)
{
  this->m_cameraPosition = position;
  this->m_invViewProjection = invViewProjection;
}

/**
 * Set lighting pass shadow data
 *
 * @param shadowArray Shadow array image
 * @param shadowArrayView Shadow array view
 * @param shadowSampler Shadow sampler
 * @param cascadeBuff Cascade data UBO Ring buffer
 */
void LightingPass::SetShadowData(Ref<GPUTexture> shadowArray,
                                 Ref<ImageView> shadowArrayView,
                                 Ref<Sampler> shadowSampler,
                                 Ref<GPURingBuffer> cascadeBuff)
{
  this->m_shadowArray = shadowArray;
  this->m_shadowArrayView = shadowArrayView;
  this->m_shadowSampler = shadowSampler;
  this->m_cascadeBuff = cascadeBuff;
}

/**
 * Set sun data
 *
 * @param sunDirection Sun direction
 * @param sunIntensity Intensity of the sun
 */
void LightingPass::SetSunData(const Vector3 &sunDirection, float sunIntensity)
{
  this->m_sunDirection = sunDirection;
  this->m_sunIntensity = sunIntensity;
}

/**
 * Creates lighting descriptor sets
 */
void LightingPass::CreateDescriptorSet()
{
  /* Create descriptor set layout */
  const Vector<DescriptorSetLayoutBinding> bindings = {
      {0, EDescriptorType::COMBINED_IMAGE_SAMPLER, 2, EShaderStage::FRAGMENT},
      {1, EDescriptorType::COMBINED_IMAGE_SAMPLER, 1, EShaderStage::FRAGMENT},
  };

  DescriptorSetLayoutCreateInfo layoutCreateInfo = {};
  layoutCreateInfo.bindings = bindings;
  layoutCreateInfo.bUpdateAfterBind = false;

  this->m_lightSetLayout =
      this->m_device->CreateDescriptorSetLayout(layoutCreateInfo);

  /*
      Create descriptor pool

      3 descriptors (irradiance, prefilter, brdf) per frame
  */
  DescriptorPoolCreateInfo poolInfo = {};
  poolInfo.nMaxSets = 1;
  poolInfo.poolSizes = {{EDescriptorType::COMBINED_IMAGE_SAMPLER, 3}};

  this->m_lightPool = this->m_device->CreateDescriptorPool(poolInfo);

  this->m_lightSet = this->m_device->CreateDescriptorSet(
      this->m_lightPool, this->m_lightSetLayout);

  /* Write descriptors */

  /* Irradiance map */
  DescriptorImageInfo irradianceInfo = {};
  irradianceInfo.imageView = this->m_irradiance;
  irradianceInfo.sampler = this->m_cubeSampler;
  irradianceInfo.texture = this->m_irradiance->GetImage();

  /* Prefilter map */
  DescriptorImageInfo prefilterInfo = {};
  prefilterInfo.imageView = this->m_prefilter;
  prefilterInfo.sampler = this->m_cubeSampler;
  prefilterInfo.texture = this->m_prefilter->GetImage();

  /* BRDF LUT */
  DescriptorImageInfo brdfInfo = {};
  brdfInfo.imageView = this->m_brdf;
  brdfInfo.sampler = this->m_linearSampler;
  brdfInfo.texture = this->m_brdf->GetImage();

  /* IBL Maps (Irradiance + Prefilter) */
  Vector<DescriptorImageInfo> iblInfos = {irradianceInfo, prefilterInfo};
  this->m_lightSet->WriteTextures(0, 0, iblInfos);

  this->m_lightSet->WriteTexture(1, 0, brdfInfo);

  this->m_lightSet->UpdateWrites();

  this->CreateShadowDescriptors();
  this->CreatePipeline();
}

/**
 * Create shadow descriptors
 */
void LightingPass::CreateShadowDescriptors()
{
  /* Create descriptor set layout */
  Vector<DescriptorSetLayoutBinding> bindings(2);
  bindings[0].nBinding = 0;
  bindings[0].descriptorType = EDescriptorType::COMBINED_IMAGE_SAMPLER;
  bindings[0].nDescriptorCount = 1;
  bindings[0].stageFlags = EShaderStage::FRAGMENT;

  bindings[1].nBinding = 1;
  bindings[1].descriptorType = EDescriptorType::UNIFORM_BUFFER_DYNAMIC;
  bindings[1].nDescriptorCount = 1;
  bindings[1].stageFlags = EShaderStage::FRAGMENT;

  DescriptorSetLayoutCreateInfo layoutInfo = {};
  layoutInfo.bindings = bindings;

  this->m_shadowSetLayout =
      this->m_device->CreateDescriptorSetLayout(layoutInfo);

  /* Create descriptor pool */
  Vector<DescriptorPoolSize> poolSizes(2);
  poolSizes[0].nDescriptorCount = 1;
  poolSizes[0].type = EDescriptorType::COMBINED_IMAGE_SAMPLER;

  poolSizes[1].nDescriptorCount = 1;
  poolSizes[1].type = EDescriptorType::UNIFORM_BUFFER_DYNAMIC;

  DescriptorPoolCreateInfo poolInfo = {};
  poolInfo.nMaxSets = 1;
  poolInfo.poolSizes = poolSizes;

  this->m_shadowPool = this->m_device->CreateDescriptorPool(poolInfo);

  /* Create descriptor set */
  this->m_shadowSet = this->m_device->CreateDescriptorSet(
      this->m_shadowPool, this->m_shadowSetLayout);

  /* Update descriptor sets */
  DescriptorImageInfo imageInfo = {};
  imageInfo.texture = this->m_shadowArray;
  imageInfo.imageView = this->m_shadowArrayView;
  imageInfo.sampler = this->m_shadowSampler;

  DescriptorBufferInfo bufferInfo = {};
  bufferInfo.buffer = this->m_cascadeBuff->GetBuffer();
  bufferInfo.nOffset = 0;
  bufferInfo.nRange = this->m_cascadeBuff->GetPerFrameSize();

  this->m_shadowSet->WriteTexture(0, 0, imageInfo);
  this->m_shadowSet->WriteBuffer(1, 0, bufferInfo);
  this->m_shadowSet->UpdateWrites();
}

void LightingPass::CreatePipeline()
{
  PushConstantRange pushRange = {};
  pushRange.nSize = sizeof(LightingPushConstants);
  pushRange.stage = EShaderStage::FRAGMENT;

  PipelineLayoutCreateInfo plInfo = {};
  plInfo.setLayouts = {this->m_gbufferSet->GetLayout(), this->m_lightSetLayout,
                       this->m_shadowSetLayout};
  plInfo.pushConstantRanges = {pushRange};

  this->m_pipelineLayout = this->m_device->CreatePipelineLayout(plInfo);

  /* Compile shaders (GLSL) */
  Ref<Shader> vertexShader = Shader::CreateShared();
  vertexShader->LoadFromGLSL("shaders/LightingPass.vert", EShaderStage::VERTEX);

  Ref<Shader> pixelShader = Shader::CreateShared();
  pixelShader->LoadFromGLSL("shaders/LightingPass.frag",
                            EShaderStage::FRAGMENT);

  /* Create graphics pipeline */
  GraphicsPipelineCreateInfo pipelineInfo = {};
  pipelineInfo.shaders = {vertexShader, pixelShader};

  /* Vertex bindings (ScreenQuad) */
  pipelineInfo.vertexBindings = {
      {0, sizeof(ScreenQuadVertex), false} // Per vertex
  };

  pipelineInfo.vertexAttributes = {
      {0, 0, GPUFormat::RGB32_FLOAT, offsetof(ScreenQuadVertex, position)},
      {1, 0, GPUFormat::RG32_FLOAT, offsetof(ScreenQuadVertex, texCoord)}};

  /* Multisampling */
  pipelineInfo.multisampleState.nSampleCount =
      static_cast<uint32_t>(this->m_sampleCount);

  /* Rasterization */
  pipelineInfo.rasterizationState.cullMode = ECullMode::BACK;
  pipelineInfo.rasterizationState.frontFace = EFrontFace::COUNTER_CLOCKWISE;

  /* Depth (Disable depth test for fullscreen quad) */
  pipelineInfo.depthStencilState.bDepthTestEnable = false;
  pipelineInfo.depthStencilState.bDepthWriteEnable = false;

  /* Color blend */
  ColorBlendAttachment colorBlend = {};
  colorBlend.bBlendEnable = false;
  colorBlend.bWriteR = colorBlend.bWriteG = colorBlend.bWriteB =
      colorBlend.bWriteA = true;

  ColorBlendState colorBlendState = {};
  colorBlendState.attachments = {colorBlend, colorBlend};

  pipelineInfo.colorBlendState = colorBlendState;

  /* Create a compatible render pass */
  /* TODO: Use dynamic rendering */
  RenderPassCreateInfo rpInfo = {};
  SubpassDependency shadowDependency = {};
  // shadowDependency.
  rpInfo.dependencies = GetDefaultSubpassDependencies(false);

  /* Attachment 0: HDR Output - RGBA16_FLOAT */
  AttachmentDescription colorAttachment = {};
  colorAttachment.format = GPUFormat::RGBA16_FLOAT;
  colorAttachment.sampleCount = this->m_sampleCount;
  colorAttachment.initialLayout = EImageLayout::UNDEFINED;
  colorAttachment.finalLayout = EImageLayout::SHADER_READ_ONLY;
  colorAttachment.loadOp = EAttachmentLoadOp::CLEAR;
  colorAttachment.storeOp = EAttachmentStoreOp::STORE;
  colorAttachment.stencilLoadOp = EAttachmentLoadOp::DONT_CARE;
  colorAttachment.stencilStoreOp = EAttachmentStoreOp::DONT_CARE;

  /* Attachment 1: Bloom threshold image - RGBA16_FLOAT */
  AttachmentDescription bloomAttachment = {};
  bloomAttachment.format = GPUFormat::RGBA16_FLOAT;
  bloomAttachment.sampleCount = this->m_sampleCount;
  bloomAttachment.initialLayout = EImageLayout::UNDEFINED;
  bloomAttachment.finalLayout = EImageLayout::SHADER_READ_ONLY;
  bloomAttachment.loadOp = EAttachmentLoadOp::CLEAR;
  bloomAttachment.storeOp = EAttachmentStoreOp::STORE;
  bloomAttachment.stencilLoadOp = EAttachmentLoadOp::DONT_CARE;
  bloomAttachment.stencilStoreOp = EAttachmentStoreOp::DONT_CARE;

  rpInfo.attachments = {colorAttachment, bloomAttachment};

  SubpassDescription subpass = {};
  subpass.colorAttachments = {{0, EImageLayout::COLOR_ATTACHMENT},
                              {1, EImageLayout::COLOR_ATTACHMENT}};
  rpInfo.subpasses = {subpass};

  Ref<RenderPass> renderPass = this->m_device->CreateRenderPass(rpInfo);

  /* Set color formats for Dynamic rendering */
  pipelineInfo.colorFormats = {GPUFormat::RGBA16_FLOAT};

  pipelineInfo.renderPass = renderPass;
  pipelineInfo.pipelineLayout = this->m_pipelineLayout;
  pipelineInfo.nSubpass = 0;

  this->m_pipeline = this->m_device->CreateGraphicsPipeline(pipelineInfo);
}