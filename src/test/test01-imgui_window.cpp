#ifdef _WIN32

#include <windows.h>
#include <windowsx.h>
#include <d3d11.h>
#include <dcomp.h>
#include <dxgi1_2.h>

#include "imgui.h"
#include "imgui_internal.h"
#include "imgui_impl_dx11.h"
#include "imgui_impl_win32.h"

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(
    HWND window, UINT message, WPARAM w_param, LPARAM l_param);

namespace {

constexpr wchar_t kWindowClassName[] = L"FocusToDo.TransparentDockingTest";
constexpr float kTitleBarHeight = 42.0f;
constexpr int kResizeBorder = 8;
int g_panel_opacity_percent = 68;

float PanelOpacity() {
    return static_cast<float>(g_panel_opacity_percent) / 100.0f;
}

ID3D11Device* g_device = nullptr;
ID3D11DeviceContext* g_device_context = nullptr;
IDXGISwapChain1* g_swap_chain = nullptr;
ID3D11RenderTargetView* g_render_target = nullptr;
IDCompositionDevice* g_composition_device = nullptr;
IDCompositionTarget* g_composition_target = nullptr;
IDCompositionVisual* g_composition_visual = nullptr;

template <typename T>
void SafeRelease(T*& object) {
    if (object != nullptr) {
        object->Release();
        object = nullptr;
    }
}

bool CreateRenderTarget() {
    ID3D11Texture2D* back_buffer = nullptr;
    const HRESULT result = g_swap_chain->GetBuffer(0, IID_PPV_ARGS(&back_buffer));
    if (FAILED(result)) {
        return false;
    }

    const HRESULT view_result =
        g_device->CreateRenderTargetView(back_buffer, nullptr, &g_render_target);
    back_buffer->Release();
    return SUCCEEDED(view_result);
}

void CleanupRenderTarget() {
    SafeRelease(g_render_target);
}

bool CreateDeviceAndCompositionSwapChain(HWND window) {
    constexpr D3D_FEATURE_LEVEL feature_levels[] = {
        D3D_FEATURE_LEVEL_11_0,
        D3D_FEATURE_LEVEL_10_0,
    };
    D3D_FEATURE_LEVEL selected_feature_level{};

    UINT device_flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
#ifdef _DEBUG
    device_flags |= D3D11_CREATE_DEVICE_DEBUG;
#endif

    HRESULT result = D3D11CreateDevice(
        nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, device_flags,
        feature_levels, ARRAYSIZE(feature_levels), D3D11_SDK_VERSION,
        &g_device, &selected_feature_level, &g_device_context);

#ifdef _DEBUG
    // 没有安装图形调试层时，使用普通设备重试。
    if (result == DXGI_ERROR_SDK_COMPONENT_MISSING) {
        device_flags &= ~D3D11_CREATE_DEVICE_DEBUG;
        result = D3D11CreateDevice(
            nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, device_flags,
            feature_levels, ARRAYSIZE(feature_levels), D3D11_SDK_VERSION,
            &g_device, &selected_feature_level, &g_device_context);
    }
#endif

    if (FAILED(result)) {
        return false;
    }

    IDXGIDevice* dxgi_device = nullptr;
    IDXGIAdapter* dxgi_adapter = nullptr;
    IDXGIFactory2* dxgi_factory = nullptr;

    result = g_device->QueryInterface(IID_PPV_ARGS(&dxgi_device));
    if (SUCCEEDED(result)) {
        result = dxgi_device->GetAdapter(&dxgi_adapter);
    }
    if (SUCCEEDED(result)) {
        result = dxgi_adapter->GetParent(IID_PPV_ARGS(&dxgi_factory));
    }

    if (SUCCEEDED(result)) {
        RECT client_rect{};
        GetClientRect(window, &client_rect);

        DXGI_SWAP_CHAIN_DESC1 swap_chain_desc{};
        swap_chain_desc.Width = static_cast<UINT>(client_rect.right - client_rect.left);
        swap_chain_desc.Height = static_cast<UINT>(client_rect.bottom - client_rect.top);
        swap_chain_desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        swap_chain_desc.SampleDesc.Count = 1;
        swap_chain_desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        swap_chain_desc.BufferCount = 2;
        swap_chain_desc.Scaling = DXGI_SCALING_STRETCH;
        swap_chain_desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
        swap_chain_desc.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;

        result = dxgi_factory->CreateSwapChainForComposition(
            g_device, &swap_chain_desc, nullptr, &g_swap_chain);
    }

    if (SUCCEEDED(result)) {
        result = DCompositionCreateDevice(
            dxgi_device, IID_PPV_ARGS(&g_composition_device));
    }
    if (SUCCEEDED(result)) {
        result = g_composition_device->CreateTargetForHwnd(
            window, TRUE, &g_composition_target);
    }
    if (SUCCEEDED(result)) {
        result = g_composition_device->CreateVisual(&g_composition_visual);
    }
    if (SUCCEEDED(result)) {
        result = g_composition_visual->SetContent(g_swap_chain);
    }
    if (SUCCEEDED(result)) {
        result = g_composition_target->SetRoot(g_composition_visual);
    }
    if (SUCCEEDED(result)) {
        result = g_composition_device->Commit();
    }

    SafeRelease(dxgi_factory);
    SafeRelease(dxgi_adapter);
    SafeRelease(dxgi_device);

    return SUCCEEDED(result) && CreateRenderTarget();
}

void CleanupDevice() {
    CleanupRenderTarget();
    SafeRelease(g_composition_visual);
    SafeRelease(g_composition_target);
    SafeRelease(g_composition_device);
    SafeRelease(g_swap_chain);
    SafeRelease(g_device_context);
    SafeRelease(g_device);
}

void ResizeSwapChain(UINT width, UINT height) {
    if (g_swap_chain == nullptr || width == 0 || height == 0) {
        return;
    }

    CleanupRenderTarget();
    if (SUCCEEDED(g_swap_chain->ResizeBuffers(
            0, width, height, DXGI_FORMAT_UNKNOWN, 0))) {
        CreateRenderTarget();
    }
}

void ApplyDarkTransparentTheme() {
    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 8.0f;
    style.ChildRounding = 6.0f;
    style.FrameRounding = 5.0f;
    style.TabRounding = 5.0f;
    style.WindowBorderSize = 0.0f;
    style.Colors[ImGuiCol_WindowBg] = ImVec4(0.055f, 0.065f, 0.085f, PanelOpacity());
    style.Colors[ImGuiCol_ChildBg] = ImVec4(0.055f, 0.065f, 0.085f, PanelOpacity());
    style.Colors[ImGuiCol_TitleBg].w = 0.82f;
    style.Colors[ImGuiCol_TitleBgActive].w = 0.82f;
    style.Colors[ImGuiCol_Tab].w = 0.82f;
    style.Colors[ImGuiCol_TabHovered].w = 0.92f;
    style.Colors[ImGuiCol_TabSelected].w = 0.88f;
    style.Colors[ImGuiCol_DockingEmptyBg] = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
}

void BuildInitialDockLayout(ImGuiID dockspace_id, const ImVec2& size) {
    ImGui::DockBuilderRemoveNode(dockspace_id);
    ImGui::DockBuilderAddNode(
        dockspace_id, ImGuiDockNodeFlags_DockSpace | ImGuiDockNodeFlags_PassthruCentralNode);
    ImGui::DockBuilderSetNodeSize(dockspace_id, size);

    ImGuiID center_id = dockspace_id;
    ImGuiID left_id = 0;
    ImGuiID bottom_id = 0;
    ImGui::DockBuilderSplitNode(
        center_id, ImGuiDir_Left, 0.27f, &left_id, &center_id);
    ImGui::DockBuilderSplitNode(
        center_id, ImGuiDir_Down, 0.30f, &bottom_id, &center_id);

    ImGui::DockBuilderDockWindow("任务树", left_id);
    // 中央节点保持为空，配合 PassthruCentralNode 直观看到桌面透明区域。
    ImGui::DockBuilderDockWindow("今日统计", bottom_id);
    ImGui::DockBuilderFinish(dockspace_id);
}

void DrawTitleBar(HWND window) {
    const ImVec2 window_pos = ImGui::GetWindowPos();
    const float width = ImGui::GetWindowWidth();
    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    draw_list->AddRectFilled(
        window_pos,
        ImVec2(window_pos.x + width, window_pos.y + kTitleBarHeight),
        IM_COL32(18, 22, 30, 198));
    draw_list->AddLine(
        ImVec2(window_pos.x, window_pos.y + kTitleBarHeight),
        ImVec2(window_pos.x + width, window_pos.y + kTitleBarHeight),
        IM_COL32(90, 100, 120, 90));

    ImGui::SetCursorPos(ImVec2(14.0f, 11.0f));
    ImGui::TextUnformatted("FocusToDo · Docking Window");

    constexpr float button_width = 34.0f;
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 4.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.0f, 5.0f));
    ImGui::SetCursorPos(ImVec2(width - button_width * 3.0f - 8.0f, 6.0f));
    if (ImGui::Button("—", ImVec2(button_width, 28.0f))) {
        ShowWindow(window, SW_MINIMIZE);
    }
    ImGui::SameLine(0.0f, 2.0f);
    if (ImGui::Button(IsZoomed(window) ? "❐" : "□", ImVec2(button_width, 28.0f))) {
        ShowWindow(window, IsZoomed(window) ? SW_RESTORE : SW_MAXIMIZE);
    }
    ImGui::SameLine(0.0f, 2.0f);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.85f, 0.20f, 0.22f, 1.0f));
    if (ImGui::Button("×", ImVec2(button_width, 28.0f))) {
        PostMessageW(window, WM_CLOSE, 0, 0);
    }
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(2);
}

