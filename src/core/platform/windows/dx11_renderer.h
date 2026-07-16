#pragma once

#ifdef _WIN32

#include "platform/renderer.h"

#include <d3d11.h>
#include <dcomp.h>
#include <dxgi1_2.h>

namespace focustodo {

class Dx11Renderer final : public IRenderer {
public:
    ~Dx11Renderer() override;

    bool initialize(IPlatformWindow& window) override;
    bool initializeImGuiBackend() override;
    void newImGuiFrame() override;
    void resize(unsigned int width, unsigned int height) override;
    void render(ImDrawData* drawData, const ClearColor& clearColor) override;
    void rebuildFonts() override;
    void shutdownImGuiBackend() override;
    bool supportsTransparency() const override;

private:
    bool createRenderTarget();
    void cleanupRenderTarget();
    void cleanup();

    ID3D11Device* device_ = nullptr;
    ID3D11DeviceContext* context_ = nullptr;
    IDXGISwapChain1* swap_chain_ = nullptr;
    ID3D11RenderTargetView* render_target_ = nullptr;
    IDCompositionDevice* composition_device_ = nullptr;
    IDCompositionTarget* composition_target_ = nullptr;
    IDCompositionVisual* composition_visual_ = nullptr;
    bool imgui_initialized_ = false;
};

} // namespace focustodo

#endif
