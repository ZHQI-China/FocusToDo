#pragma once

#ifdef _WIN32

#include "platform/platform_window.h"

#include <windows.h>

namespace focustodo {

class Win32Window final : public IPlatformWindow {
public:
    Win32Window();
    ~Win32Window() override;

    bool create() override;
    void show() override;
    bool pollEvents() override;
    void* nativeHandle() const override;
    ResizeEvent takeResizeEvent() override;

    bool initializeImGuiBackend() override;
    void newImGuiFrame() override;
    void shutdownImGuiBackend() override;

    void setMode(WindowMode mode, WindowAnchor anchor) override;
    void setAlwaysOnTop(bool enabled) override;
    void setMinimalMode(bool enabled) override;
    bool takeMinimalModeExitRequest() override;
    void minimize() override;
    void maximizeOrRestore() override;
    void requestClose() override;

private:
    static LRESULT CALLBACK StaticWindowProc(
        HWND window, UINT message, WPARAM wParam, LPARAM lParam);
    LRESULT windowProc(UINT message, WPARAM wParam, LPARAM lParam);
    LRESULT hitTest(LPARAM lParam) const;

    HWND window_ = nullptr;
    HINSTANCE instance_ = nullptr;
    ResizeEvent resize_event_;
    WindowMode mode_ = WindowMode::Home;
    RECT home_rect_{100, 80, 1300, 840};
    RECT desktop_rect_{0, 0, 460, 680};
    bool always_on_top_ = false;
    bool minimal_mode_ = false;
    bool minimal_mode_exit_requested_ = false;
    bool running_ = false;
    bool imgui_initialized_ = false;
};

} // namespace focustodo

#endif
