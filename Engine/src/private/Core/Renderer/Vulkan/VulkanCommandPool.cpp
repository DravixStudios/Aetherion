#include "Core/Renderer/Vulkan/VulkanCommandPool.h"
#include "Core/Renderer/Vulkan/VulkanDevice.h"

VulkanCommandPool::VulkanCommandPool(Ref<VulkanDevice> device)
    : m_device(device), m_pool(VK_NULL_HANDLE)
{
}

VulkanCommandPool::~VulkanCommandPool()
{
  if (m_pool != VK_NULL_HANDLE)
  {
    vkDestroyCommandPool(m_device->GetVkDevice(), m_pool, nullptr);
  }
}

/**
 * Creates a Vulkan command pool
 *
 * @param createInfo Command pool create info
 */
void VulkanCommandPool::Create(const CommandPoolCreateInfo &createInfo)
{
  VkCommandPoolCreateInfo poolInfo = {};
  poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
  poolInfo.queueFamilyIndex = createInfo.nQueueFamilyIndex;
  poolInfo.flags = ConvertCommandPoolFlags(createInfo.flags);

  VK_CHECK(vkCreateCommandPool(m_device->GetVkDevice(), &poolInfo,
                               nullptr, &m_pool),
           "Failed creating command pool");
}

/**
 * Allocates a Vulkan command buffer from the current pool
 *
 * @return A command buffer
 */
Ref<CommandBuffer> VulkanCommandPool::AllocateCommandBuffer()
{
  VkCommandBuffer vkCommandBuff = nullptr;

  VkCommandBufferAllocateInfo allocInfo = {};
  allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
  allocInfo.commandPool = m_pool;
  allocInfo.commandBufferCount = 1;
  allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;

  VK_CHECK(vkAllocateCommandBuffers(m_device->GetVkDevice(), &allocInfo,
                                    &vkCommandBuff),
           "Failed allocating command buffer");

  Ref<VulkanCommandBuffer> commandBuff =
      VulkanCommandBuffer::CreateShared(m_device, vkCommandBuff);
  return commandBuff.As<CommandBuffer>();
}

/**
 * Allocates many Vulkan command buffers from the current pool
 *
 * @param nCount Command buffer count
 *
 * @returns A vector of Vulkan command buffers
 */
Vector<Ref<CommandBuffer>>
VulkanCommandPool::AllocateCommandBuffers(uint32_t nCount)
{
  Vector<VkCommandBuffer> vkCommandBuffers;
  vkCommandBuffers.resize(nCount);

  VkCommandBufferAllocateInfo allocInfo = {};
  allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
  allocInfo.commandPool = m_pool;
  allocInfo.commandBufferCount = nCount;
  allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;

  VK_CHECK(vkAllocateCommandBuffers(m_device->GetVkDevice(), &allocInfo,
                                    vkCommandBuffers.data()),
           "Failed allocating command buffers");

  Vector<Ref<CommandBuffer>> commandBuffers;
  commandBuffers.resize(nCount);

  for (uint32_t i = 0; i < nCount; i++)
  {
    VkCommandBuffer vkCommandBuffer = vkCommandBuffers[i];

    Ref<VulkanCommandBuffer> commandBuffer =
        VulkanCommandBuffer::CreateShared(m_device, vkCommandBuffer);

    commandBuffers[i] = commandBuffer.As<CommandBuffer>();
  }

  return commandBuffers;
}

/**
 * Frees a command buffer
 *
 * @param commandBuffer Command buffer to free
 */
void VulkanCommandPool::FreeCommandBuffer(Ref<CommandBuffer> commandBuffer)
{
  VkCommandBuffer vkCommandBuffer =
      commandBuffer.As<VulkanCommandBuffer>()->GetVkCommandBuffer();

  vkFreeCommandBuffers(m_device->GetVkDevice(), m_pool, 1,
                       &vkCommandBuffer);
}

void VulkanCommandPool::FreeCommandBuffers(
    const Vector<Ref<CommandBuffer>> &commandBuffers)
{
  const uint32_t nCommandBuffCount =
      static_cast<uint32_t>(commandBuffers.size());

  Vector<VkCommandBuffer> vkCommandBuffers;
  vkCommandBuffers.resize(nCommandBuffCount);

  for (uint32_t i = 0; i < nCommandBuffCount; i++)
  {
    const VkCommandBuffer vkCommandBuffer =
        commandBuffers[i].As<VulkanCommandBuffer>()->GetVkCommandBuffer();
    vkCommandBuffers[i] = vkCommandBuffer;
  }

  vkFreeCommandBuffers(m_device->GetVkDevice(), m_pool,
                       nCommandBuffCount, vkCommandBuffers.data());
}

/**
 * Resets the Vulkan command pool freeing all the command buffers
 *
 * @param bReleaseResources If true, release the resources
 */
void VulkanCommandPool::Reset(bool bReleaseResources)
{
  VkCommandPoolResetFlags resetFlags = 0;

  if (bReleaseResources)
  {
    resetFlags |= VK_COMMAND_POOL_RESET_RELEASE_RESOURCES_BIT;
  }

  VK_CHECK(vkResetCommandPool(m_device->GetVkDevice(), m_pool,
                              resetFlags),
           "Failed to reset a command pool");
}

/**
 * (ECommandPoolFlags -> VkCommandPoolCreateFlags)
 *
 * @param flags Command pool flags (ECommandPoolFlags)
 */
VkCommandPoolCreateFlags
VulkanCommandPool::ConvertCommandPoolFlags(ECommandPoolFlags flags)
{
  VkCommandPoolCreateFlags vkFlags = 0;
  if ((flags & ECommandPoolFlags::TRANSIENT) != ECommandPoolFlags::NONE)
  {
    vkFlags |= VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
  }

  if ((flags & ECommandPoolFlags::RESET_COMMAND_BUFFER) !=
      ECommandPoolFlags::NONE)
  {
    vkFlags |= VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
  }

  return vkFlags;
}