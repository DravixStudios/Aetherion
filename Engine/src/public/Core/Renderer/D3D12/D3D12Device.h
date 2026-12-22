#pragma once
#include "Core/Renderer/Device.h"
#include "Core/Renderer/DXGI/DXGIUtils.h"

#include <d3d12.h>
#include <Windows.h>
#include <wrl.h>
#include <variant>

using namespace Microsoft::WRL;

using AnyD3D12Device = std::variant<
	ComPtr<ID3D12Device3>,
	ComPtr<ID3D12Device4>,
	ComPtr<ID3D12Device5>,
	ComPtr<ID3D12Device6>,
	ComPtr<ID3D12Device7>,
	ComPtr<ID3D12Device8>,
	ComPtr<ID3D12Device9>,
	ComPtr<ID3D12Device10>,
	ComPtr<ID3D12Device11>,
	ComPtr<ID3D12Device12>,
	ComPtr<ID3D12Device13>,
	ComPtr<ID3D12Device14>
>;

enum class EDeviceVersion : uint8_t
{
	// Unsupported
	VERSION_1  = 1,
	VERSION_2  = 2,
	// Supported
	VERSION_3  = 3,
	VERSION_4  = 4,
	// RT Supported
	VERSION_5  = 5,
	VERSION_6  = 6,
	VERSION_7  = 7,
	VERSION_8  = 8,
	VERSION_9  = 9,
	VERSION_10 = 10,
	VERSION_11 = 11,
	VERSION_12 = 12,
	VERSION_13 = 13,
	VERSION_14 = 14
};

class D3D12Device : public Device
{
public:
	static constexpr const char* CLASS_NAME = "D3D12Device";

	using Ptr = Ref<D3D12Device>;

	explicit D3D12Device(const ComPtr<ID3D12Device3>& device) 
		: m_device(device)
		, m_deviceVer(EDeviceVersion::VERSION_3) 
	{}
	
	/*
	*	D3D12 devices skip create info.
	*	
	*	The DeviceCreateInfo structure is a Vulkan 
	*	dedicated structure.
	*
	*	NOTE: This method currently bumps the D3D12 device to the max
	*	supported version
	*
	*	TODO: Research about the usage of device creation structure
	*	feature enabler flags on D3D12
	*/
	void Create(const DeviceCreateInfo& createInfo) override
	{
		ComPtr<ID3D12Device3> base = std::visit([](const auto& ptr) -> ComPtr<ID3D12Device3> { return ptr; }, m_device);

		// Bump version and save it
		if (ComPtr<ID3D12Device14> d14; SUCCEEDED(base.As(&d14))) { m_device = d14; m_deviceVer = EDeviceVersion::VERSION_14;  }
		if (ComPtr<ID3D12Device13> d13; SUCCEEDED(base.As(&d13))) { m_device = d13; m_deviceVer = EDeviceVersion::VERSION_13;  }
		if (ComPtr<ID3D12Device12> d12; SUCCEEDED(base.As(&d12))) { m_device = d12; m_deviceVer = EDeviceVersion::VERSION_12;  }
		if (ComPtr<ID3D12Device11> d11; SUCCEEDED(base.As(&d11))) { m_device = d11; m_deviceVer = EDeviceVersion::VERSION_11;  }
		if (ComPtr<ID3D12Device10> d10; SUCCEEDED(base.As(&d10))) { m_device = d10; m_deviceVer = EDeviceVersion::VERSION_10;  }
		if (ComPtr<ID3D12Device9> d9;	SUCCEEDED(base.As(&d9)))  { m_device = d9;  m_deviceVer = EDeviceVersion::VERSION_9;   }
		if (ComPtr<ID3D12Device8> d8;	SUCCEEDED(base.As(&d8)))  { m_device = d8;  m_deviceVer = EDeviceVersion::VERSION_8;   }
		if (ComPtr<ID3D12Device7> d7;	SUCCEEDED(base.As(&d7)))  { m_device = d7;  m_deviceVer = EDeviceVersion::VERSION_7;   }
		if (ComPtr<ID3D12Device6> d6;	SUCCEEDED(base.As(&d6)))  { m_device = d6;  m_deviceVer = EDeviceVersion::VERSION_6;   }
		if (ComPtr<ID3D12Device5> d5;	SUCCEEDED(base.As(&d5)))  { m_device = d5;  m_deviceVer = EDeviceVersion::VERSION_5;   }
		if (ComPtr<ID3D12Device4> d4;	SUCCEEDED(base.As(&d4)))  { m_device = d4;  m_deviceVer = EDeviceVersion::VERSION_4;   }

		m_createInfo = createInfo;
	}

