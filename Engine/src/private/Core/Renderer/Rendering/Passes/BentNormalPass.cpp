#include "Core/Renderer/Rendering/Passes/BentNormalPass.h"
#include "Core/Renderer/Rendering/RenderGraphContext.h"

/**
 * Bent normal pass initialization
 *
 * @param device Logical device
 */
void BentNormalPass::Init(Ref<Device> device)
{
  m_device = device;
}

void BentNormalPass::Init(Ref<Device> device, uint32_t nFramesInFlight)
{
  m_device = device;
  m_nFramesInFlight = nFramesInFlight;

  /* Create a linear sampler */
  SamplerCreateInfo samplerInfo = {};
  samplerInfo.addressModeU = EAddressMode::CLAMP_TO_EDGE;
  samplerInfo.addressModeV = EAddressMode::CLAMP_TO_EDGE;
  samplerInfo.addressModeW = EAddressMode::CLAMP_TO_EDGE;
  samplerInfo.bAnisotropyEnable = true;
  samplerInfo.maxAnisotropy = 16.f;
  samplerInfo.borderColor = EBorderColor::FLOAT_OPAQUE_WHITE;
  samplerInfo.bUnnormalizedCoordinates = false;
  samplerInfo.bCompareEnable = false;
  samplerInfo.compareOp = ECompareOp::NEVER;
  samplerInfo.minLod = 0.f;
  samplerInfo.maxLod = 0.f;
  samplerInfo.mipmapMode = EMipmapMode::MIPMAP_MODE_LINEAR;

  m_sampler = m_device->CreateSampler(samplerInfo);

  /* Create camera ring buffer */
  const uint32_t nCameraAlignment = NextPowerOf2(sizeof(CameraData));

  RingBufferCreateInfo cameraInfo = {};
  cameraInfo.nAlignment = nCameraAlignment;
  cameraInfo.nBufferSize = nCameraAlignment * m_nFramesInFlight;
  cameraInfo.nFramesInFlight = m_nFramesInFlight;
  cameraInfo.usage = EBufferUsage::UNIFORM_BUFFER;

  m_cameraBuff = m_device->CreateRingBuffer(cameraInfo);
}

/**
 * Bent normal pass node setup
 *
 * @param builder Render graph builder
 */
void BentNormalPass::SetupNode(RenderGraphBuilder &builder)
{
  builder.SetDimensions(m_nWidth, m_nHeight);
  builder.UseColorOutput(m_output, EImageLayout::SHADER_READ_ONLY);
}

/**
 * Set bent normal pass input
 *
 * @param normal Normal G-Buffer
 * @param depth Depth buffer
 */
void BentNormalPass::SetInput(TextureHandle normal, TextureHandle depth)
{
  m_input = {normal, depth};
}

void BentNormalPass::SetOutput(TextureHandle bentNormal)
{
  m_output = bentNormal;
}

/**
 * Executes the bent normal pass
 *
 * @param context Graphics context
 * @param graphCtx Render graph context
 * @param nFrameIdx Frame index
 */
void BentNormalPass::Execute(Ref<GraphicsContext> context,
                             RenderGraphContext &graphCtx, uint32_t nImgIdx)
{
  if (!m_pool)
    CreateDescriptors();
  if (!m_pipeline)
    CreatePipeline();

  Ref<GPUTexture> normal = graphCtx.GetTexture(m_input.normal);
  Ref<GPUTexture> depth = graphCtx.GetTexture(m_input.depth);

  Ref<ImageView> normalView = graphCtx.GetImageView(m_input.normal);
  Ref<ImageView> depthView = graphCtx.GetImageView(m_input.depth);

  DescriptorImageInfo normalInfo = {};
  normalInfo.sampler = m_sampler;
  normalInfo.imageView = normalView;
  normalInfo.texture = normal;

  DescriptorImageInfo depthInfo = {};
  depthInfo.sampler = m_sampler;
  depthInfo.imageView = depthView;
  depthInfo.texture = depth;

  Ref<DescriptorSet> descriptorSet = m_descriptorSets[nImgIdx];

  descriptorSet->WriteTexture(0, 0, normalInfo);
  descriptorSet->WriteTexture(1, 0, depthInfo);
  descriptorSet->UpdateWrites();

  /* Update camera data */
  m_cameraBuff->Reset(nImgIdx);

  CameraData cameraData = {};
  cameraData.inverseView =
      GPUMath::Transpose(GPUMath::AffineInverse(m_view));
  cameraData.inverseProjection =
      GPUMath::Transpose(GPUMath::Inverse(m_projection));
  cameraData.projection = GPUMath::Transpose(m_projection);
  cameraData.radius = 1.f;

  uint32_t nCamDataOffset = 0;
  void *pCamData = m_cameraBuff->Allocate(
      NextPowerOf2(sizeof(cameraData)), nCamDataOffset);

  memcpy(pCamData, &cameraData, sizeof(cameraData));

  /* Render */
  const Viewport vp{0.f,
                    0.f,
                    static_cast<float>(m_nWidth),
                    static_cast<float>(m_nHeight),
                    0.f,
                    1.f};
  context->SetViewport(vp);
  context->SetScissor({{0, 0}, {m_nWidth, m_nHeight}});
  context->BindPipeline(m_pipeline);
  context->BindDescriptorSets(0, {descriptorSet, m_cameraSet},
                              {nCamDataOffset});

  context->BindVertexBuffers({m_sqVBO});
  context->BindIndexBuffer(m_sqIBO);

  context->DrawIndexed(m_nIndexCount);
}

