#include "Core/Renderer/Rendering/Passes/GBufferPass.h"
#include "Core/Renderer/Rendering/RenderGraph.h"
#include "Core/Renderer/Rendering/RenderGraphContext.h"
#include "Core/Renderer/Shader.h"

/**
 * G-Buffer pass initialization
 * @param device Logical device
 */
void GBufferPass::Init(Ref<Device> device)
{
  m_device = device;
  m_gbuffer.SetSamples(m_sampleCount);
  m_gbuffer.Init(device, 1,
                       1); // Start with dummy size, will resize later
}

/**
 * Resizes G-Buffer
 *
 * @param nWidth Width
 * @param nHeight Height
 */
void GBufferPass::Resize(uint32_t nWidth, uint32_t nHeight)
{
  SetDimensions(nWidth, nHeight);
  m_gbuffer.Resize(nWidth, nHeight);
}

/**
 * Imports G-Buffer resources to the graph
 *
 * @param graph Render graph
 */
void GBufferPass::ImportResources(RenderGraph &graph)
{
  m_output.albedo = graph.ImportTexture(m_gbuffer.GetAlbedo(),
                                              m_gbuffer.GetAlbedoView());
  m_output.normal = graph.ImportTexture(m_gbuffer.GetNormal(),
                                              m_gbuffer.GetNormalView());
  m_output.orm = graph.ImportTexture(m_gbuffer.GetORM(),
                                           m_gbuffer.GetORMView());
  m_output.emissive = graph.ImportTexture(
      m_gbuffer.GetEmissive(), m_gbuffer.GetEmissiveView());
  m_output.bentNormal = graph.ImportTexture(
      m_gbuffer.GetBentNormal(), m_gbuffer.GetBentNormalView());
  m_output.depth = graph.ImportTexture(m_gbuffer.GetDepth(),
                                             m_gbuffer.GetDepthView());
}

/**
 * Setup the node
 *
 * @param builder Render graph builder
 */
void GBufferPass::SetupNode(RenderGraphBuilder &builder)
{
  /* Use imported textures */
  builder.UseColorOutput(m_output.albedo, EImageLayout::SHADER_READ_ONLY);
  builder.UseColorOutput(m_output.normal, EImageLayout::SHADER_READ_ONLY);
  builder.UseColorOutput(m_output.orm, EImageLayout::SHADER_READ_ONLY);
  builder.UseColorOutput(m_output.emissive,
                         EImageLayout::SHADER_READ_ONLY);
  builder.UseDepthOutput(m_output.depth, EImageLayout::SHADER_READ_ONLY);

  builder.SetDimensions(m_nWidth, m_nHeight);
}

/**
 * Executes the G-Buffer pass
 */
void GBufferPass::Execute(Ref<GraphicsContext> context,
                          RenderGraphContext &graphCtx, uint32_t nFrameIndex)
{
  context->BindPipeline(m_pipeline);

  const Viewport vp{0.f,
                    0.f,
                    static_cast<float>(m_nWidth),
                    static_cast<float>(m_nHeight),
                    0.f,
                    1.f};
  context->SetViewport(vp);
  context->SetScissor({{0, 0}, {m_nWidth, m_nHeight}});

  context->BindDescriptorSets(0, {m_sceneSet, m_bindlessSet});

  uint32_t nCurrentOffset = 0;

  struct
  {
    uint32_t nWvpAlignment;
    uint32_t nMaterialAlignment;
  } pcData;

  pcData.nWvpAlignment = m_nWvpAlignment;
  pcData.nMaterialAlignment = m_nMaterialAlignment;

  context->PushConstants(m_pipelineLayout, EShaderStage::VERTEX, 0,
                         sizeof(pcData), &pcData);

  for (uint32_t i = 0; i < m_nBlockCount; i++)
  {
    Ref<GPUBuffer> VBO = m_blocks[i].vertexBuffer;
    Ref<GPUBuffer> IBO = m_blocks[i].indexBuffer;

    context->BindVertexBuffers({VBO});
    context->BindIndexBuffer(IBO, EIndexType::UINT32);

    context->DrawIndexedIndirect(
        m_indirectBuffer->GetBuffer(), nCurrentOffset,
        m_countBuffer, i * sizeof(uint32_t), m_nMaxBatchesPerBlock,
        sizeof(DrawIndexedIndirectCommand));

    nCurrentOffset +=
        m_nMaxBatchesPerBlock * sizeof(DrawIndexedIndirectCommand);
  }
}

/**
 * Sets Scene data
 *
 * @param sceneSet Scene Descriptor set
 * @param sceneSetLayout Scene descriptor set layout
 * @param bindlessSet Bindless descriptor set
 * @param bindlessSetLayout Bindless descriptor set layout
 * @param vertexBuffer Scene vertex buffer
 * @param indexBuffer Scene index buffer
 * @param nIndexCount Scene index count
 */