void DrawDockingHost(HWND window) {
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->Pos);
    ImGui::SetNextWindowSize(viewport->Size);
    ImGui::SetNextWindowViewport(viewport->ID);
    ImGui::SetNextWindowBgAlpha(0.0f);

    constexpr ImGuiWindowFlags host_flags =
        ImGuiWindowFlags_NoDocking |
        ImGuiWindowFlags_NoTitleBar |
        ImGuiWindowFlags_NoCollapse |
        ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoBringToFrontOnFocus |
        ImGuiWindowFlags_NoNavFocus |
        ImGuiWindowFlags_NoBackground;

    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::Begin("##FocusToDoDockHost", nullptr, host_flags);
    ImGui::PopStyleVar(3);

    DrawTitleBar(window);
    ImGui::SetCursorPos(ImVec2(0.0f, kTitleBarHeight));
    const ImVec2 dock_size(
        ImGui::GetContentRegionAvail().x,
        ImGui::GetWindowSize().y - kTitleBarHeight);
    const ImGuiID dockspace_id = ImGui::GetID("FocusToDoDockSpace");

    static bool layout_initialized = false;
    if (!layout_initialized && dock_size.x > 0.0f && dock_size.y > 0.0f) {
        BuildInitialDockLayout(dockspace_id, dock_size);
        layout_initialized = true;
    }

    ImGui::DockSpace(
        dockspace_id, dock_size,
        ImGuiDockNodeFlags_PassthruCentralNode);
    ImGui::End();
}

