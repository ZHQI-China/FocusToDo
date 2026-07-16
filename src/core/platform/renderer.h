#pragma once

struct ImDrawData;

namespace focustodo {

class IPlatformWindow;

struct ClearColor {
    float red = 0.0f;
    float green = 0.0f;
    float blue = 0.0f;
    float alpha = 0.0f;
};

class IRenderer {
public:
    virtual ~IRenderer() = default;

    virtual bool initialize(IPlatformWindow& window) = 0;
    virtual bool initializeImGuiBackend() = 0;
    virtual void newImGuiFrame() = 0;
    virtual void resize(unsigned int width, unsigned int height) = 0;
    virtual void render(ImDrawData* drawData, const ClearColor& clearColor) = 0;
    virtual void rebuildFonts() = 0;
    virtual void shutdownImGuiBackend() = 0;
    virtual bool supportsTransparency() const = 0;
};

} // namespace focustodo
