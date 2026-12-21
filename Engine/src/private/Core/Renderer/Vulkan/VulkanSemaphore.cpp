#include "Core/Renderer/Vulkan/VulkanSemaphore.h"

VulkanSemaphore::VulkanSemaphore(Ref<VulkanDevice> device)
    : m_device(device), m_semaphore(VK_NULL_HANDLE)
{
}

VulkanSemaphore::~VulkanSemaphore()
{
  const VkDevice vkDevice = m_device.As<VulkanDevice>()->GetVkDevice();

  if (m_semaphore != VK_NULL_HANDLE)
  {
    vkDestroySemaphore(vkDevice, m_semaphore, nullptr);
  }
}

/**
 * Creates Vulkan a semaphore
 */
void VulkanSemaphore::Create()
{
  const VkDevice vkDevice = m_device.As<VulkanDevice>()->GetVkDevice();

  VkSemaphoreCreateInfo semaphoreInfo = {};
  semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

  VK_CHECK(
      vkCreateSemaphore(vkDevice, &semaphoreInfo, nullptr, &m_semaphore),
      "Failed to create semaphore");
}