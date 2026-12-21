#include "Core/Renderer/Vulkan/VulkanRingBuffer.h"

EBufferType ConvertUsageToType(EBufferUsage usage)
{
  if ((usage & EBufferUsage::VERTEX_BUFFER) != static_cast<EBufferUsage>(0))
    return EBufferType::VERTEX_BUFFER;

  if ((usage & EBufferUsage::INDEX_BUFFER) != static_cast<EBufferUsage>(0))
    return EBufferType::INDEX_BUFFER;

  if ((usage & EBufferUsage::UNIFORM_BUFFER) != static_cast<EBufferUsage>(0))
    return EBufferType::UNIFORM_BUFFER;

  if ((usage & EBufferUsage::STORAGE_BUFFER) != static_cast<EBufferUsage>(0))
    return EBufferType::STORAGE_BUFFER;

  if (((usage & EBufferUsage::TRANSFER_SRC) != static_cast<EBufferUsage>(0)) ||
      ((usage & EBufferUsage::TRANSFER_DST) != static_cast<EBufferUsage>(0)))
    return EBufferType::STAGING_BUFFER;

  return EBufferType::UNKNOWN_BUFFER;
}

VulkanRingBuffer::VulkanRingBuffer(Ref<VulkanDevice> device)
    : m_device(device), m_nOffset(0)
{
}

VulkanRingBuffer::~VulkanRingBuffer()
{
  m_buffer->Unmap();
  pMap = nullptr;
}

/**
 * Creates a ring buffer
 *
 * @param createInfo Ring Buffer create info
 */
void VulkanRingBuffer::Create(const RingBufferCreateInfo &createInfo,
                              bool persistentlyMapped)
{
  m_usage = createInfo.usage;
  m_nFramesInFlight = createInfo.nFramesInFlight;

  const VkPhysicalDeviceProperties devProps =
      m_device->GetPhysicalDeviceProperties();
  uint32_t nMinAlignment = createInfo.nAlignment;

  /* Different alignment depending on the buffer type */
  switch (m_usage)
  {
  case EBufferUsage::UNIFORM_BUFFER:
    nMinAlignment = std::max(static_cast<VkDeviceSize>(createInfo.nAlignment),
                             devProps.limits.minUniformBufferOffsetAlignment);
    break;
  case EBufferUsage::STORAGE_BUFFER:
    nMinAlignment = std::max(static_cast<VkDeviceSize>(createInfo.nAlignment),
                             devProps.limits.minStorageBufferOffsetAlignment);
    break;
  case EBufferUsage::VERTEX_BUFFER:
  case EBufferUsage::INDEX_BUFFER:
    nMinAlignment = createInfo.nAlignment;
    break;
  default:
    nMinAlignment = createInfo.nAlignment;
    break;
  }

  /* Calculate the alignment and per frame size */
  m_nAlignment = std::max(createInfo.nAlignment, nMinAlignment);
  m_nPerFrameSize = Align(
      createInfo.nBufferSize / createInfo.nFramesInFlight, m_nAlignment);

  m_nBufferSize = m_nPerFrameSize * m_nFramesInFlight;

  const uint32_t nFixedSize = m_nBufferSize;

  /* Buffer creation */
  BufferCreateInfo bufferInfo = {};
  bufferInfo.nSize = nFixedSize;
  bufferInfo.usage = createInfo.usage;
  bufferInfo.sharingMode = ESharingMode::EXCLUSIVE;
  bufferInfo.type = ConvertUsageToType(createInfo.usage);

  m_buffer = m_device->CreateBuffer(bufferInfo);

  /* Map the memory persistently */
  if (persistentlyMapped)
    pMap = m_buffer->Map();

  String bufferTypeName = "UNKNOWN";
  switch (m_usage)
  {
  case EBufferUsage::UNIFORM_BUFFER:
    bufferTypeName = "CONSTANT";
    break;
  case EBufferUsage::VERTEX_BUFFER:
    bufferTypeName = "VERTEX";
    break;
  case EBufferUsage::INDEX_BUFFER:
    bufferTypeName = "INDEX";
    break;
  case EBufferUsage::STORAGE_BUFFER:
    bufferTypeName = "STORAGE";
    break;
  }

  Logger::Debug("VulkanRingBuffeer::Init: {0} Ring buffer initialized",
                bufferTypeName);
  Logger::Debug("  - Total size: {0} KB", nFixedSize / 1024);
  Logger::Debug("  - Per-frame size: {0} KB", m_nPerFrameSize / 1024);
  Logger::Debug("  - Alignment: {0} bytes", m_nAlignment);
  Logger::Debug("  - Frames in flight: {0}", m_nFramesInFlight);
}

/* Allocates a chunk of memory from the ring buffer with proper alignments */
void *VulkanRingBuffer::Allocate(uint32_t nDataSize, uint32_t &outOffset)
{
  /* Convert our data size to a size aligned with VulkanRingBuffer::m_nAlignment
   */
  const uint32_t nAlignedSize = Align(nDataSize, m_nAlignment);

  /* Calculate actual block limit */
  const uint32_t nFrameBaseOffset =
      (m_nOffset / m_nPerFrameSize) * m_nPerFrameSize;
  const uint32_t nFrameEnd = nFrameBaseOffset + m_nPerFrameSize;

  if (m_nOffset + nAlignedSize > nFrameEnd)
  {
    spdlog::warn("VulkanRingBuffer::Allocate: Overflow inside frame region, "
                 "wrapping to frame base");
    m_nOffset = nFrameBaseOffset;
  }

  outOffset = m_nOffset;
  void *pPtr = static_cast<uint8_t *>(pMap) + m_nOffset;
  m_nOffset += nAlignedSize;

  return pPtr;
}

uint32_t VulkanRingBuffer::Align(uint32_t nValue, uint32_t nAlignment)
{
  return (nValue + nAlignment - 1) & ~(nAlignment - 1);
}

void VulkanRingBuffer::Reset(uint32_t nImageIndex)
{
  m_nOffset =
      Align(m_nPerFrameSize * nImageIndex, m_nAlignment);
}