void GBufferPass::SetSceneData(
    Ref<DescriptorSet> sceneSet, Ref<DescriptorSetLayout> sceneSetLayout,
    Ref<DescriptorSet> bindlessSet, Ref<DescriptorSetLayout> bindlessSetLayout,
    const Vector<MegaBuffer::Block> &blocks, uint32_t nBlockCount,
    Ref<GPUBuffer> countBuffer, Ref<GPURingBuffer> indirectBuffer,
    uint32_t nIndirectOffset, uint32_t nTotalBatches,
    uint32_t nMaxBatchesPerBlock, uint32_t nWvpAlignment,
    uint32_t nMaterialAlignment)
{
  m_sceneSet = sceneSet;
  m_sceneSetLayout = sceneSetLayout;

  m_bindlessSet = bindlessSet;
  m_bindlessSetLayout = bindlessSetLayout;

  m_blocks = blocks;
  m_nBlockCount = nBlockCount;

  m_countBuffer = countBuffer;
  m_indirectBuffer = indirectBuffer;

  m_nIndirectOffset = nIndirectOffset;

  m_nTotalBatches = nTotalBatches;

  m_nMaxBatchesPerBlock = nMaxBatchesPerBlock;

  m_nWvpAlignment = nWvpAlignment;
  m_nMaterialAlignment = nMaterialAlignment;

  if (m_device && !m_pipeline)
  {
    CreatePipeline();
  }
}

