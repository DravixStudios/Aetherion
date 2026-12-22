#pragma once
#include "Core/Containers.h"
#include "Core/Renderer/DXGI/DXGIUtils.h"
#include <Windows.h>
#include <dxgi1_4.h>
#include <functional>
#include <wrl.h>

using namespace Microsoft::WRL;

enum class EGPUVendor : uint16_t
{
	NVIDIA = 0x10DE,
	AMD = 0x1022,
	INTEL = 0x8086,
	UNKNOWN = 0xFFFF
};

struct StructuredAdapter
{
	using GPUName = Text; // 128 Bytes
	static constexpr uint8_t kInvalidAdapterIdx = 0xFF;
	uint8_t adapterIdx = kInvalidAdapterIdx;

	EGPUVendor vendorId = EGPUVendor::UNKNOWN;
	uint32_t nDeviceMemory = 0;
	ComPtr<IDXGIAdapter3> adapter;
	GPUName deviceName;

	const bool IsValid() const
	{
		return (vendorId != EGPUVendor::UNKNOWN) && !(nDeviceMemory <= 0) && (adapterIdx != kInvalidAdapterIdx);
	}
};

class DXGIFactory
{
public:
	using Ptr = Ref<DXGIFactory>;

	DXGIFactory(const bool bDebugFactory = false) 
		: m_bDebugFactory(bDebugFactory) 
	{}

	/**
	* Creates a DXGI Factory
	*/
	void Create()
	{
		UINT nFlags = 0;
#if IS_DEBUG_BUILD
		if (m_bDebugFactory)
		{
			nFlags |= DXGI_CREATE_FACTORY_DEBUG;
		}
#endif

		ThrowIfFailed(CreateDXGIFactory2(nFlags, IID_PPV_ARGS(&m_factory)));

		uint8_t kInitialAdapterReserve = 4;
		m_adapters.reserve(kInitialAdapterReserve);

		// Enumerate adapters and save them for future usage
		{
			ComPtr<IDXGIAdapter1> tempAdapter;
			uint8_t nNextIdx = 0;
			for (UINT adapterIt = 0; m_factory->EnumAdapters1(adapterIt, &tempAdapter) != DXGI_ERROR_NOT_FOUND; ++adapterIt)
			{
				ComPtr<IDXGIAdapter3> adapter;
				HRESULT hr = tempAdapter.As(&adapter);

				if (SUCCEEDED(hr))
				{					
					DXGI_ADAPTER_DESC2 adapterDesc = {};
					ThrowIfFailed(adapter->GetDesc2(&adapterDesc));

					// Discard software adapters (i.e WARP)
					if (adapterDesc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)
						continue;

					std::wstring ws = adapterDesc.Description;
					String gpuName(ws.begin(), ws.end());

					StructuredAdapter structured = {};
					structured.adapter = adapter;
					structured.adapterIdx = nNextIdx;
					structured.deviceName = StructuredAdapter::GPUName(gpuName);
					structured.vendorId = static_cast<EGPUVendor>(adapterDesc.VendorId);
					structured.nDeviceMemory = adapterDesc.DedicatedVideoMemory;

					if (!structured.IsValid())
						continue;

					m_adapters.push_back(structured);

					nNextIdx++;
				}
			}
		}
	}

	static Ptr CreateShared(const bool bDebugFactory = false)
	{
		return CreateRef<DXGIFactory>(bDebugFactory);
	}

	const ComPtr<IDXGIFactory2> GetDXGIFactory() const { return m_factory; }
	const uint8_t GetAdapters(Vector<StructuredAdapter>& outAdapters) const
	{
		outAdapters = m_adapters;
		return m_adapters.size();
	}

private:
	bool m_bDebugFactory = false;

	ComPtr<IDXGIFactory2> m_factory;

	Vector<StructuredAdapter> m_adapters;
};