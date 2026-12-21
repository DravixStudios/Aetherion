#include "Core/Renderer/Rendering/SunExtraction.h"

/**
 * Sun extraction initialization
 *
 * @param device Logical device
 * @param skybox Skybox image
 * @param skyboxView Skybox image view
 * @param cubeSampler Cubemap sampler
 */
void SunExtraction::Init(Ref<Device> device, Ref<GPUTexture> skybox,
                         Ref<ImageView> skyboxView, Ref<Sampler> cubeSampler)
{
  m_device = device;
  m_skybox = skybox;
  m_skyboxView = skyboxView;
  m_sampler = cubeSampler;

  /* Create sun result buffer */
  BufferCreateInfo bufferInfo = {};
  bufferInfo.nSize = sizeof(glm::vec4);
  bufferInfo.sharingMode = ESharingMode::EXCLUSIVE;
  bufferInfo.type = EBufferType::STORAGE_BUFFER;
  bufferInfo.usage = EBufferUsage::STORAGE_BUFFER;

  m_sunResultBuff = m_device->CreateBuffer(bufferInfo);

  CreateDescriptors();
  CreatePipeline();
}

/**
 * Extract sun position and
 * stores it into a buffer
 */
void SunExtraction::Extract(Ref<GraphicsContext> context)
{
  context->BindPipeline(m_pipeline);

  context->BindDescriptorSets(0, {m_descriptorSet});
  context->Dispatch(1, 1, 1);
}

/**
 * Reads the sun result buffer
 * and converts it into a glm::vec4
 *
 * @returns Sun result vector
 */
glm::vec4 SunExtraction::ReadSunResult()
{
  if (!m_bBufferRead)
  {

    m_bBufferRead = true;
  }
  void *pMap = m_sunResultBuff->Map();
  const glm::vec4 sunResult = *static_cast<glm::vec4 *>(pMap);
  m_sunResultBuff->Unmap();

  if (glm::length(glm::vec3(sunResult)) > 0.001f)
  {
    m_sunResult = sunResult;
  }

  return m_sunResult;
}

/**
 * Creates sun extraction descriptors
 */
void SunExtraction::CreateDescriptors()
{
  /* Create descriptor set layout */
  DescriptorSetLayoutBinding skyboxBinding = {};
  skyboxBinding.nBinding = 0;
  skyboxBinding.descriptorType = EDescriptorType::COMBINED_IMAGE_SAMPLER;
  skyboxBinding.nDescriptorCount = 1;
  skyboxBinding.stageFlags = EShaderStage::COMPUTE;

  DescriptorSetLayoutBinding sunBinding = {};
  sunBinding.nBinding = 1;
  sunBinding.descriptorType = EDescriptorType::STORAGE_BUFFER;
  sunBinding.nDescriptorCount = 1;
  sunBinding.stageFlags = EShaderStage::COMPUTE;

  DescriptorSetLayoutCreateInfo layoutInfo = {};
  layoutInfo.bindings = Vector{skyboxBinding, sunBinding};

  m_setLayout = m_device->CreateDescriptorSetLayout(layoutInfo);

  /* Create descriptor pool */
  DescriptorPoolSize samplerPoolSize = {};
  samplerPoolSize.nDescriptorCount = 1;
  samplerPoolSize.type = EDescriptorType::COMBINED_IMAGE_SAMPLER;

  DescriptorPoolSize bufferPoolSize = {};
  bufferPoolSize.nDescriptorCount = 1;
  bufferPoolSize.type = EDescriptorType::STORAGE_BUFFER;

  DescriptorPoolCreateInfo poolInfo = {};
  poolInfo.nMaxSets = 1;
  poolInfo.poolSizes = Vector{samplerPoolSize, bufferPoolSize};

  m_pool = m_device->CreateDescriptorPool(poolInfo);

  /* Allocate descriptor set */
  m_descriptorSet =
      m_device->CreateDescriptorSet(m_pool, m_setLayout);

  /* Write descriptor set */
  DescriptorImageInfo samplerInfo = {};
  samplerInfo.texture = m_skybox;
  samplerInfo.imageView = m_skyboxView;
  samplerInfo.sampler = m_sampler;

  DescriptorBufferInfo bufferInfo = {};
  bufferInfo.buffer = m_sunResultBuff;
  bufferInfo.nOffset = 0;
  bufferInfo.nRange = 0;

  m_descriptorSet->WriteTexture(0, 0, samplerInfo);
  m_descriptorSet->WriteBuffer(1, 0, bufferInfo);

  m_descriptorSet->UpdateWrites();
}

/**
 * Creates sun extraction compute pipeline
 */
void SunExtraction::CreatePipeline()
{
  Ref<Shader> shader = Shader::CreateShared();
  shader->LoadFromGLSL("shaders/SunExtraction.comp", EShaderStage::COMPUTE);

  ComputePipelineCreateInfo pipelineInfo = {};
  pipelineInfo.shader = shader;
  pipelineInfo.descriptorSetLayouts = Vector{m_setLayout};

  m_pipeline = m_device->CreateComputePipeline(pipelineInfo);
  m_pipelineLayout = m_pipeline->GetLayout();
}
