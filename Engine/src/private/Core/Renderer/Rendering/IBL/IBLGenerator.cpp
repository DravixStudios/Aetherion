#include "Core/Renderer/Rendering/IBL/IBLGenerator.h"

void IBLGenerator::Init(Ref<Device> device, Ref<GPUTexture> skybox,
                        Ref<ImageView> skyboxView, Ref<Sampler> sampler,
                        Ref<GPUBuffer> sqVBO, Ref<GPUBuffer> sqIBO,
                        uint32_t nFramesInFlight)
{
  m_device = device;
  m_nFramesInFlight = nFramesInFlight;
  m_skybox = skybox;
  m_skyboxView = skyboxView;
  m_sampler = sampler;
  m_sqVBO = sqVBO;
  m_sqIBO = sqIBO;

  CreateDescriptors();
  CreateRenderPasses();
  CreatePipelines();
  CreateResources();

  /* Write descriptor sets (once at init, not per frame) */
  DescriptorImageInfo skyboxInfo = {};
  skyboxInfo.texture = m_skybox;
  skyboxInfo.imageView = m_skyboxView;
  skyboxInfo.sampler = m_sampler;

  m_irradianceSet->WriteTexture(0, 0, skyboxInfo);
  m_prefilterSet->WriteTexture(0, 0, skyboxInfo);

  m_irradianceSet->UpdateWrites();
  m_prefilterSet->UpdateWrites();

  /* Write viewProj descriptor */
  DescriptorBufferInfo viewProjInfo = {};
  viewProjInfo.buffer = m_viewProjBuffer->GetBuffer();
  viewProjInfo.nOffset = 0;
  viewProjInfo.nRange = sizeof(ViewProjection);

  m_viewProjSet->WriteBuffer(0, 0, viewProjInfo);
  m_viewProjSet->UpdateWrites();
}