/**
 * Sets the screen quad for the bent
 * normal pass
 *
 * @param sqVBO Screen quad vertex buffer
 * @param sqIBO Screen quad index buffer
 * @param nIndexCount Index count
 */
void BentNormalPass::SetScreenQuad(Ref<GPUBuffer> sqVBO, Ref<GPUBuffer> sqIBO,
                                   uint32_t nIndexCount)
{
  m_sqVBO = sqVBO;
  m_sqIBO = sqIBO;
  m_nIndexCount = nIndexCount;
}

/**
 * Create bent normal pass pipeline
 */
void BentNormalPass::CreatePipeline()
{
  /* Compile shaders */
  Ref<Shader> VShader = Shader::CreateShared();
  Ref<Shader> PShader = Shader::CreateShared();

  VShader->LoadFromGLSL("shaders/BentNormal.vert", EShaderStage::VERTEX);
  PShader->LoadFromGLSL("shaders/BentNormal.frag", EShaderStage::FRAGMENT);

  /* Create pipeline layout */
  PipelineLayoutCreateInfo layoutInfo = {};
  layoutInfo.setLayouts = Vector{m_setLayout, m_cameraSetLayout};

  m_layout = m_device->CreatePipelineLayout(layoutInfo);

  /* Create compatible render pass */
  AttachmentDescription attachment;
  attachment.initialLayout = EImageLayout::UNDEFINED;
  attachment.finalLayout = EImageLayout::SHADER_READ_ONLY;
  attachment.loadOp = EAttachmentLoadOp::CLEAR;
  attachment.storeOp = EAttachmentStoreOp::STORE;
  attachment.stencilLoadOp = EAttachmentLoadOp::DONT_CARE;
  attachment.stencilStoreOp = EAttachmentStoreOp::DONT_CARE;
  attachment.format = GBufferLayout::BENT_NORMAL;
  attachment.sampleCount = m_sampleCount;

  SubpassDescription subpass = {};
  subpass.colorAttachments = {{0, EImageLayout::COLOR_ATTACHMENT}};

  RenderPassCreateInfo rpInfo = {};
  rpInfo.attachments = Vector{attachment};
  rpInfo.subpasses = Vector{subpass};
  rpInfo.dependencies = GetDefaultSubpassDependencies(false);

  m_renderPass = m_device->CreateRenderPass(rpInfo);

  /* Multisampling */
  MultisampleState ms = {};
  ms.nSampleCount = static_cast<uint32_t>(m_sampleCount);

  /* Rasterization */
  RasterizationState raster = {};
  raster.cullMode = ECullMode::NONE;
  raster.frontFace = EFrontFace::COUNTER_CLOCKWISE;
  raster.polygonMode = EPolygonMode::FILL;

  /* Depth stencil */
  DepthStencilState dsState = {};
  dsState.bDepthTestEnable = false;
  dsState.bStencilTestEnable = false;
  dsState.bDepthWriteEnable = false;

  /* Color blend */
  ColorBlendAttachment blendAttachment = {};
  blendAttachment.bBlendEnable = false;
  blendAttachment.bWriteR = blendAttachment.bWriteG = blendAttachment.bWriteB =
      blendAttachment.bWriteA = true;

  ColorBlendState colorBlend = {};
  colorBlend.attachments = {blendAttachment};

  /* Create graphics pipeline */
  GraphicsPipelineCreateInfo plInfo = {};
  plInfo.nSubpass = 0;
  plInfo.pipelineLayout = m_layout;
  plInfo.renderPass = m_renderPass;
  plInfo.colorFormats = Vector{GBufferLayout::BENT_NORMAL};
  plInfo.multisampleState = ms;
  plInfo.rasterizationState = raster;
  plInfo.depthStencilState = dsState;
  plInfo.shaders = Vector{VShader, PShader};
  plInfo.colorBlendState = colorBlend;
  plInfo.colorFormats = Vector{GBufferLayout::BENT_NORMAL};
  plInfo.vertexAttributes = {
      {0, 0, GPUFormat::RGB32_FLOAT, offsetof(ScreenQuadVertex, position)},
      {1, 0, GPUFormat::RG32_FLOAT, offsetof(ScreenQuadVertex, texCoord)},
  };
  plInfo.vertexBindings = {{0, sizeof(ScreenQuadVertex), false}};
  plInfo.topology = EPrimitiveTopology::TRIANGLE_LIST;

  m_pipeline = m_device->CreateGraphicsPipeline(plInfo);
}

