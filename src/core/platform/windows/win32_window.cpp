#ifdef _WIN32

#include "platform/windows/win32_window.h"
#include "platform/windows/resource.h"

#include "imgui.h"
#include "imgui_impl_win32.h"

#include <algorithm>
#include <cstdlib>
#include <shellapi.h>
#include <windowsx.h>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(
    HWND window, UINT message, WPARAM wParam, LPARAM lParam);

namespace focustodo {
namespace {

constexpr wchar_t kWindowClassName[] = L"FocusToDo.MainWindow";
constexpr int kResizeBorder = 8;
constexpr int kTitleBarHeight = 56;
constexpr int kMinimalDragBarBottom = 38;
constexpr int kEdgeSnapDistance = 24;
constexpr int kEdgeRevealSize = 12;
constexpr ULONGLONG kEdgeCollapseDelayMs = 450;
constexpr UINT kTrayCallbackMessage = WM_APP + 1;
constexpr UINT kTrayCommandOpenMain = 1;
constexpr UINT kTrayCommandClose = 2;

RECT AnchoredRect(
    const RECT& current, int targetWidth, int targetHeight,
    WindowAnchor anchor) {
    RECT target{};
    switch (anchor) {
    case WindowAnchor::TopLeft:
        target.left = current.left;
        target.top = current.top;
        break;
    case WindowAnchor::TopRight:
        target.left = current.right - targetWidth;
        target.top = current.top;
        break;
    case WindowAnchor::BottomLeft:
        target.left = current.left;
        target.top = current.bottom - targetHeight;
        break;
    case WindowAnchor::BottomRight:
        target.left = current.right - targetWidth;
        target.top = current.bottom - targetHeight;
        break;
    case WindowAnchor::Center:
        target.left = current.left +
            ((current.right - current.left) - targetWidth) / 2;
        target.top = current.top +
            ((current.bottom - current.top) - targetHeight) / 2;
        break;
    }
    target.right = target.left + targetWidth;
    target.bottom = target.top + targetHeight;
    return target;
}

void KeepRectInWorkArea(HWND window, RECT& target) {
    MONITORINFO monitor_info{sizeof(monitor_info)};
    if (!GetMonitorInfoW(
            MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST),
            &monitor_info)) {
        return;
    }
    const RECT& work = monitor_info.rcWork;
    const int width = target.right - target.left;
    const int height = target.bottom - target.top;
    target.left = width <= work.right - work.left
        ? std::clamp(target.left, work.left, work.right - width)
        : work.left;
    target.top = height <= work.bottom - work.top
        ? std::clamp(target.top, work.top, work.bottom - height)
        : work.top;
    target.right = target.left + width;
    target.bottom = target.top + height;
}

bool WindowWorkArea(HWND window, RECT& workArea) {
    MONITORINFO monitor_info{sizeof(monitor_info)};
    if (!GetMonitorInfoW(
            MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST),
            &monitor_info)) {
        return false;
    }
    workArea = monitor_info.rcWork;
    return true;
}

} // namespace

Win32Window::Win32Window()
    : instance_(GetModuleHandleW(nullptr)) {}

Win32Window::~Win32Window() {
    setTrayIconVisible(false);
    if (window_ != nullptr) {
        DestroyWindow(window_);
        window_ = nullptr;
    }
    if (instance_ != nullptr) {
        UnregisterClassW(kWindowClassName, instance_);
    }
}

bool Win32Window::create() {
    ImGui_ImplWin32_EnableDpiAwareness();

    WNDCLASSEXW window_class{};
    window_class.cbSize = sizeof(window_class);
    window_class.style = CS_OWNDC | CS_DBLCLKS;
    window_class.lpfnWndProc = StaticWindowProc;
    window_class.hInstance = instance_;
    window_class.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    window_class.hIcon = LoadIconW(
        instance_, MAKEINTRESOURCEW(IDI_FOCUSTODO));
    window_class.hIconSm = LoadIconW(
        instance_, MAKEINTRESOURCEW(IDI_FOCUSTODO));
    window_class.lpszClassName = kWindowClassName;
    if (RegisterClassExW(&window_class) == 0) {
        return false;
    }

    constexpr DWORD style =
        WS_POPUP | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX;
    constexpr DWORD extended_style =
        WS_EX_APPWINDOW | WS_EX_NOREDIRECTIONBITMAP;

    window_ = CreateWindowExW(
        extended_style, kWindowClassName, L"FocusToDo", style,
        home_rect_.left, home_rect_.top,
        home_rect_.right - home_rect_.left,
        home_rect_.bottom - home_rect_.top,
        nullptr, nullptr, instance_, this);
    running_ = window_ != nullptr;
    return running_;
}