void IBLGenerator::Generate(Ref<GraphicsContext> context, uint32_t nFrameIdx)
{
  m_viewProjBuffer->Reset(nFrameIdx);

  /* Projection matrices for each cubemap face */
  const GPUMath::Mat4 captureProjection =
      GPUMath::PerspectiveFovRH(GPUMath::ToRadians(90.f), 1.f, .1f, 10.f);
  const GPUMath::Mat4 captureViews[] = {
      GPUMath::LookAt(Vector3(0.f), Vector3(-1.f, 0.f, 0.f),
                      Vector3(0.f, 1.f, 0.f)), // +X
      GPUMath::LookAt(Vector3(0.f), Vector3(1.f, 0.f, 0.f),
                      Vector3(0.f, 1.f, 0.f)), // -X
      GPUMath::LookAt(Vector3(0.f), Vector3(0.f, 1.f, 0.f),
                      Vector3(0.f, 0.f, -1.f)), // +Y
      GPUMath::LookAt(Vector3(0.f), Vector3(0.f, -1.f, 0.f),
                      Vector3(0.f, 0.f, 1.f)), // -Y
      GPUMath::LookAt(Vector3(0.f), Vector3(0.f, 0.f, 1.f),
                      Vector3(0.f, 1.f, 0.f)), // +Z
      GPUMath::LookAt(Vector3(0.f), Vector3(0.f, 0.f, -1.f),
                      Vector3(0.f, 1.f, 0.f)) // -Z
  };

  const ClearValue clearValue{{0.f, 0.f, 0.f, 1.f}};

  context->ImageBarrier(m_irradiance, EImageLayout::UNDEFINED,
                        EImageLayout::COLOR_ATTACHMENT, 6, 0);

  for (uint32_t nFace = 0; nFace < 6; nFace++)
  {
    RenderPassBeginInfo beginInfo = {};
    beginInfo.renderPass = m_irradianceRP;
    beginInfo.framebuffer = m_irradianceFBs[nFace];
    beginInfo.renderArea.extent = {IRRADIANCE_SIZE, IRRADIANCE_SIZE};
    beginInfo.clearValues = Vector{clearValue};

    context->BeginRenderPass(beginInfo);

    Viewport viewport = {};
    viewport.width = static_cast<float>(IRRADIANCE_SIZE);
    viewport.height = -static_cast<float>(IRRADIANCE_SIZE);
    viewport.x = 0.f;
    viewport.y = static_cast<float>(IRRADIANCE_SIZE);
    viewport.minDepth = 0.f;
    viewport.maxDepth = 1.f;

    Rect2D scissor = {};
    scissor.extent = {IRRADIANCE_SIZE, IRRADIANCE_SIZE};
    scissor.offset = {0, 0};

    context->SetViewport(viewport);
    context->SetScissor(scissor);

    context->BindPipeline(m_irradiancePipeline);
    context->BindDescriptorSets(0, Vector{m_irradianceSet});

    struct
    {
      GPUMath::Mat4 View;
      GPUMath::Mat4 Projection;
    } pushData;

    pushData.View = GPUMath::Transpose(captureViews[nFace]);
    pushData.Projection = GPUMath::Transpose(captureProjection);

    context->PushConstants(m_irradianceLayout, EShaderStage::VERTEX, 0,
                           sizeof(pushData), &pushData);

    context->BindVertexBuffers(Vector{m_cubeVBO});
    context->BindIndexBuffer(m_cubeIBO);

    context->DrawIndexed(m_nIndexCount);

    context->EndRenderPass();
  }

  context->ImageBarrier(m_irradiance, EImageLayout::COLOR_ATTACHMENT,
                        EImageLayout::SHADER_READ_ONLY, 6, 0);

  for (uint32_t nMip = 0; nMip < MIP_LEVELS; nMip++)
  {
    const uint32_t nMipSize = PREFILTER_SIZE >> nMip;
    const float roughness =
        static_cast<float>(nMip) / static_cast<float>(MIP_LEVELS - 1);

    context->ImageBarrier(m_prefilter, EImageLayout::UNDEFINED,
                          EImageLayout::COLOR_ATTACHMENT, 6, nMip);

    for (uint32_t nFace = 0; nFace < 6; nFace++)
    {
      RenderPassBeginInfo beginInfo = {};
      beginInfo.renderPass = m_prefilterRP;
      beginInfo.framebuffer = m_prefilterFBs[nMip][nFace];
      beginInfo.renderArea.extent = {nMipSize, nMipSize};
      beginInfo.clearValues = Vector{clearValue};

      context->BeginRenderPass(beginInfo);

      context->BindPipeline(m_prefilterPipeline);

      ViewProjection viewProj = {GPUMath::Transpose(captureViews[nFace]),
                                 GPUMath::Transpose(captureProjection)};

      uint32_t nViewProjectionOffset = 0;
      void *pViewProjection = m_viewProjBuffer->Allocate(
          sizeof(viewProj), nViewProjectionOffset);
      memcpy(pViewProjection, &viewProj, sizeof(viewProj));

      context->BindDescriptorSets(0, Vector{m_prefilterSet});

      context->BindDescriptorSets(1, Vector{m_viewProjSet},
                                  Vector{nViewProjectionOffset});

      struct
      {
        float roughness;
        uint32_t nMipLevel;
      } pushData;

      pushData.roughness = roughness;
      pushData.nMipLevel = nMip;

      context->PushConstants(m_prefilterLayout,
                             EShaderStage::VERTEX | EShaderStage::FRAGMENT, 0,
                             sizeof(pushData), &pushData);

      Viewport viewport = {};
      viewport.width = static_cast<float>(nMipSize);
      viewport.height = -static_cast<float>(nMipSize);
      viewport.x = 0.f;
      viewport.y = static_cast<float>(nMipSize);
      viewport.minDepth = 0.f;
      viewport.maxDepth = 1.f;

      Rect2D scissor = {};
      scissor.extent = {nMipSize, nMipSize};
      scissor.offset = {0, 0};

      context->SetViewport(viewport);
      context->SetScissor(scissor);

      context->BindVertexBuffers(Vector{m_cubeVBO});
      context->BindIndexBuffer(m_cubeIBO);

      context->DrawIndexed(m_nIndexCount);
      context->EndRenderPass();
    }

    context->ImageBarrier(m_prefilter, EImageLayout::COLOR_ATTACHMENT,
                          EImageLayout::SHADER_READ_ONLY, 6, nMip);
  }

  context->ImageBarrier(m_brdf, EImageLayout::UNDEFINED,
                        EImageLayout::COLOR_ATTACHMENT);

  {
    RenderPassBeginInfo beginInfo = {};
    beginInfo.framebuffer = m_brdfFB;
    beginInfo.renderPass = m_brdfRP;
    beginInfo.clearValues = Vector{clearValue};
    beginInfo.renderArea.extent = {BRDF_SIZE, BRDF_SIZE};

    context->BeginRenderPass(beginInfo);

    Viewport viewport = {};
    viewport.width = static_cast<float>(BRDF_SIZE);
    viewport.height = static_cast<float>(BRDF_SIZE);
    viewport.x = 0.f;
    viewport.y = 0.f;
    viewport.minDepth = 0.f;
    viewport.maxDepth = 1.f;

    Rect2D scissor = {};
    scissor.extent = {BRDF_SIZE, BRDF_SIZE};
    scissor.offset = {0, 0};

    context->SetViewport(viewport);
    context->SetScissor(scissor);

    context->BindVertexBuffers(Vector{m_sqVBO});
    context->BindIndexBuffer(m_sqIBO);
    context->BindPipeline(m_brdfPipeline);

    context->DrawIndexed(6);

    context->EndRenderPass();
  }

  context->ImageBarrier(m_brdf, EImageLayout::COLOR_ATTACHMENT,
                        EImageLayout::SHADER_READ_ONLY);
}