void BentNormalPass::SetCameraData(GPUMath::Mat4 view, GPUMath::Mat4 projection)
{
  m_view = view;
  m_projection = projection;
}

/**
 * Create bent normal pass descriptors
 */
void BentNormalPass::CreateDescriptors()
{
  const Vector<DescriptorSetLayoutBinding> bindings = {
      {0, EDescriptorType::COMBINED_IMAGE_SAMPLER, 1, EShaderStage::FRAGMENT},
      {1, EDescriptorType::COMBINED_IMAGE_SAMPLER, 1, EShaderStage::FRAGMENT}};

  DescriptorSetLayoutCreateInfo layoutInfo = {};
  layoutInfo.bindings = bindings;

  m_setLayout = m_device->CreateDescriptorSetLayout(layoutInfo);

  /* Create descriptor pool */
  DescriptorPoolSize poolSize = {};
  poolSize.nDescriptorCount = 2 * m_nFramesInFlight;
  poolSize.type = EDescriptorType::COMBINED_IMAGE_SAMPLER;

  DescriptorPoolCreateInfo poolInfo = {};
  poolInfo.nMaxSets = m_nFramesInFlight;
  poolInfo.poolSizes = Vector{poolSize};

  m_pool = m_device->CreateDescriptorPool(poolInfo);

  /* Allocate descriptor sets */

  m_descriptorSets.resize(m_nFramesInFlight);

  for (uint32_t i = 0; i < m_nFramesInFlight; i++)
  {
    m_descriptorSets[i] =
        m_device->CreateDescriptorSet(m_pool, m_setLayout);
  }

  /* Create camera descriptor */
  const Vector<DescriptorSetLayoutBinding> cameraBindings = {
      {0, EDescriptorType::UNIFORM_BUFFER_DYNAMIC, 1, EShaderStage::FRAGMENT}};

  DescriptorSetLayoutCreateInfo cameraLayoutInfo = {};
  cameraLayoutInfo.bindings = cameraBindings;

  m_cameraSetLayout =
      m_device->CreateDescriptorSetLayout(cameraLayoutInfo);

  DescriptorPoolSize cameraPoolSize = {};
  cameraPoolSize.nDescriptorCount = 1;
  cameraPoolSize.type = EDescriptorType::UNIFORM_BUFFER_DYNAMIC;

  DescriptorPoolCreateInfo cameraPoolInfo = {};
  cameraPoolInfo.nMaxSets = 1;
  cameraPoolInfo.poolSizes = Vector{cameraPoolSize};

  m_cameraPool = m_device->CreateDescriptorPool(cameraPoolInfo);

  m_cameraSet = m_device->CreateDescriptorSet(
      m_cameraPool, m_cameraSetLayout);

  DescriptorBufferInfo cameraInfo = {};
  cameraInfo.buffer = m_cameraBuff->GetBuffer();
  cameraInfo.nOffset = 0;
  cameraInfo.nRange = sizeof(CameraData);

  m_cameraSet->WriteBuffer(0, 0, cameraInfo);
  m_cameraSet->UpdateWrites();
}