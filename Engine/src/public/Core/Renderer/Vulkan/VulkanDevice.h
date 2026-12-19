#pragma once
#include <mutex>
#include <optional>
#include <set>

#include "Core/Logger.h"
#include "Utils.h"

#include "Core/Renderer/Device.h"

#include "Core/Renderer/Vulkan/VulkanCommandBuffer.h"
#include "Core/Renderer/Vulkan/VulkanCommandPool.h"
#include "Core/Renderer/Vulkan/VulkanDescriptorSet.h"
#include "Core/Renderer/Vulkan/VulkanDescriptorSetLayout.h"
#include "Core/Renderer/Vulkan/VulkanFence.h"
#include "Core/Renderer/Vulkan/VulkanFramebuffer.h"
#include "Core/Renderer/Vulkan/VulkanGraphicsContext.h"
#include "Core/Renderer/Vulkan/VulkanImGuiImpl.h"
#include "Core/Renderer/Vulkan/VulkanPipelineLayout.h"
#include "Core/Renderer/Vulkan/VulkanRenderer.h"
#include "Core/Renderer/Vulkan/VulkanRingBuffer.h"
#include "Core/Renderer/Vulkan/VulkanSampler.h"
#include "Core/Renderer/Vulkan/VulkanSemaphore.h"
#include "Core/Renderer/Vulkan/VulkanSwapchain.h"

#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>

class VulkanDevice : public Device
{
public:
  using Ptr = Ref<VulkanDevice>;

  explicit VulkanDevice(VkPhysicalDevice physicalDevice, VkInstance instance,
                        VkSurfaceKHR surface = VK_NULL_HANDLE);
  ~VulkanDevice() override;

  void Create(const DeviceCreateInfo &createInfo) override;
  void WaitIdle() override;
  void WaitForFence(Ref<Fence> fence) override;

  Ref<CommandPool>
  CreateCommandPool(const CommandPoolCreateInfo &createInfo,
                    EQueueType queueType = EQueueType::GRAPHICS) override;

  Ref<GraphicsContext> CreateContext(Ref<CommandPool> &commandPool) override;

  Ref<PipelineLayout>
  CreatePipelineLayout(const PipelineLayoutCreateInfo &createInfo) override;

  Ref<Pipeline>
  CreateGraphicsPipeline(const GraphicsPipelineCreateInfo &createInfo) override;
  Ref<Pipeline>
  CreateComputePipeline(const ComputePipelineCreateInfo &createInfo) override;

  Ref<CommandBuffer> BeginSingleTimeCommandBuffer() override;
  void EndSingleTimeCommandBuffer(Ref<CommandBuffer> commandBuffer) override;

  VkFormat FindSupportedFormat(const Vector<VkFormat> &candidates,
                               VkImageTiling tiling,
                               VkFormatFeatureFlags flags);

  void GetLimits(uint32_t &nMaxUniformBufferRange,
                 uint32_t &nMaxStorageBufferRange,
                 uint32_t &nMaxPushConstantSize,
                 uint32_t &nMaxBoundDescriptorSets) const override;

  const char *GetDeviceName() const override;

  bool HasStencilComponent(GPUFormat format) override;
  void TransitionLayout(Ref<GPUTexture> image, GPUFormat format,
                        EImageLayout oldLayout, EImageLayout newLayout,
                        uint32_t nLayerCount = 1, uint32_t nBaseMipLevel = 0,
                        uint32_t nBaseArrayLayer = 0) override;

  Ref<Swapchain>
  CreateSwapchain(const SwapchainCreateInfo &createInfo) override;

  Ref<RenderPass>
  CreateRenderPass(const RenderPassCreateInfo &createInfo) override;

  Ref<GPUBuffer> CreateBuffer(const BufferCreateInfo &createInfo) override;

  Ref<GPURingBuffer> CreateRingBuffer(const RingBufferCreateInfo &createInfo,
                                      bool persistentlyMapped = true) override;

  Ref<GPUTexture> CreateTexture(const TextureCreateInfo &createInfo) override;

  Ref<ImageView>
  CreateImageView(const ImageViewCreateInfo &createInfo) override;

  Ref<Framebuffer>
  CreateFramebuffer(const FramebufferCreateInfo &createInfo) override;

  Ref<Sampler> CreateSampler(const SamplerCreateInfo &createInfo) override;

  Ref<DescriptorPool>
  CreateDescriptorPool(const DescriptorPoolCreateInfo &createInfo) override;

  Ref<DescriptorSetLayout> CreateDescriptorSetLayout(
      const DescriptorSetLayoutCreateInfo &createInfo) override;

  Ref<DescriptorSet>
  CreateDescriptorSet(Ref<DescriptorPool> pool,
                      Ref<DescriptorSetLayout> layout) override;
  Ref<DescriptorSet> CreateDescriptorSet(VkDescriptorSet set);

  Ref<Semaphore> CreateSemaphore() override;
  Ref<Fence> CreateFence(const FenceCreateInfo &createInfo) override;
  Ref<ImGuiImpl> CreateImGui(const ImGuiImplCreateInfo &createInfo) override;

  Ref<TextureUploader> GetTextureUploader() override;

  void Submit(const SubmitInfo &submitInfo, Ref<Fence> fence) override;

  bool IsExtensionSupported(const char *extensionName);

  VkDevice GetVkDevice() const
  {
    return this->m_device;
  }
  VkPhysicalDevice GetVkPhysicalDevice() const
  {
    return this->m_physicalDevice;
  }
  VkInstance GetVkInstance() const
  {
    return this->m_instance;
  }

  VkQueue GetPresentQueue() const
  {
    return this->m_presentQueue;
  }
  VkQueue GetGraphicsQueue() const
  {
    return this->m_graphicsQueue;
  }
  uint32_t GetGraphicsQueueFamily();
  uint32_t GetPresentQueueFamily();

  /**
   * Gets physical device properties
   *
   * @returns Physical device prope
   */
  VkPhysicalDeviceProperties GetPhysicalDeviceProperties() const
  {
    return this->m_devProperties;
  }

  uint32_t FindMemoryType(uint32_t typeFilter,
                          VkMemoryPropertyFlags properties);

  QueueFamilyIndices FindQueueFamilies();

  static Ptr CreateShared(VkPhysicalDevice physicalDevice, VkInstance instance,
                          VkSurfaceKHR surface = VK_NULL_HANDLE)
  {
    return CreateRef<VulkanDevice>(physicalDevice, instance, surface);
  }

private:
  VkPhysicalDevice m_physicalDevice;
  VkInstance m_instance;
  VkSurfaceKHR m_surface;
  VkDevice m_device;

  VkQueue m_graphicsQueue;
  VkQueue m_presentQueue;

  Ref<CommandPool> m_transferPool;
  std::mutex m_transferMutex;
  std::mutex m_queueMutex;

  Ref<TextureUploader> m_textureUploader;

  Vector<VkQueueFamilyProperties> m_queueFamilyProperties;
  void CacheQueueFamilyProperties();

  VkPhysicalDeviceProperties m_devProperties;

  void CachePhysicalDeviceProperties();

  Vector<VkExtensionProperties> m_extensions;
  void CacheExtensions();
};