void IBLGenerator::CreateDescriptors()
{
  DescriptorSetLayoutBinding samplerBinding = {};
  samplerBinding.nBinding = 0;
  samplerBinding.descriptorType = EDescriptorType::COMBINED_IMAGE_SAMPLER;
  samplerBinding.nDescriptorCount = 1;
  samplerBinding.stageFlags = EShaderStage::FRAGMENT;

  DescriptorSetLayoutCreateInfo irradianceLayoutInfo = {};
  irradianceLayoutInfo.bindings = Vector{samplerBinding};

  m_irradianceSetLayout =
      m_device->CreateDescriptorSetLayout(irradianceLayoutInfo);

  DescriptorSetLayoutCreateInfo prefilterLayoutInfo = {};
  prefilterLayoutInfo.bindings = Vector{samplerBinding};

  m_prefilterSetLayout =
      m_device->CreateDescriptorSetLayout(prefilterLayoutInfo);

  DescriptorPoolSize poolSize = {};
  poolSize.nDescriptorCount = 1;
  poolSize.type = EDescriptorType::COMBINED_IMAGE_SAMPLER;

  DescriptorPoolCreateInfo poolInfo = {};
  poolInfo.nMaxSets = 1;
  poolInfo.poolSizes = Vector{poolSize};

  m_irradiancePool = m_device->CreateDescriptorPool(poolInfo);
  m_prefilterPool = m_device->CreateDescriptorPool(poolInfo);

  m_irradianceSet = m_device->CreateDescriptorSet(
      m_irradiancePool, m_irradianceSetLayout);
  m_prefilterSet = m_device->CreateDescriptorSet(
      m_prefilterPool, m_prefilterSetLayout);

  /* View projection descriptor set */
  DescriptorSetLayoutBinding viewProjBinding = {};
  viewProjBinding.descriptorType = EDescriptorType::UNIFORM_BUFFER_DYNAMIC;
  viewProjBinding.nBinding = 0;
  viewProjBinding.nDescriptorCount = 1;
  viewProjBinding.stageFlags = EShaderStage::VERTEX;

  DescriptorSetLayoutCreateInfo vpLayoutInfo = {};
  vpLayoutInfo.bindings = Vector{viewProjBinding};

  m_viewProjSetLayout =
      m_device->CreateDescriptorSetLayout(vpLayoutInfo);

  DescriptorPoolSize vpPoolSize = {};
  vpPoolSize.nDescriptorCount = 1;
  vpPoolSize.type = EDescriptorType::UNIFORM_BUFFER_DYNAMIC;

  DescriptorPoolCreateInfo vpPoolInfo = {};
  vpPoolInfo.nMaxSets = 1;
  vpPoolInfo.poolSizes = Vector{vpPoolSize};

  m_viewProjPool = m_device->CreateDescriptorPool(vpPoolInfo);

  m_viewProjSet = m_device->CreateDescriptorSet(
      m_viewProjPool, m_viewProjSetLayout);
}

