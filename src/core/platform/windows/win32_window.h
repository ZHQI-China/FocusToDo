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
    bool takeOpenMainWindowRequest() override;
    void minimize() override;
    void maximizeOrRestore() override;
    void requestClose() override;

private:
    enum class EdgeDock {
        None,
        Left,
        Top,
        Right,
        Bottom,
    };

    static LRESULT CALLBACK StaticWindowProc(
        HWND window, UINT message, WPARAM wParam, LPARAM lParam);
    LRESULT windowProc(UINT message, WPARAM wParam, LPARAM lParam);
    LRESULT hitTest(LPARAM lParam) const;
    void updateEdgeAutoHide();
    void snapToEdgeIfNeeded();
    void collapseEdgeDock();
    void expandEdgeDock();
    void clearEdgeDock(bool restoreWindow);
    void setTrayIconVisible(bool visible);

    HWND window_ = nullptr;
    HINSTANCE instance_ = nullptr;
    ResizeEvent resize_event_;
    WindowMode mode_ = WindowMode::Home;
    RECT home_rect_{100, 80, 1300, 840};
    RECT desktop_rect_{0, 0, 460, 680};
    bool always_on_top_ = false;
    bool minimal_mode_ = false;
    bool minimal_mode_exit_requested_ = false;
    bool open_main_window_requested_ = false;
    EdgeDock edge_dock_ = EdgeDock::None;
    RECT edge_expanded_rect_{};
    bool edge_dock_collapsed_ = false;
    bool in_size_move_ = false;
    ULONGLONG edge_expanded_at_ = 0;
    bool running_ = false;
    bool imgui_initialized_ = false;
    NOTIFYICONDATAW tray_icon_{};
    bool tray_icon_visible_ = false;
};

} // namespace focustodo

#endif