void GBufferPass::CreatePipeline()
{
  PipelineLayoutCreateInfo plInfo = {};
  plInfo.setLayouts = {m_sceneSetLayout, m_bindlessSetLayout};
  plInfo.pushConstantRanges = {
      {EShaderStage::VERTEX, 0, 2 * sizeof(uint32_t)} // wvpAlignment
  };

  m_pipelineLayout = m_device->CreatePipelineLayout(plInfo);

  /* Compile shaders (GLSL) */
  Ref<Shader> vertexShader = Shader::CreateShared();
  vertexShader->LoadFromGLSL("shaders/GBufferPass.vert", EShaderStage::VERTEX);

  Ref<Shader> pixelShader = Shader::CreateShared();
  pixelShader->LoadFromGLSL("shaders/GBufferPass.frag", EShaderStage::FRAGMENT);

  /* Create graphics pipeline */
  GraphicsPipelineCreateInfo pipelineInfo = {};
  pipelineInfo.shaders = {vertexShader, pixelShader};

  /* Vertex bindings */
  pipelineInfo.vertexBindings = {
      {0, sizeof(Vertex), false} // Per vertex
  };

  pipelineInfo.vertexAttributes = {
      {0, 0, GPUFormat::RGB32_FLOAT, offsetof(Vertex, position)},
      {1, 0, GPUFormat::RGB32_FLOAT, offsetof(Vertex, normal)},
      {2, 0, GPUFormat::RGB32_FLOAT, offsetof(Vertex, texCoord)}};

  /* Multisampling */
  switch (m_sampleCount)
  {
  case ESampleCount::SAMPLE_1:
    pipelineInfo.multisampleState.nSampleCount = 1;
    break;
  case ESampleCount::SAMPLE_2:
    pipelineInfo.multisampleState.nSampleCount = 2;
    break;
  case ESampleCount::SAMPLE_4:
    pipelineInfo.multisampleState.nSampleCount = 4;
    break;
  case ESampleCount::SAMPLE_8:
    pipelineInfo.multisampleState.nSampleCount = 8;
    break;
  default:
    pipelineInfo.multisampleState.nSampleCount = 1;
    break;
  }

  /* Rasterization */
  pipelineInfo.rasterizationState.cullMode = ECullMode::BACK;
  pipelineInfo.rasterizationState.frontFace = EFrontFace::CLOCKWISE;

  /* Depth */
  pipelineInfo.depthStencilState.bDepthTestEnable = true;
  pipelineInfo.depthStencilState.bDepthWriteEnable = true;
  pipelineInfo.depthStencilState.depthCompareOp = ECompareOp::LESS;

  /* Color blend (5 attachments, no blending) */
  ColorBlendAttachment colorBlend = {};
  colorBlend.bBlendEnable = false;
  colorBlend.bWriteR = colorBlend.bWriteG = colorBlend.bWriteB =
      colorBlend.bWriteA = true;

  Vector<ColorBlendAttachment> colorBlendAttachments = {colorBlend, colorBlend,
                                                        colorBlend, colorBlend};

  ColorBlendState colorBlendState = {};
  colorBlendState.attachments = colorBlendAttachments;

  pipelineInfo.colorBlendState = colorBlendState;

  /* Create a compatible render pass */
  /* TODO: Use dynamic rendering */
  RenderPassCreateInfo rpInfo = {};
  rpInfo.dependencies = GetDefaultSubpassDependencies(true);

  /* Attachment 0: Base color - RGBA16_FLOAT */
  AttachmentDescription colorAttachment = {};
  colorAttachment.format = GBufferLayout::ALBEDO;
  colorAttachment.sampleCount = m_sampleCount;
  colorAttachment.initialLayout = EImageLayout::UNDEFINED;
  colorAttachment.finalLayout = EImageLayout::SHADER_READ_ONLY;
  colorAttachment.loadOp = EAttachmentLoadOp::CLEAR;
  colorAttachment.storeOp = EAttachmentStoreOp::STORE;
  colorAttachment.stencilLoadOp = EAttachmentLoadOp::DONT_CARE;
  colorAttachment.stencilStoreOp = EAttachmentStoreOp::DONT_CARE;

  /* Attachment 1: Normal - RGBA16_FLOAT */
  AttachmentDescription normalAttachment = {};
  normalAttachment.format = GBufferLayout::NORMAL;
  normalAttachment.sampleCount = m_sampleCount;
  normalAttachment.initialLayout = EImageLayout::UNDEFINED;
  normalAttachment.finalLayout = EImageLayout::SHADER_READ_ONLY;
  normalAttachment.loadOp = EAttachmentLoadOp::CLEAR;
  normalAttachment.storeOp = EAttachmentStoreOp::STORE;
  normalAttachment.stencilLoadOp = EAttachmentLoadOp::DONT_CARE;
  normalAttachment.stencilStoreOp = EAttachmentStoreOp::DONT_CARE;

  /* Attachment 2: ORM - RGBA16_FLOAT */
  AttachmentDescription ormAttachment = {};
  ormAttachment.format = GBufferLayout::ORM;
  ormAttachment.sampleCount = m_sampleCount;
  ormAttachment.initialLayout = EImageLayout::UNDEFINED;
  ormAttachment.finalLayout = EImageLayout::SHADER_READ_ONLY;
  ormAttachment.loadOp = EAttachmentLoadOp::CLEAR;
  ormAttachment.storeOp = EAttachmentStoreOp::STORE;
  ormAttachment.stencilLoadOp = EAttachmentLoadOp::DONT_CARE;
  ormAttachment.stencilStoreOp = EAttachmentStoreOp::DONT_CARE;

  /* Attachment 3: Emissive - RGBA16_FLOAT */
  AttachmentDescription emissiveAttachment = {};
  emissiveAttachment.format = GBufferLayout::EMISSIVE;
  emissiveAttachment.sampleCount = m_sampleCount;
  emissiveAttachment.initialLayout = EImageLayout::UNDEFINED;
  emissiveAttachment.finalLayout = EImageLayout::SHADER_READ_ONLY;
  emissiveAttachment.loadOp = EAttachmentLoadOp::CLEAR;
  emissiveAttachment.storeOp = EAttachmentStoreOp::STORE;
  emissiveAttachment.stencilLoadOp = EAttachmentLoadOp::DONT_CARE;
  emissiveAttachment.stencilStoreOp = EAttachmentStoreOp::DONT_CARE;

  /* Attachment 4: Depth */
  AttachmentDescription depthAttachment = {};
  depthAttachment.format = GBufferLayout::DEPTH;
  depthAttachment.sampleCount = m_sampleCount;
  depthAttachment.initialLayout = EImageLayout::UNDEFINED;
  depthAttachment.finalLayout = EImageLayout::SHADER_READ_ONLY;
  depthAttachment.loadOp = EAttachmentLoadOp::CLEAR;
  depthAttachment.storeOp = EAttachmentStoreOp::STORE;
  depthAttachment.stencilLoadOp = EAttachmentLoadOp::DONT_CARE;
  depthAttachment.stencilStoreOp = EAttachmentStoreOp::DONT_CARE;

  Vector<AttachmentDescription> attachments = {
      colorAttachment, normalAttachment, ormAttachment, emissiveAttachment,
      depthAttachment};

  rpInfo.attachments = attachments;

  SubpassDescription subpass = {};
  subpass.colorAttachments = {
      {0, EImageLayout::COLOR_ATTACHMENT},
      {1, EImageLayout::COLOR_ATTACHMENT},
      {2, EImageLayout::COLOR_ATTACHMENT},
      {3, EImageLayout::COLOR_ATTACHMENT},
  };
  subpass.bHasDepthStencil = true;
  subpass.depthStencilAttachment = {4, EImageLayout::DEPTH_STENCIL_ATTACHMENT};
  rpInfo.subpasses = {subpass};

  m_compatRenderPass = m_device->CreateRenderPass(rpInfo);

  /* Set color formats for Dynamic rendering */
  pipelineInfo.colorFormats = {GBufferLayout::ALBEDO, GBufferLayout::NORMAL,
                               GBufferLayout::ORM, GBufferLayout::EMISSIVE};

  pipelineInfo.depthFormat = GBufferLayout::DEPTH;
  pipelineInfo.renderPass = m_compatRenderPass;
  pipelineInfo.pipelineLayout = m_pipelineLayout;
  pipelineInfo.nSubpass = 0;

  m_pipeline = m_device->CreateGraphicsPipeline(pipelineInfo);
}