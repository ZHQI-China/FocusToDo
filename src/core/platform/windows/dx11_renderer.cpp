#ifdef _WIN32

#include "platform/windows/dx11_renderer.h"

#include "platform/platform_window.h"
#include "imgui_impl_dx11.h"

#include <windows.h>

namespace focustodo {
namespace {

template <typename T>
void SafeRelease(T*& object) {
    if (object != nullptr) {
        object->Release();
        object = nullptr;
    }
}

} // namespace

Dx11Renderer::~Dx11Renderer() {
    cleanup();
}

bool Dx11Renderer::initialize(IPlatformWindow& window) {
    const HWND native_window = static_cast<HWND>(window.nativeHandle());
    constexpr D3D_FEATURE_LEVEL feature_levels[] = {
        D3D_FEATURE_LEVEL_11_0,
        D3D_FEATURE_LEVEL_10_0,
    };
    D3D_FEATURE_LEVEL feature_level{};
    UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;

    HRESULT result = D3D11CreateDevice(
        nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags,
        feature_levels, ARRAYSIZE(feature_levels), D3D11_SDK_VERSION,
        &device_, &feature_level, &context_);
    if (FAILED(result)) {
        return false;
    }

    IDXGIDevice* dxgi_device = nullptr;
    IDXGIAdapter* adapter = nullptr;
    IDXGIFactory2* factory = nullptr;
    result = device_->QueryInterface(IID_PPV_ARGS(&dxgi_device));
    if (SUCCEEDED(result)) result = dxgi_device->GetAdapter(&adapter);
    if (SUCCEEDED(result)) result = adapter->GetParent(IID_PPV_ARGS(&factory));

    RECT client{};
    GetClientRect(native_window, &client);
    if (SUCCEEDED(result)) {
        DXGI_SWAP_CHAIN_DESC1 desc{};
        desc.Width = static_cast<UINT>(client.right - client.left);
        desc.Height = static_cast<UINT>(client.bottom - client.top);
        desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        desc.SampleDesc.Count = 1;
        desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        desc.BufferCount = 2;
        desc.Scaling = DXGI_SCALING_STRETCH;
        desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
        desc.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;
        result = factory->CreateSwapChainForComposition(
            device_, &desc, nullptr, &swap_chain_);
    }
    if (SUCCEEDED(result)) {
        result = DCompositionCreateDevice(
            dxgi_device, IID_PPV_ARGS(&composition_device_));
    }
    if (SUCCEEDED(result)) {
        result = composition_device_->CreateTargetForHwnd(
            native_window, TRUE, &composition_target_);
    }
    if (SUCCEEDED(result)) {
        result = composition_device_->CreateVisual(&composition_visual_);
    }
    if (SUCCEEDED(result)) result = composition_visual_->SetContent(swap_chain_);
    if (SUCCEEDED(result)) result = composition_target_->SetRoot(composition_visual_);
    if (SUCCEEDED(result)) result = composition_device_->Commit();

    SafeRelease(factory);
    SafeRelease(adapter);
    SafeRelease(dxgi_device);
    return SUCCEEDED(result) && createRenderTarget();
}

bool Dx11Renderer::initializeImGuiBackend() {
    imgui_initialized_ = ImGui_ImplDX11_Init(device_, context_);
    return imgui_initialized_;
}

void Dx11Renderer::newImGuiFrame() {
    ImGui_ImplDX11_NewFrame();
}

void Dx11Renderer::resize(unsigned int width, unsigned int height) {
    if (swap_chain_ == nullptr || width == 0 || height == 0) {
        return;
    }
    cleanupRenderTarget();
    if (SUCCEEDED(swap_chain_->ResizeBuffers(
            0, width, height, DXGI_FORMAT_UNKNOWN, 0))) {
        createRenderTarget();
    }
}

void Dx11Renderer::render(ImDrawData* drawData, const ClearColor& clearColor) {
    if (render_target_ == nullptr) {
        return;
    }
    const float color[4] = {
        clearColor.red, clearColor.green, clearColor.blue, clearColor.alpha,
    };
    context_->OMSetRenderTargets(1, &render_target_, nullptr);
    context_->ClearRenderTargetView(render_target_, color);
    ImGui_ImplDX11_RenderDrawData(drawData);
    swap_chain_->Present(1, 0);
}

void Dx11Renderer::rebuildFonts() {
    if (imgui_initialized_) {
        ImGui_ImplDX11_InvalidateDeviceObjects();
        ImGui_ImplDX11_CreateDeviceObjects();
    }
}

void Dx11Renderer::shutdownImGuiBackend() {
    if (imgui_initialized_) {
        ImGui_ImplDX11_Shutdown();
        imgui_initialized_ = false;
    }
}

bool Dx11Renderer::supportsTransparency() const {
    return composition_device_ != nullptr;
}

bool Dx11Renderer::createRenderTarget() {
    ID3D11Texture2D* back_buffer = nullptr;
    if (FAILED(swap_chain_->GetBuffer(0, IID_PPV_ARGS(&back_buffer)))) {
        return false;
    }
    const HRESULT result =
        device_->CreateRenderTargetView(back_buffer, nullptr, &render_target_);
    back_buffer->Release();
    return SUCCEEDED(result);
}

void Dx11Renderer::cleanupRenderTarget() {
    SafeRelease(render_target_);
}

void Dx11Renderer::cleanup() {
    cleanupRenderTarget();
    SafeRelease(composition_visual_);
    SafeRelease(composition_target_);
    SafeRelease(composition_device_);
    SafeRelease(swap_chain_);
    SafeRelease(context_);
    SafeRelease(device_);
}

} // namespace focustodo

#endif