void Win32Window::show() {
    ShowWindow(window_, SW_SHOWDEFAULT);
    UpdateWindow(window_);
}

bool Win32Window::pollEvents() {
    MSG message;
    while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
        if (message.message == WM_QUIT) {
            running_ = false;
        }
    }
    updateEdgeAutoHide();
    return running_;
}

void* Win32Window::nativeHandle() const {
    return window_;
}

ResizeEvent Win32Window::takeResizeEvent() {
    ResizeEvent result = resize_event_;
    resize_event_.pending = false;
    return result;
}

bool Win32Window::initializeImGuiBackend() {
    imgui_initialized_ = ImGui_ImplWin32_Init(window_);
    return imgui_initialized_;
}

void Win32Window::newImGuiFrame() {
    ImGui_ImplWin32_NewFrame();
}

void Win32Window::shutdownImGuiBackend() {
    if (imgui_initialized_) {
        ImGui_ImplWin32_Shutdown();
        imgui_initialized_ = false;
    }
}

void Win32Window::setMode(WindowMode mode, WindowAnchor anchor) {
    if (mode_ == mode || window_ == nullptr) {
        return;
    }

    clearEdgeDock(true);
    RECT current{};
    GetWindowRect(window_, &current);
    if (mode_ == WindowMode::Home) {
        home_rect_ = current;
    } else {
        desktop_rect_ = current;
    }
    mode_ = mode;

    const RECT saved_target =
        mode == WindowMode::Home ? home_rect_ : desktop_rect_;
    const int target_width = saved_target.right - saved_target.left;
    const int target_height = saved_target.bottom - saved_target.top;
    RECT target = AnchoredRect(current, target_width, target_height, anchor);
    KeepRectInWorkArea(window_, target);

    const LONG_PTR extended_style = mode == WindowMode::Home
        ? WS_EX_APPWINDOW | WS_EX_NOREDIRECTIONBITMAP
        : WS_EX_TOOLWINDOW | WS_EX_NOREDIRECTIONBITMAP;
    SetWindowLongPtrW(window_, GWL_EXSTYLE, extended_style);
    UINT position_flags = SWP_FRAMECHANGED;
    if (IsWindowVisible(window_)) {
        position_flags |= SWP_SHOWWINDOW;
    } else {
        position_flags |= SWP_NOACTIVATE;
    }
    SetWindowPos(
        window_, always_on_top_ ? HWND_TOPMOST : HWND_NOTOPMOST,
        target.left, target.top,
        target.right - target.left, target.bottom - target.top,
        position_flags);
    setTrayIconVisible(mode_ == WindowMode::Desktop);
}

void Win32Window::setTrayIconVisible(bool visible) {
    if (window_ == nullptr || visible == tray_icon_visible_) {
        return;
    }
    if (!visible) {
        Shell_NotifyIconW(NIM_DELETE, &tray_icon_);
        tray_icon_ = {};
        tray_icon_visible_ = false;
        return;
    }

    tray_icon_ = {};
    tray_icon_.cbSize = sizeof(tray_icon_);
    tray_icon_.hWnd = window_;
    tray_icon_.uID = 1;
    tray_icon_.uFlags = NIF_ICON | NIF_TIP | NIF_MESSAGE;
    tray_icon_.uCallbackMessage = kTrayCallbackMessage;
    tray_icon_.hIcon = LoadIconW(
        instance_, MAKEINTRESOURCEW(IDI_FOCUSTODO));
    wcscpy_s(tray_icon_.szTip, L"FocusToDo");
    tray_icon_visible_ =
        Shell_NotifyIconW(NIM_ADD, &tray_icon_) == TRUE;
}