	Ref<CommandPool> CreateCommandPool(const CommandPoolCreateInfo& createInfo, EQueueType queueType = EQueueType::GRAPHICS) override;
	Ref<GraphicsContext> CreateContext(Ref<CommandPool>& commandPool) override;

	Ref<PipelineLayout> CreatePipelineLayout(const PipelineLayoutCreateInfo& createInfo) override;

	Ref<Pipeline> CreateGraphicsPipeline(const GraphicsPipelineCreateInfo& createInfo) override;
	Ref<Pipeline> CreateComputePipeline(const ComputePipelineCreateInfo& createInfo) override;

	Ref<CommandBuffer> BeginSingleTimeCommandBuffer() override;
	void EndSingleTimeCommandBuffer(Ref<CommandBuffer> commandBuffer) override;

	void GetLimits(uint32_t& nMaxUniformBufferRange,
		uint32_t& nMaxStorageBufferRange,
		uint32_t& nMaxPushConstantSize,
		uint32_t& nMaxBoundDescriptorSets) const override;

	const char* GetDeviceName() const override;

	bool HasStencilComponent(GPUFormat format) override;
	void TransitionLayout(Ref<GPUTexture> image, GPUFormat format,
		EImageLayout oldLayout, EImageLayout newLayout,
		uint32_t nLayerCount = 1, uint32_t nBaseMipLevel = 0,
		uint32_t nBaseArrayLayer = 0) override;

	Ref<Swapchain> CreateSwapchain(const SwapchainCreateInfo& createInfo) override;

	Ref<RenderPass> CreateRenderPass(const RenderPassCreateInfo& createInfo) override;

	Ref<GPUBuffer> CreateBuffer(const BufferCreateInfo& createInfo) override;

	Ref<GPURingBuffer> CreateRingBuffer(const RingBufferCreateInfo& createInfo, bool persistentlyMapped = true) override;

	Ref<GPUTexture> CreateTexture(const TextureCreateInfo& createInfo) override;

	Ref<ImageView> CreateImageView(const ImageViewCreateInfo& createInfo) override;

	Ref<Framebuffer> CreateFramebuffer(const FramebufferCreateInfo& createInfo) override;

	Ref<Sampler> CreateSampler(const SamplerCreateInfo& createInfo) override;

	Ref<DescriptorPool> CreateDescriptorPool(const DescriptorPoolCreateInfo& createInfo) override;

	Ref<DescriptorSetLayout> CreateDescriptorSetLayout(const DescriptorSetLayoutCreateInfo& createInfo) override;

	Ref<DescriptorSet> CreateDescriptorSet(Ref<DescriptorPool> pool,  Ref<DescriptorSetLayout> layout) override;

	Ref<Semaphore> CreateSemaphore() override;
	Ref<Fence> CreateFence(const FenceCreateInfo& createInfo) override;
	Ref<ImGuiImpl> CreateImGui(const ImGuiImplCreateInfo& createInfo) override;

	Ref<TextureUploader> GetTextureUploader() override;

	void Submit(const SubmitInfo& submitInfo, Ref<Fence> fence) override;

private:
	AnyD3D12Device m_device;
	EDeviceVersion m_deviceVer;

	DeviceCreateInfo m_createInfo;
};