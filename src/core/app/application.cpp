#include "app/application.h"

#include "app/app_state.h"
#include "service/node_service.h"
#include "storage/json_repository.h"
#include "ui/ui_root.h"

#include "imgui.h"

#ifdef _WIN32
#include "platform/windows/dx11_renderer.h"
#include "platform/windows/win32_window.h"
#endif

namespace focustodo {
namespace {

bool LoadApplicationFont(const AppState& state) {
    ImGuiIO& io = ImGui::GetIO();
    io.Fonts->Clear();

    ImFontGlyphRangesBuilder builder;
    builder.AddRanges(io.Fonts->GetGlyphRangesChineseSimplifiedCommon());
    builder.AddText(u8"雏形设置透明度黑色白色项目任务进行中已完成子任务自动计算简单加入收集箱窗口切换锚点左右上下居中极简模式默认置顶");
    builder.AddText(u8"●＋…—□×→↔）");
    ImVector<ImWchar> ranges;
    builder.BuildRanges(&ranges);

    ImFontConfig config;
    config.OversampleH = 1;
    config.OversampleV = 1;
    ImFont* font = io.Fonts->AddFontFromFileTTF(
        "C:/Windows/Fonts/msyh.ttc", state.fontSize, &config, ranges.Data);
    if (font == nullptr) {
        io.Fonts->AddFontDefault();
    }
    return io.Fonts->Build();
}

} // namespace

int Application::run() {
#ifdef _WIN32
    Win32Window window;
    Dx11Renderer renderer;
    if (!window.create() || !renderer.initialize(window)) {
        return 1;
    }

    NodeService node_service;
    JsonRepository repository;
    std::vector<Node> loaded_nodes;
    if (repository.load(loaded_nodes)) {
        node_service.replace(std::move(loaded_nodes));
    } else {
        node_service.createSeedData();
        repository.save(node_service.nodes());
    }
    AppState state;
    repository.loadSettings(state);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.IniFilename = nullptr;

    LoadApplicationFont(state);

    UiRoot ui;
    ui.initializeTheme(state.themeStyle);
    if (!window.initializeImGuiBackend() || !renderer.initializeImGuiBackend()) {
        ImGui::DestroyContext();
        return 2;
    }

    if (state.windowMode == WindowMode::Desktop) {
        state.alwaysOnTopBeforeMinimal =
            state.desktopDefaultAlwaysOnTop;
        state.desktopAlwaysOnTop =
            state.desktopMinimal && state.minimalAutoAlwaysOnTop
            ? true
            : state.desktopDefaultAlwaysOnTop;
        window.setAlwaysOnTop(state.desktopAlwaysOnTop);
        window.setMode(state.windowMode, state.windowAnchor);
        window.setMinimalMode(state.desktopMinimal);
    }
    window.show();

    while (window.pollEvents()) {
        if (window.takeMinimalModeExitRequest()) {
            state.desktopMinimal = false;
            window.setMinimalMode(false);
            if (state.minimalAutoAlwaysOnTop) {
                state.desktopAlwaysOnTop = state.alwaysOnTopBeforeMinimal;
                window.setAlwaysOnTop(state.desktopAlwaysOnTop);
            }
            repository.saveSettings(state);
        }
        const ResizeEvent resize = window.takeResizeEvent();
        if (resize.pending) {
            renderer.resize(resize.width, resize.height);
        }

        renderer.newImGuiFrame();
        window.newImGuiFrame();
        ImGui::NewFrame();

        UiActions actions = ui.render(state, node_service);
        if (actions.switchMode) {
            state.windowMode = actions.targetMode;
            window.setMode(state.windowMode, state.windowAnchor);
            actions.settingsChanged = true;
        }
        if (actions.topMostChanged) {
            window.setAlwaysOnTop(state.desktopAlwaysOnTop);
        }
        if (actions.minimalModeChanged) {
            window.setMinimalMode(state.desktopMinimal);
            actions.settingsChanged = true;
        }
        switch (actions.windowAction) {
        case WindowAction::Minimize: window.minimize(); break;
        case WindowAction::MaximizeOrRestore: window.maximizeOrRestore(); break;
        case WindowAction::Close: window.requestClose(); break;
        default: break;
        }
        if (actions.settingsChanged) {
            repository.saveSettings(state);
        }

        ImGui::Render();
        renderer.render(ImGui::GetDrawData(), ClearColor{0.0f, 0.0f, 0.0f, 0.0f});
        if (!actions.moveNodeId.empty() &&
            node_service.moveNode(
                actions.moveNodeId, actions.moveParentId,
                actions.moveRelativeSiblingId, actions.moveAfterSibling)) {
            state.selectedNodeId = actions.moveNodeId;
            actions.dataChanged = true;
        }
        if (actions.dataChanged) {
            repository.save(node_service.nodes());
        }
        if (actions.fontChanged && LoadApplicationFont(state)) {
            renderer.rebuildFonts();
        }
    }

    repository.save(node_service.nodes());
    repository.saveSettings(state);
    renderer.shutdownImGuiBackend();
    window.shutdownImGuiBackend();
    ImGui::DestroyContext();
    return 0;
#else
    // Linux 平台适配器将在 GLFW/OpenGL 后端引入后接入相同的 Application 主循环。
    return 3;
#endif
}

} // namespace focustodo
