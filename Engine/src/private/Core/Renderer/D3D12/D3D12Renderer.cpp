#include "Core/Renderer/D3D12/D3D12Renderer.h"
#include "Core/Renderer/D3D12/D3D12Device.h"
#include "Core/Renderer/DXGI/DXGIFactory.h"

#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>

D3D12Renderer::D3D12Renderer() {}
D3D12Renderer::~D3D12Renderer() {}

/**
* Check if adapter can create a D3D12 Device
* 
* @param adapter DXGI adapter
* 
* @returns True if can create a device
*/
bool CanCreateD3D12Device(const ComPtr<IDXGIAdapter3>& adapter)
{
	ComPtr<ID3D12Device> tempDevice;
	if (SUCCEEDED(D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_12_0, IID_PPV_ARGS(&tempDevice))))
		return true;

	return false;
}

/**
* Gets the maximum D3D Feature level, where the min
* is D3D_FEATURE_LEVEL_12_0 to ensure full 
* D3D12 featurecompatibility.
* 
* @param adapter Structured adapter
* 
* @returns The maximum D3D feature level
*/
D3D_FEATURE_LEVEL GetMaxFeatureLevel(const StructuredAdapter& adapter)
{
	ComPtr<ID3D12Device> device;
	ThrowIfFailed(D3D12CreateDevice(adapter.adapter.Get(), D3D_FEATURE_LEVEL_12_0, IID_PPV_ARGS(&device)));

	const D3D_FEATURE_LEVEL featLevels[] = {
		D3D_FEATURE_LEVEL_12_0,
		D3D_FEATURE_LEVEL_12_1,
		D3D_FEATURE_LEVEL_12_2
	};

	const uint8_t kFeatLevelCount = 3;

	D3D12_FEATURE_DATA_FEATURE_LEVELS featData = {};
	featData.pFeatureLevelsRequested = featLevels;
	featData.NumFeatureLevels = kFeatLevelCount;

	device->CheckFeatureSupport(D3D12_FEATURE_FEATURE_LEVELS, &featData, sizeof(featData));

	return featData.MaxSupportedFeatureLevel;
}

void D3D12Renderer::Create(GLFWwindow *pWindow)
{
	m_hwnd = glfwGetWin32Window(pWindow);

#if IS_DEBUG_BUILD
	const bool bDebugMode = true;
#else
	const bool bDebugMode = false;
#endif

	// Create DXGI Factory and extract the native factory
	m_factory = DXGIFactory::CreateShared(bDebugMode);
	m_factory->Create();
}

Ref<Device> D3D12Renderer::CreateDevice()
{
	Vector<StructuredAdapter> adapters;
	const uint8_t nAdapterCount = m_factory->GetAdapters(adapters);

	ASSERT(nAdapterCount > 0);

	const StructuredAdapter selectedAdapter = GetMostCapableAdapter(adapters);
	const D3D_FEATURE_LEVEL featureLevel = GetMaxFeatureLevel(selectedAdapter);

	ComPtr<IDXGIAdapter3> adapter = selectedAdapter.adapter;


	ComPtr<ID3D12Device3> dx12Device;
	{
		ComPtr<ID3D12Device> tempDevice;
		ThrowIfFailed(D3D12CreateDevice(adapter.Get(), featureLevel, IID_PPV_ARGS(&tempDevice)));

		ASSERT_DESC(SUCCEEDED(tempDevice.As(&dx12Device)), "D3D12 Device should be at least ID3D12Device3");
	}

	return nullptr;
}

StructuredAdapter D3D12Renderer::GetMostCapableAdapter(const Vector<StructuredAdapter>& adapters)
{
	/*
		GPU Adapter selection priority:

		Defines the preferred vendor order when selecting a GPU adapter.
		This priority is based on our current development preferences
		and does not represent an objective hardware performance ranking.

		TODO: Add a cmdline argument to override these settings
			Example: `-preferNVIDIA, -preferAMD, -preferIntel`...
	*/
	Map<EGPUVendor, uint16_t> vendorScores =
	{
		{ EGPUVendor::NVIDIA, 1000 },
		{ EGPUVendor::AMD, 500 },
		{ EGPUVendor::INTEL, 100 }
	};

	StructuredAdapter bestAdapter = {};
	int nBestScore = -1;

	for (const StructuredAdapter& adapter : adapters)
	{
		if (!CanCreateD3D12Device(adapter.adapter))
			continue;

		int nDeviceScore = -1;

		const uint32_t nDeviceMemory = adapter.nDeviceMemory;
		const uint32_t nMemoryMB = nDeviceMemory / (1024 * 1024);

		nDeviceScore += nMemoryMB;

		const uint16_t nVendorScore = vendorScores[adapter.vendorId];
		nDeviceScore += nVendorScore;

		if (nDeviceScore > nBestScore)
		{
			nBestScore = nDeviceScore;
			bestAdapter = adapter;
		}
	}

	ASSERT_DESC(bestAdapter.IsValid(), "Invalid adapter selected");

	Logger::Debug("D3D12Renderer::GetMostCapableAdapter: Selected device: {}. Index: {}", static_cast<const char*>(bestAdapter.deviceName), bestAdapter.adapterIdx);

	return bestAdapter;
}