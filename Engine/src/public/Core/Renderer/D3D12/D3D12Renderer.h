#pragma once
#include "Core/Renderer/Renderer.h"
#include "Core/Containers.h"

#include <Windows.h>
#include <d3d12.h>
#include <dxgi1_4.h>

class DXGIFactory;

struct StructuredAdapter;

class D3D12Renderer : public Renderer
{
public:
    using Ptr = Ref<D3D12Renderer>;
    static constexpr const char* CLASS_NAME = "D3D12Renderer";

    explicit D3D12Renderer();
    ~D3D12Renderer() override;

    void Create(GLFWwindow* pWindow) override;

    Ref<Device> CreateDevice() override;

    static Ptr CreateShared()
    {
        return CreateRef<D3D12Renderer>();
    }

private:
    HWND m_hwnd;

    Ref<DXGIFactory> m_factory;

    StructuredAdapter GetMostCapableAdapter(const Vector<StructuredAdapter>& adapters);
};