void DrawTestPanels() {
    ImGui::SetNextWindowBgAlpha(PanelOpacity());
    ImGui::Begin("任务树");
    ImGui::TextUnformatted("收集箱");
    if (ImGui::TreeNodeEx("FocusToDo 开发", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::BulletText("实现无边框窗口");
        ImGui::BulletText("验证透明背景");
        ImGui::BulletText("接入 Docking 布局");
        ImGui::TreePop();
    }
    ImGui::End();

    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(
        ImVec2(viewport->Pos.x + viewport->Size.x * 0.42f,
               viewport->Pos.y + viewport->Size.y * 0.24f),
        ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(430.0f, 210.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowBgAlpha(PanelOpacity());
    ImGui::Begin("专注面板");
    static int focus_minutes = 25;
    static bool running = false;
    ImGui::TextUnformatted("当前任务：实现透明 Docking 窗口");
    ImGui::SliderInt("专注时长", &focus_minutes, 5, 90, "%d 分钟");
    if (ImGui::Button(running ? "暂停" : "开始专注", ImVec2(130.0f, 36.0f))) {
        running = !running;
    }
    ImGui::SameLine();
    ImGui::TextDisabled("Docking 已启用，可拖动标签重新布局");
    ImGui::SliderInt("面板不透明度", &g_panel_opacity_percent, 5, 100, "%d%%");
    ImGui::End();

    ImGui::SetNextWindowBgAlpha(PanelOpacity());
    ImGui::Begin("今日统计");
    ImGui::Text("今日完成：%d", 6);
    ImGui::SameLine(0.0f, 30.0f);
    ImGui::Text("专注次数：%d", 3);
    ImGui::SameLine(0.0f, 30.0f);
    ImGui::Text("累计专注：%s", "75 分钟");
    ImGui::ProgressBar(0.68f, ImVec2(-1.0f, 0.0f), "今日计划 68%");
    ImGui::End();
}

LRESULT HitTestBorderlessWindow(HWND window, LPARAM l_param) {
    POINT cursor{GET_X_LPARAM(l_param), GET_Y_LPARAM(l_param)};
    ScreenToClient(window, &cursor);

    RECT client_rect{};
    GetClientRect(window, &client_rect);
    const int width = client_rect.right;
    const int height = client_rect.bottom;

    if (!IsZoomed(window)) {
        const bool left = cursor.x < kResizeBorder;
        const bool right = cursor.x >= width - kResizeBorder;
        const bool top = cursor.y < kResizeBorder;
        const bool bottom = cursor.y >= height - kResizeBorder;

        if (top && left) return HTTOPLEFT;
        if (top && right) return HTTOPRIGHT;
        if (bottom && left) return HTBOTTOMLEFT;
        if (bottom && right) return HTBOTTOMRIGHT;
        if (left) return HTLEFT;
        if (right) return HTRIGHT;
        if (top) return HTTOP;
        if (bottom) return HTBOTTOM;
    }

    // 右侧保留给最小化、最大化和关闭按钮。
    if (cursor.y < static_cast<int>(kTitleBarHeight) && cursor.x < width - 120) {
        return HTCAPTION;
    }
    return HTCLIENT;
}

LRESULT WINAPI WindowProc(HWND window, UINT message, WPARAM w_param, LPARAM l_param) {
    if (ImGui_ImplWin32_WndProcHandler(window, message, w_param, l_param)) {
        return true;
    }

    switch (message) {
    case WM_NCCALCSIZE:
        if (w_param == TRUE) {
            return 0;
        }
        break;
    case WM_NCHITTEST:
        return HitTestBorderlessWindow(window, l_param);
    case WM_GETMINMAXINFO: {
        const HMONITOR monitor = MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST);
        MONITORINFO monitor_info{sizeof(monitor_info)};
        if (GetMonitorInfoW(monitor, &monitor_info)) {
            auto* info = reinterpret_cast<MINMAXINFO*>(l_param);
            info->ptMaxPosition.x = monitor_info.rcWork.left - monitor_info.rcMonitor.left;
            info->ptMaxPosition.y = monitor_info.rcWork.top - monitor_info.rcMonitor.top;
            info->ptMaxSize.x = monitor_info.rcWork.right - monitor_info.rcWork.left;
            info->ptMaxSize.y = monitor_info.rcWork.bottom - monitor_info.rcWork.top;
            info->ptMinTrackSize = POINT{720, 480};
        }
        return 0;
    }
    case WM_DPICHANGED: {
        const RECT* suggested = reinterpret_cast<const RECT*>(l_param);
        SetWindowPos(
            window, nullptr, suggested->left, suggested->top,
            suggested->right - suggested->left,
            suggested->bottom - suggested->top,
            SWP_NOZORDER | SWP_NOACTIVATE);
        return 0;
    }
    case WM_SIZE:
        if (w_param != SIZE_MINIMIZED) {
            ResizeSwapChain(LOWORD(l_param), HIWORD(l_param));
        }
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_SYSCOMMAND:
        if ((w_param & 0xfff0) == SC_KEYMENU) {
            return 0;
        }
        break;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    default:
        break;
    }
    return DefWindowProcW(window, message, w_param, l_param);
}

} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show_command) {
    ImGui_ImplWin32_EnableDpiAwareness();

    WNDCLASSEXW window_class{};
    window_class.cbSize = sizeof(window_class);
    window_class.style = CS_OWNDC;
    window_class.lpfnWndProc = WindowProc;
    window_class.hInstance = instance;
    window_class.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    window_class.lpszClassName = kWindowClassName;
    if (RegisterClassExW(&window_class) == 0) {
        return 1;
    }

    constexpr DWORD window_style =
        WS_POPUP | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX;
    constexpr DWORD extended_style =
        WS_EX_APPWINDOW | WS_EX_NOREDIRECTIONBITMAP;
    HWND window = CreateWindowExW(
        extended_style, kWindowClassName, L"FocusToDo",
        window_style, CW_USEDEFAULT, CW_USEDEFAULT, 1180, 760,
        nullptr, nullptr, instance, nullptr);

    if (window == nullptr || !CreateDeviceAndCompositionSwapChain(window)) {
        CleanupDevice();
        if (window != nullptr) {
            DestroyWindow(window);
        }
        UnregisterClassW(kWindowClassName, instance);
        return 2;
    }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.IniFilename = nullptr;

    io.Fonts->AddFontFromFileTTF(
        "C:/Windows/Fonts/msyh.ttc", 18.0f, nullptr,
        io.Fonts->GetGlyphRangesChineseSimplifiedCommon());
    ApplyDarkTransparentTheme();

    ImGui_ImplWin32_Init(window);
    ImGui_ImplDX11_Init(g_device, g_device_context);

    ShowWindow(window, show_command == 0 ? SW_SHOWDEFAULT : show_command);
    UpdateWindow(window);

    bool done = false;
    while (!done) {
        MSG message;
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
            if (message.message == WM_QUIT) {
                done = true;
            }
        }
        if (done) {
            break;
        }

        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        DrawDockingHost(window);
        DrawTestPanels();

        ImGui::Render();
        if (g_render_target != nullptr) {
            constexpr float transparent_clear[4] = {0.0f, 0.0f, 0.0f, 0.0f};
            g_device_context->OMSetRenderTargets(1, &g_render_target, nullptr);
            g_device_context->ClearRenderTargetView(g_render_target, transparent_clear);
            ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
            g_swap_chain->Present(1, 0);
        }
    }

    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    CleanupDevice();
    DestroyWindow(window);
    UnregisterClassW(kWindowClassName, instance);
    return 0;
}

#else

// 当前仓库尚未引入 ImGui GLFW/OpenGL 后端；Linux 实现应复用相同的
// Docking UI，并由 platform/linux 提供无边框和透明窗口适配。
int main() {
    return 0;
}

#endif