void IBLGenerator::CreateRenderPasses()
{
  /* Irradiance render pass */
  AttachmentDescription irradianceAttachment = {};
  irradianceAttachment.format = CUBEMAP_FORMAT;
  irradianceAttachment.sampleCount = ESampleCount::SAMPLE_1;
  irradianceAttachment.loadOp = EAttachmentLoadOp::CLEAR;
  irradianceAttachment.storeOp = EAttachmentStoreOp::STORE;
  irradianceAttachment.stencilLoadOp = EAttachmentLoadOp::DONT_CARE;
  irradianceAttachment.stencilStoreOp = EAttachmentStoreOp::DONT_CARE;
  irradianceAttachment.initialLayout = EImageLayout::UNDEFINED;
  irradianceAttachment.finalLayout = EImageLayout::COLOR_ATTACHMENT;

  AttachmentReference irradianceRef = {};
  irradianceRef.nAttachment = 0;
  irradianceRef.layout = EImageLayout::COLOR_ATTACHMENT;

  SubpassDescription irradianceSubpass = {};
  irradianceSubpass.colorAttachments = Vector{irradianceRef};

  RenderPassCreateInfo irradianceRPInfo = {};
  irradianceRPInfo.attachments = Vector{irradianceAttachment};
  irradianceRPInfo.subpasses = Vector{irradianceSubpass};
  irradianceRPInfo.dependencies = GetDefaultSubpassDependencies(true);

  m_irradianceRP = m_device->CreateRenderPass(irradianceRPInfo);

  /* Prefilter render pass */
  AttachmentDescription prefilterAttachment = {};
  prefilterAttachment.format = CUBEMAP_FORMAT;
  prefilterAttachment.sampleCount = ESampleCount::SAMPLE_1;
  prefilterAttachment.loadOp = EAttachmentLoadOp::CLEAR;
  prefilterAttachment.storeOp = EAttachmentStoreOp::STORE;
  prefilterAttachment.stencilLoadOp = EAttachmentLoadOp::DONT_CARE;
  prefilterAttachment.stencilStoreOp = EAttachmentStoreOp::DONT_CARE;
  prefilterAttachment.initialLayout = EImageLayout::UNDEFINED;
  prefilterAttachment.finalLayout = EImageLayout::COLOR_ATTACHMENT;

  AttachmentReference prefilterRef = {};
  prefilterRef.nAttachment = 0;
  prefilterRef.layout = EImageLayout::COLOR_ATTACHMENT;

  SubpassDescription prefilterSubpass = {};
  prefilterSubpass.colorAttachments = Vector{prefilterRef};

  RenderPassCreateInfo prefilterRPInfo = {};
  prefilterRPInfo.attachments = Vector{prefilterAttachment};
  prefilterRPInfo.subpasses = Vector{prefilterSubpass};
  prefilterRPInfo.dependencies = GetDefaultSubpassDependencies(true);

  m_prefilterRP = m_device->CreateRenderPass(prefilterRPInfo);

  /* BRDF render pass */
  AttachmentDescription brdfAttachment = {};
  brdfAttachment.format = BRDF_FORMAT;
  brdfAttachment.sampleCount = ESampleCount::SAMPLE_1;
  brdfAttachment.loadOp = EAttachmentLoadOp::CLEAR;
  brdfAttachment.storeOp = EAttachmentStoreOp::STORE;
  brdfAttachment.stencilLoadOp = EAttachmentLoadOp::DONT_CARE;
  brdfAttachment.stencilStoreOp = EAttachmentStoreOp::DONT_CARE;
  brdfAttachment.initialLayout = EImageLayout::UNDEFINED;
  brdfAttachment.finalLayout = EImageLayout::COLOR_ATTACHMENT;

  AttachmentReference brdfRef = {};
  brdfRef.nAttachment = 0;
  brdfRef.layout = EImageLayout::COLOR_ATTACHMENT;

  SubpassDescription brdfSubpass = {};
  brdfSubpass.colorAttachments = Vector{brdfRef};

  RenderPassCreateInfo brdfRPInfo = {};
  brdfRPInfo.attachments = Vector{brdfAttachment};
  brdfRPInfo.subpasses = Vector{brdfSubpass};
  brdfRPInfo.dependencies = GetDefaultSubpassDependencies();

  m_brdfRP = m_device->CreateRenderPass(brdfRPInfo);
}

