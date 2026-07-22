#pragma once

#include "app/app_state.h"

namespace focustodo {

struct ResizeEvent {
    unsigned int width = 0;
    unsigned int height = 0;
    bool pending = false;
};

class IPlatformWindow {
public:
    virtual ~IPlatformWindow() = default;

    virtual bool create() = 0;
    virtual void show() = 0;
    virtual bool pollEvents() = 0;
    virtual void* nativeHandle() const = 0;
    virtual ResizeEvent takeResizeEvent() = 0;

    virtual bool initializeImGuiBackend() = 0;
    virtual void newImGuiFrame() = 0;
    virtual void shutdownImGuiBackend() = 0;

    virtual void setMode(WindowMode mode, WindowAnchor anchor) = 0;
    virtual void setAlwaysOnTop(bool enabled) = 0;
    virtual void setMinimalMode(bool enabled) = 0;
    virtual bool takeMinimalModeExitRequest() = 0;
    virtual bool takeOpenMainWindowRequest() = 0;
    virtual void minimize() = 0;
    virtual void maximizeOrRestore() = 0;
    virtual void requestClose() = 0;
};

} // namespace focustodo