void Win32Window::setAlwaysOnTop(bool enabled) {
    always_on_top_ = enabled;
    SetWindowPos(
        window_, enabled ? HWND_TOPMOST : HWND_NOTOPMOST,
        0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

void Win32Window::setMinimalMode(bool enabled) {
    minimal_mode_ = enabled;
}

bool Win32Window::takeMinimalModeExitRequest() {
    const bool requested = minimal_mode_exit_requested_;
    minimal_mode_exit_requested_ = false;
    return requested;
}

bool Win32Window::takeOpenMainWindowRequest() {
    const bool requested = open_main_window_requested_;
    open_main_window_requested_ = false;
    return requested;
}

void Win32Window::minimize() {
    ShowWindow(window_, SW_MINIMIZE);
}

void Win32Window::maximizeOrRestore() {
    ShowWindow(window_, IsZoomed(window_) ? SW_RESTORE : SW_MAXIMIZE);
}

void Win32Window::requestClose() {
    PostMessageW(window_, WM_CLOSE, 0, 0);
}

void Win32Window::updateEdgeAutoHide() {
    if (window_ == nullptr || mode_ != WindowMode::Desktop ||
        edge_dock_ == EdgeDock::None || in_size_move_ ||
        IsIconic(window_) || IsZoomed(window_)) {
        return;
    }

    POINT cursor{};
    RECT window_rect{};
    if (!GetCursorPos(&cursor) || !GetWindowRect(window_, &window_rect)) {
        return;
    }
    const bool cursor_inside = PtInRect(&window_rect, cursor) != FALSE;
    if (edge_dock_collapsed_) {
        if (cursor_inside) {
            expandEdgeDock();
        }
        return;
    }

    if (!cursor_inside &&
        GetTickCount64() - edge_expanded_at_ >=
            kEdgeCollapseDelayMs) {
        collapseEdgeDock();
    }
}

void Win32Window::snapToEdgeIfNeeded() {
    if (window_ == nullptr || mode_ != WindowMode::Desktop ||
        IsIconic(window_) || IsZoomed(window_)) {
        return;
    }

    RECT window_rect{};
    RECT work{};
    if (!GetWindowRect(window_, &window_rect) ||
        !WindowWorkArea(window_, work)) {
        return;
    }

    const int left_distance =
        std::abs(window_rect.left - work.left);
    const int top_distance =
        std::abs(window_rect.top - work.top);
    const int right_distance =
        std::abs(window_rect.right - work.right);
    const int bottom_distance =
        std::abs(window_rect.bottom - work.bottom);

    EdgeDock nearest = EdgeDock::Left;
    int nearest_distance = left_distance;
    if (top_distance < nearest_distance) {
        nearest = EdgeDock::Top;
        nearest_distance = top_distance;
    }
    if (right_distance < nearest_distance) {
        nearest = EdgeDock::Right;
        nearest_distance = right_distance;
    }
    if (bottom_distance < nearest_distance) {
        nearest = EdgeDock::Bottom;
        nearest_distance = bottom_distance;
    }
    if (nearest_distance > kEdgeSnapDistance) {
        clearEdgeDock(false);
        return;
    }

    const int width = window_rect.right - window_rect.left;
    const int height = window_rect.bottom - window_rect.top;
    edge_expanded_rect_ = window_rect;
    switch (nearest) {
    case EdgeDock::Left:
        edge_expanded_rect_.left = work.left;
        edge_expanded_rect_.top = std::clamp(
            window_rect.top, work.top, work.bottom - height);
        break;
    case EdgeDock::Top:
        edge_expanded_rect_.left = std::clamp(
            window_rect.left, work.left, work.right - width);
        edge_expanded_rect_.top = work.top;
        break;
    case EdgeDock::Right:
        edge_expanded_rect_.left = work.right - width;
        edge_expanded_rect_.top = std::clamp(
            window_rect.top, work.top, work.bottom - height);
        break;
    case EdgeDock::Bottom:
        edge_expanded_rect_.left = std::clamp(
            window_rect.left, work.left, work.right - width);
        edge_expanded_rect_.top = work.bottom - height;
        break;
    default:
        return;
    }
    edge_expanded_rect_.right = edge_expanded_rect_.left + width;
    edge_expanded_rect_.bottom = edge_expanded_rect_.top + height;
    edge_dock_ = nearest;
    edge_dock_collapsed_ = false;

    SetWindowPos(
        window_, nullptr,
        edge_expanded_rect_.left, edge_expanded_rect_.top,
        width, height,
        SWP_NOZORDER | SWP_NOACTIVATE);
    collapseEdgeDock();
}

void Win32Window::collapseEdgeDock() {
    if (window_ == nullptr || edge_dock_ == EdgeDock::None ||
        edge_dock_collapsed_) {
        return;
    }

    RECT work{};
    if (!WindowWorkArea(window_, work)) {
        return;
    }
    const int width =
        edge_expanded_rect_.right - edge_expanded_rect_.left;
    const int height =
        edge_expanded_rect_.bottom - edge_expanded_rect_.top;
    int left = edge_expanded_rect_.left;
    int top = edge_expanded_rect_.top;
    switch (edge_dock_) {
    case EdgeDock::Left:
        left = work.left - width + kEdgeRevealSize;
        break;
    case EdgeDock::Top:
        top = work.top - height + kEdgeRevealSize;
        break;
    case EdgeDock::Right:
        left = work.right - kEdgeRevealSize;
        break;
    case EdgeDock::Bottom:
        top = work.bottom - kEdgeRevealSize;
        break;
    default:
        return;
    }
    SetWindowPos(
        window_, nullptr, left, top, 0, 0,
        SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    edge_dock_collapsed_ = true;
}

void Win32Window::expandEdgeDock() {
    if (window_ == nullptr || edge_dock_ == EdgeDock::None ||
        !edge_dock_collapsed_) {
        return;
    }
    SetWindowPos(
        window_, nullptr,
        edge_expanded_rect_.left, edge_expanded_rect_.top,
        0, 0,
        SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    edge_dock_collapsed_ = false;
    edge_expanded_at_ = GetTickCount64();
}

void Win32Window::clearEdgeDock(bool restoreWindow) {
    if (window_ != nullptr && restoreWindow &&
        edge_dock_ != EdgeDock::None &&
        edge_dock_collapsed_) {
        SetWindowPos(
            window_, nullptr,
            edge_expanded_rect_.left, edge_expanded_rect_.top,
            0, 0,
            SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
    edge_dock_ = EdgeDock::None;
    edge_dock_collapsed_ = false;
    edge_expanded_at_ = 0;
}

LRESULT CALLBACK Win32Window::StaticWindowProc(
    HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    Win32Window* self = reinterpret_cast<Win32Window*>(
        GetWindowLongPtrW(window, GWLP_USERDATA));
    if (message == WM_NCCREATE) {
        const auto* create = reinterpret_cast<const CREATESTRUCTW*>(lParam);
        self = static_cast<Win32Window*>(create->lpCreateParams);
        self->window_ = window;
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    }
    return self != nullptr
        ? self->windowProc(message, wParam, lParam)
        : DefWindowProcW(window, message, wParam, lParam);
}

LRESULT Win32Window::windowProc(UINT message, WPARAM wParam, LPARAM lParam) {
    if (ImGui::GetCurrentContext() != nullptr &&
        ImGui_ImplWin32_WndProcHandler(window_, message, wParam, lParam)) {
        return true;
    }

    switch (message) {
    case kTrayCallbackMessage:
        if (lParam == WM_RBUTTONUP || lParam == WM_CONTEXTMENU) {
            POINT cursor{};
            if (!GetCursorPos(&cursor)) {
                return 0;
            }
            HMENU menu = CreatePopupMenu();
            if (menu == nullptr) {
                return 0;
            }
            AppendMenuW(menu, MF_STRING, kTrayCommandOpenMain, L"打开主界面");
            AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
            AppendMenuW(menu, MF_STRING, kTrayCommandClose, L"关闭");
            SetForegroundWindow(window_);
            const UINT command = TrackPopupMenu(
                menu,
                TPM_RIGHTBUTTON | TPM_RETURNCMD | TPM_NONOTIFY,
                cursor.x, cursor.y, 0, window_, nullptr);
            DestroyMenu(menu);
            if (command == kTrayCommandOpenMain) {
                open_main_window_requested_ = true;
                ShowWindow(window_, SW_RESTORE);
                SetForegroundWindow(window_);
            } else if (command == kTrayCommandClose) {
                requestClose();
            }
            PostMessageW(window_, WM_NULL, 0, 0);
            return 0;
        }
        break;
    case WM_ENTERSIZEMOVE:
        in_size_move_ = true;
        clearEdgeDock(true);
        return 0;
    case WM_EXITSIZEMOVE:
        in_size_move_ = false;
        snapToEdgeIfNeeded();
        return 0;
    case WM_NCCALCSIZE:
        if (wParam == TRUE) return 0;
        break;
    case WM_NCHITTEST:
        return hitTest(lParam);
    case WM_GETMINMAXINFO: {
        auto* info = reinterpret_cast<MINMAXINFO*>(lParam);
        info->ptMinTrackSize = mode_ == WindowMode::Home
            ? POINT{860, 560}
            : POINT{360, 420};
        if (mode_ == WindowMode::Home) {
            MONITORINFO monitor_info{sizeof(monitor_info)};
            GetMonitorInfoW(MonitorFromWindow(window_, MONITOR_DEFAULTTONEAREST), &monitor_info);
            info->ptMaxPosition.x = monitor_info.rcWork.left - monitor_info.rcMonitor.left;
            info->ptMaxPosition.y = monitor_info.rcWork.top - monitor_info.rcMonitor.top;
            info->ptMaxSize.x = monitor_info.rcWork.right - monitor_info.rcWork.left;
            info->ptMaxSize.y = monitor_info.rcWork.bottom - monitor_info.rcWork.top;
        }
        return 0;
    }
    case WM_DPICHANGED: {
        const RECT* suggested = reinterpret_cast<const RECT*>(lParam);
        SetWindowPos(
            window_, nullptr, suggested->left, suggested->top,
            suggested->right - suggested->left,
            suggested->bottom - suggested->top,
            SWP_NOZORDER | SWP_NOACTIVATE);
        return 0;
    }
    case WM_SIZE:
        if (wParam != SIZE_MINIMIZED) {
            resize_event_ = {
                static_cast<unsigned int>(LOWORD(lParam)),
                static_cast<unsigned int>(HIWORD(lParam)),
                true,
            };
        }
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_NCLBUTTONDBLCLK:
        if (wParam == HTCAPTION) {
            if (minimal_mode_) {
                minimal_mode_exit_requested_ = true;
            }
            return 0;
        }
        break;
    case WM_SYSCOMMAND:
        if ((wParam & 0xfff0) == SC_KEYMENU) return 0;
        break;
    case WM_CLOSE:
        DestroyWindow(window_);
        window_ = nullptr;
        return 0;
    case WM_DESTROY:
        setTrayIconVisible(false);
        PostQuitMessage(0);
        return 0;
    default:
        break;
    }
    return DefWindowProcW(window_, message, wParam, lParam);
}

LRESULT Win32Window::hitTest(LPARAM lParam) const {
    if (edge_dock_collapsed_) {
        return HTCLIENT;
    }
    POINT cursor{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
    ScreenToClient(window_, &cursor);
    RECT client{};
    GetClientRect(window_, &client);

    if (!IsZoomed(window_)) {
        const bool left = cursor.x < kResizeBorder;
        const bool right = cursor.x >= client.right - kResizeBorder;
        const bool top = cursor.y < kResizeBorder;
        const bool bottom = cursor.y >= client.bottom - kResizeBorder;
        if (top && left) return HTTOPLEFT;
        if (top && right) return HTTOPRIGHT;
        if (bottom && left) return HTBOTTOMLEFT;
        if (bottom && right) return HTBOTTOMRIGHT;
        if (left) return HTLEFT;
        if (right) return HTRIGHT;
        if (top) return HTTOP;
        if (bottom) return HTBOTTOM;
    }

    const bool popup_open = ImGui::GetCurrentContext() != nullptr &&
        ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId);
    if (minimal_mode_ && !popup_open &&
        cursor.y < kMinimalDragBarBottom) {
        return HTCAPTION;
    }
    const int control_width = 220;
    if (!minimal_mode_ && !popup_open && cursor.y < kTitleBarHeight &&
        cursor.x < client.right - control_width) {
        return HTCAPTION;
    }
    return HTCLIENT;
}

} // namespace focustodo

#endif