void IBLGenerator::CreatePipelines()
{
  RasterizationState iblRaster = {};
  iblRaster.cullMode = ECullMode::NONE;
  iblRaster.frontFace = EFrontFace::COUNTER_CLOCKWISE;
  iblRaster.polygonMode = EPolygonMode::FILL;
  iblRaster.lineWidth = 1.f;

  MultisampleState iblMS = {};
  iblMS.nSampleCount = 1;

  ColorBlendAttachment colorBlend = {};
  colorBlend.bBlendEnable = false;
  colorBlend.bWriteR = colorBlend.bWriteG = colorBlend.bWriteB =
      colorBlend.bWriteA = true;

  ColorBlendState blendState = {};
  blendState.bLogicOpEnable = false;
  blendState.attachments = {colorBlend};

  DepthStencilState dsState = {};
  dsState.bDepthTestEnable = false;
  dsState.bDepthWriteEnable = false;
  dsState.bStencilTestEnable = false;

  PushConstantRange pushRange = {};

  struct ScreenQuadVertex
  {
    glm::vec3 position;
    glm::vec2 texCoord;
  };

  /* Irradiance pipeline */
  VertexInputBinding irradianceBindingDesc(1);
  irradianceBindingDesc.nBinding = 0;
  irradianceBindingDesc.nStride = sizeof(glm::vec3);
  irradianceBindingDesc.bPerInstance = false;

  VertexInputAttribute irradianceAttrib = {};
  irradianceAttrib.nBinding = 0;
  irradianceAttrib.nOffset = 0;
  irradianceAttrib.format = GPUFormat::RGB32_FLOAT;
  irradianceAttrib.nLocation = 0;

  Ref<Shader> irradianceVS = Shader::CreateShared();
  Ref<Shader> irradiancePS = Shader::CreateShared();

  irradianceVS->LoadFromGLSL("shaders/IrradianceConvolution.vert",
                             EShaderStage::VERTEX);
  irradiancePS->LoadFromGLSL("shaders/IrradianceConvolution.frag",
                             EShaderStage::FRAGMENT);

  pushRange.stage = EShaderStage::VERTEX;
  pushRange.nSize = sizeof(GPUMath::Mat4) * 2;

  PipelineLayoutCreateInfo irradianceLayoutInfo = {};
  irradianceLayoutInfo.setLayouts = {m_irradianceSetLayout};
  irradianceLayoutInfo.pushConstantRanges = {pushRange};

  m_irradianceLayout =
      m_device->CreatePipelineLayout(irradianceLayoutInfo);

  GraphicsPipelineCreateInfo irradiancePipelineInfo = {};
  irradiancePipelineInfo.colorBlendState = blendState;
  irradiancePipelineInfo.vertexBindings = {irradianceBindingDesc};
  irradiancePipelineInfo.vertexAttributes = {irradianceAttrib};
  irradiancePipelineInfo.nSubpass = 0;
  irradiancePipelineInfo.colorFormats = {CUBEMAP_FORMAT};
  irradiancePipelineInfo.rasterizationState = iblRaster;
  irradiancePipelineInfo.multisampleState = iblMS;
  irradiancePipelineInfo.shaders = {irradianceVS, irradiancePS};
  irradiancePipelineInfo.pipelineLayout = m_irradianceLayout;
  irradiancePipelineInfo.topology = EPrimitiveTopology::TRIANGLE_LIST;
  irradiancePipelineInfo.depthStencilState = dsState;
  irradiancePipelineInfo.renderPass = m_irradianceRP;

  m_irradiancePipeline =
      m_device->CreateGraphicsPipeline(irradiancePipelineInfo);

  /* Prefilter pipeline */
  VertexInputBinding prefilterBindingDesc(1);
  prefilterBindingDesc.nBinding = 0;
  prefilterBindingDesc.nStride = sizeof(glm::vec3);
  prefilterBindingDesc.bPerInstance = false;

  VertexInputAttribute prefilterAttrib = {};
  prefilterAttrib.nBinding = 0;
  prefilterAttrib.nOffset = 0;
  prefilterAttrib.format = GPUFormat::RGB32_FLOAT;
  prefilterAttrib.nLocation = 0;

  Ref<Shader> prefilterVS = Shader::CreateShared();
  Ref<Shader> prefilterPS = Shader::CreateShared();

  prefilterVS->LoadFromGLSL("shaders/PrefilterEnvMap.vert",
                            EShaderStage::VERTEX);
  prefilterPS->LoadFromGLSL("shaders/PrefilterEnvMap.frag",
                            EShaderStage::FRAGMENT);

  pushRange.stage = EShaderStage::VERTEX | EShaderStage::FRAGMENT;
  pushRange.nSize = sizeof(uint32_t) * 2;

  PipelineLayoutCreateInfo prefilterLayoutInfo = {};
  prefilterLayoutInfo.setLayouts = {m_prefilterSetLayout,
                                    m_viewProjSetLayout};
  prefilterLayoutInfo.pushConstantRanges = {pushRange};

  m_prefilterLayout =
      m_device->CreatePipelineLayout(prefilterLayoutInfo);

  GraphicsPipelineCreateInfo prefilterPipelineInfo = {};
  prefilterPipelineInfo.colorBlendState = blendState;
  prefilterPipelineInfo.vertexBindings = {prefilterBindingDesc};
  prefilterPipelineInfo.vertexAttributes = {prefilterAttrib};
  prefilterPipelineInfo.nSubpass = 0;
  prefilterPipelineInfo.colorFormats = {CUBEMAP_FORMAT};
  prefilterPipelineInfo.rasterizationState = iblRaster;
  prefilterPipelineInfo.multisampleState = iblMS;
  prefilterPipelineInfo.shaders = {prefilterVS, prefilterPS};
  prefilterPipelineInfo.pipelineLayout = m_prefilterLayout;
  prefilterPipelineInfo.topology = EPrimitiveTopology::TRIANGLE_LIST;
  prefilterPipelineInfo.depthStencilState = dsState;
  prefilterPipelineInfo.renderPass = m_prefilterRP;

  m_prefilterPipeline =
      m_device->CreateGraphicsPipeline(prefilterPipelineInfo);

  /* BRDF pipeline */
  VertexInputBinding brdfBindingDesc(2);
  brdfBindingDesc.nBinding = 0;
  brdfBindingDesc.nStride = sizeof(ScreenQuadVertex);
  brdfBindingDesc.bPerInstance = false;

  Vector<VertexInputAttribute> brdfAttribs(2);
  brdfAttribs[0].nBinding = 0;
  brdfAttribs[0].nOffset = offsetof(ScreenQuadVertex, position);
  brdfAttribs[0].format = GPUFormat::RGB32_FLOAT;
  brdfAttribs[0].nLocation = 0;

  brdfAttribs[1].nBinding = 0;
  brdfAttribs[1].nOffset = offsetof(ScreenQuadVertex, texCoord);
  brdfAttribs[1].format = GPUFormat::RG32_FLOAT;
  brdfAttribs[1].nLocation = 1;

  Ref<Shader> brdfVS = Shader::CreateShared();
  Ref<Shader> brdfPS = Shader::CreateShared();

  brdfVS->LoadFromGLSL("shaders/BRDFIntegration.vert", EShaderStage::VERTEX);
  brdfPS->LoadFromGLSL("shaders/BRDFIntegration.frag", EShaderStage::FRAGMENT);

  PipelineLayoutCreateInfo brdfLayoutInfo = {};

  m_brdfLayout = m_device->CreatePipelineLayout(brdfLayoutInfo);

  GraphicsPipelineCreateInfo brdfPipelineInfo = {};
  brdfPipelineInfo.colorBlendState = blendState;
  brdfPipelineInfo.vertexBindings = {brdfBindingDesc};
  brdfPipelineInfo.vertexAttributes = brdfAttribs;
  brdfPipelineInfo.nSubpass = 0;
  brdfPipelineInfo.colorFormats = {BRDF_FORMAT};
  brdfPipelineInfo.rasterizationState = iblRaster;
  brdfPipelineInfo.multisampleState = iblMS;
  brdfPipelineInfo.shaders = {brdfVS, brdfPS};
  brdfPipelineInfo.pipelineLayout = m_brdfLayout;
  brdfPipelineInfo.topology = EPrimitiveTopology::TRIANGLE_LIST;
  brdfPipelineInfo.depthStencilState = dsState;
  brdfPipelineInfo.renderPass = m_brdfRP;

  m_brdfPipeline =
      m_device->CreateGraphicsPipeline(brdfPipelineInfo);
}

void IBLGenerator::CreateResources()
{
  const Vector<glm::vec3> vertices = {// Back face
                                      {-1.f, -1.f, -1.f},
                                      {1.f, -1.f, -1.f},
                                      {1.f, 1.f, -1.f},
                                      {-1.f, 1.f, -1.f},
                                      // Front face
                                      {-1.f, -1.f, 1.f},
                                      {1.f, -1.f, 1.f},
                                      {1.f, 1.f, 1.f},
                                      {-1.f, 1.f, 1.f},
                                      // Left face
                                      {-1.f, -1.f, -1.f},
                                      {-1.f, -1.f, 1.f},
                                      {-1.f, 1.f, 1.f},
                                      {-1.f, 1.f, -1.f},
                                      // Right face
                                      {1.f, -1.f, -1.f},
                                      {1.f, -1.f, 1.f},
                                      {1.f, 1.f, 1.f},
                                      {1.f, 1.f, -1.f},
                                      // Bottom face
                                      {-1.f, -1.f, -1.f},
                                      {1.f, -1.f, -1.f},
                                      {1.f, -1.f, 1.f},
                                      {-1.f, -1.f, 1.f},
                                      // Top Face
                                      {-1.f, 1.f, -1.f},
                                      {1.f, 1.f, -1.f},
                                      {1.f, 1.f, 1.f},
                                      {-1.f, 1.f, 1.f}};

  const Vector<uint16_t> indices = {
      0,  1,  2,  2,  3,  0,  // Back
      4,  5,  6,  6,  7,  4,  // Front
      8,  9,  10, 10, 11, 8,  // Left
      12, 13, 14, 14, 15, 12, // Right
      16, 17, 18, 18, 19, 16, // Bottom
      20, 21, 22, 22, 23, 20  // Top
  };

  BufferCreateInfo vboInfo = {};
  vboInfo.nSize = vertices.size() * sizeof(glm::vec3);
  vboInfo.type = EBufferType::VERTEX_BUFFER;
  vboInfo.pcData = vertices.data();
  vboInfo.sharingMode = ESharingMode::EXCLUSIVE;
  vboInfo.usage = EBufferUsage::VERTEX_BUFFER | EBufferUsage::TRANSFER_DST;

  BufferCreateInfo iboInfo = {};
  iboInfo.nSize = indices.size() * sizeof(uint16_t);
  iboInfo.type = EBufferType::INDEX_BUFFER;
  iboInfo.pcData = indices.data();
  iboInfo.sharingMode = ESharingMode::EXCLUSIVE;
  iboInfo.usage = EBufferUsage::INDEX_BUFFER | EBufferUsage::TRANSFER_DST;

  m_cubeVBO = m_device->CreateBuffer(vboInfo);
  m_cubeIBO = m_device->CreateBuffer(iboInfo);

  m_nIndexCount = indices.size();

  /* Create view projection ring buffer */
  const uint32_t nViewProjectionSize = sizeof(ViewProjection);

  RingBufferCreateInfo viewProjInfo = {};
  viewProjInfo.nAlignment = nViewProjectionSize;
  viewProjInfo.nFramesInFlight = m_nFramesInFlight;
  viewProjInfo.nBufferSize = nViewProjectionSize * 36 * m_nFramesInFlight;
  viewProjInfo.usage = EBufferUsage::UNIFORM_BUFFER;

  m_viewProjBuffer = m_device->CreateRingBuffer(viewProjInfo);

  TextureCreateInfo cubemapInfo = {};
  cubemapInfo.format = CUBEMAP_FORMAT;
  cubemapInfo.imageType = ETextureDimensions::TYPE_2D;
  cubemapInfo.extent.width = IRRADIANCE_SIZE;
  cubemapInfo.extent.height = IRRADIANCE_SIZE;
  cubemapInfo.extent.depth = 1;
  cubemapInfo.nMipLevels = 1;
  cubemapInfo.nArrayLayers = 6;
  cubemapInfo.flags = ETextureFlags::CUBE_COMPATIBLE;
  cubemapInfo.tiling = ETextureTiling::OPTIMAL;
  cubemapInfo.usage = ETextureUsage::COLOR_ATTACHMENT | ETextureUsage::SAMPLED;
  cubemapInfo.sharingMode = ESharingMode::EXCLUSIVE;
  cubemapInfo.initialLayout = ETextureLayout::UNDEFINED;
  cubemapInfo.samples = ESampleCount::SAMPLE_1;

  m_irradiance = m_device->CreateTexture(cubemapInfo);

  m_irradianceFBs.resize(6);
  m_irradianceFaceViews.resize(6);
  for (uint32_t nFace = 0; nFace < 6; nFace++)
  {
    ImageViewCreateInfo viewInfo = {};
    viewInfo.image = m_irradiance;
    viewInfo.viewType = EImageViewType::TYPE_2D;
    viewInfo.format = CUBEMAP_FORMAT;
    viewInfo.subresourceRange.aspectMask = EImageAspect::COLOR;
    viewInfo.subresourceRange.nBaseMipLevel = 0;
    viewInfo.subresourceRange.nLevelCount = 1;
    viewInfo.subresourceRange.nBaseArrayLayer = nFace;
    viewInfo.subresourceRange.nLayerCount = 1;

    m_irradianceFaceViews[nFace] =
        m_device->CreateImageView(viewInfo);

    FramebufferCreateInfo fbInfo = {};
    fbInfo.renderPass = m_irradianceRP;
    fbInfo.attachments = Vector{m_irradianceFaceViews[nFace]};
    fbInfo.nLayers = 1;
    fbInfo.nWidth = IRRADIANCE_SIZE;
    fbInfo.nHeight = IRRADIANCE_SIZE;

    m_irradianceFBs[nFace] = m_device->CreateFramebuffer(fbInfo);
  }

  /* Irradiance cubemap view (for sampling) */
  ImageViewCreateInfo cubemapViewInfo = {};
  cubemapViewInfo.format = CUBEMAP_FORMAT;
  cubemapViewInfo.image = m_irradiance;
  cubemapViewInfo.viewType = EImageViewType::TYPE_CUBE;
  cubemapViewInfo.subresourceRange.aspectMask = EImageAspect::COLOR;
  cubemapViewInfo.subresourceRange.nBaseArrayLayer = 0;
  cubemapViewInfo.subresourceRange.nLayerCount = 6;
  cubemapViewInfo.subresourceRange.nBaseMipLevel = 0;
  cubemapViewInfo.subresourceRange.nLevelCount = 1;

  m_irradianceView = m_device->CreateImageView(cubemapViewInfo);

  cubemapInfo.extent.width = PREFILTER_SIZE;
  cubemapInfo.extent.height = PREFILTER_SIZE;
  cubemapInfo.nMipLevels = MIP_LEVELS;

  m_prefilter = m_device->CreateTexture(cubemapInfo);

  m_prefilterFBs.resize(MIP_LEVELS);
  m_prefilterFaceViews.resize(MIP_LEVELS);
  for (uint32_t nMip = 0; nMip < MIP_LEVELS; nMip++)
  {
    const uint32_t nMipSize = PREFILTER_SIZE >> nMip;

    m_prefilterFBs[nMip].resize(6);
    m_prefilterFaceViews[nMip].resize(6);

    for (uint32_t nFace = 0; nFace < 6; nFace++)
    {
      ImageViewCreateInfo viewInfo = {};
      viewInfo.image = m_prefilter;
      viewInfo.viewType = EImageViewType::TYPE_2D;
      viewInfo.format = CUBEMAP_FORMAT;
      viewInfo.subresourceRange.aspectMask = EImageAspect::COLOR;
      viewInfo.subresourceRange.nBaseArrayLayer = nFace;
      viewInfo.subresourceRange.nLayerCount = 1;
      viewInfo.subresourceRange.nBaseMipLevel = nMip;
      viewInfo.subresourceRange.nLevelCount = 1;

      m_prefilterFaceViews[nMip][nFace] =
          m_device->CreateImageView(viewInfo);

      FramebufferCreateInfo fbInfo = {};
      fbInfo.renderPass = m_prefilterRP;
      fbInfo.nWidth = nMipSize;
      fbInfo.nHeight = nMipSize;
      fbInfo.attachments = Vector{m_prefilterFaceViews[nMip][nFace]};
      fbInfo.nLayers = 1;

      m_prefilterFBs[nMip][nFace] =
          m_device->CreateFramebuffer(fbInfo);
    }
  }

  /* Prefilter cubemap view (for sampling) */
  cubemapViewInfo.image = m_prefilter;
  cubemapViewInfo.subresourceRange.nLevelCount = MIP_LEVELS;

  m_prefilterView = m_device->CreateImageView(cubemapViewInfo);

  TextureCreateInfo brdfTexInfo = {};
  brdfTexInfo.format = BRDF_FORMAT;
  brdfTexInfo.imageType = ETextureDimensions::TYPE_2D;
  brdfTexInfo.samples = ESampleCount::SAMPLE_1;
  brdfTexInfo.nMipLevels = 1;
  brdfTexInfo.nArrayLayers = 1;
  brdfTexInfo.extent = {BRDF_SIZE, BRDF_SIZE, 1};
  brdfTexInfo.sharingMode = ESharingMode::EXCLUSIVE;
  brdfTexInfo.usage = ETextureUsage::COLOR_ATTACHMENT | ETextureUsage::SAMPLED;
  brdfTexInfo.initialLayout = ETextureLayout::UNDEFINED;
  brdfTexInfo.tiling = ETextureTiling::OPTIMAL;

  m_brdf = m_device->CreateTexture(brdfTexInfo);

  ImageViewCreateInfo brdfFaceViewInfo = {};
  brdfFaceViewInfo.format = BRDF_FORMAT;
  brdfFaceViewInfo.image = m_brdf;
  brdfFaceViewInfo.viewType = EImageViewType::TYPE_2D;
  brdfFaceViewInfo.subresourceRange.aspectMask = EImageAspect::COLOR;
  brdfFaceViewInfo.subresourceRange.nBaseArrayLayer = 0;
  brdfFaceViewInfo.subresourceRange.nLayerCount = 1;
  brdfFaceViewInfo.subresourceRange.nBaseMipLevel = 0;
  brdfFaceViewInfo.subresourceRange.nLevelCount = 1;

  m_brdfFaceView = m_device->CreateImageView(brdfFaceViewInfo);

  FramebufferCreateInfo brdfFBInfo = {};
  brdfFBInfo.nWidth = BRDF_SIZE;
  brdfFBInfo.nHeight = BRDF_SIZE;
  brdfFBInfo.renderPass = m_brdfRP;
  brdfFBInfo.nLayers = 1;
  brdfFBInfo.attachments = Vector{m_brdfFaceView};

  m_brdfFB = m_device->CreateFramebuffer(brdfFBInfo);

  /* BRDF sampling view */
  ImageViewCreateInfo brdfViewInfo = {};
  brdfViewInfo.format = BRDF_FORMAT;
  brdfViewInfo.image = m_brdf;
  brdfViewInfo.viewType = EImageViewType::TYPE_2D;
  brdfViewInfo.subresourceRange.aspectMask = EImageAspect::COLOR;
  brdfViewInfo.subresourceRange.nBaseArrayLayer = 0;
  brdfViewInfo.subresourceRange.nLayerCount = 1;
  brdfViewInfo.subresourceRange.nBaseMipLevel = 0;
  brdfViewInfo.subresourceRange.nLevelCount = 1;

  m_brdfView = m_device->CreateImageView(brdfViewInfo);
}