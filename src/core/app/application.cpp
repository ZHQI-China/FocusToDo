#include "app/application.h"

#include "app/app_state.h"
#include "service/node_service.h"
#include "storage/font_character_repository.h"
#include "storage/json_repository.h"
#include "ui/ui_root.h"

#include "imgui.h"
#include "implot.h"

#include <algorithm>
#include <string>
#include <vector>

#ifdef _WIN32
#include "platform/windows/dx11_renderer.h"
#include "platform/windows/win32_window.h"
#endif

namespace focustodo {
namespace {

bool LoadApplicationFont(
    const AppState& state,
    const std::string& preloadedCharacters) {
    ImGuiIO& io = ImGui::GetIO();
    io.Fonts->Clear();

    ImFontGlyphRangesBuilder builder;
    builder.AddRanges(io.Fonts->GetGlyphRangesChineseSimplifiedCommon());
    builder.AddText(preloadedCharacters.c_str());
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

int DecodeUtf8Character(
    const char* text, const char* end, unsigned int& codepoint) {
    if (text >= end) {
        return 0;
    }
    const unsigned char first =
        static_cast<unsigned char>(*text);
    if (first < 0x80) {
        codepoint = first;
        return 1;
    }

    int length = 0;
    unsigned int value = 0;
    if ((first & 0xe0) == 0xc0) {
        length = 2;
        value = first & 0x1f;
    } else if ((first & 0xf0) == 0xe0) {
        length = 3;
        value = first & 0x0f;
    } else if ((first & 0xf8) == 0xf0) {
        length = 4;
        value = first & 0x07;
    } else {
        codepoint = 0xfffd;
        return 1;
    }
    if (text + length > end) {
        codepoint = 0xfffd;
        return 1;
    }
    for (int index = 1; index < length; ++index) {
        const unsigned char continuation =
            static_cast<unsigned char>(text[index]);
        if ((continuation & 0xc0) != 0x80) {
            codepoint = 0xfffd;
            return 1;
        }
        value = (value << 6) | (continuation & 0x3f);
    }
    codepoint = value;
    return length;
}

std::string EncodeUtf8Character(unsigned int codepoint) {
    std::string encoded;
    if (codepoint < 0x80) {
        encoded.push_back(static_cast<char>(codepoint));
    } else if (codepoint < 0x800) {
        encoded.push_back(
            static_cast<char>(0xc0 | (codepoint >> 6)));
        encoded.push_back(
            static_cast<char>(0x80 | (codepoint & 0x3f)));
    } else if (codepoint < 0x10000) {
        encoded.push_back(
            static_cast<char>(0xe0 | (codepoint >> 12)));
        encoded.push_back(
            static_cast<char>(
                0x80 | ((codepoint >> 6) & 0x3f)));
        encoded.push_back(
            static_cast<char>(0x80 | (codepoint & 0x3f)));
    } else {
        encoded.push_back(
            static_cast<char>(0xf0 | (codepoint >> 18)));
        encoded.push_back(
            static_cast<char>(
                0x80 | ((codepoint >> 12) & 0x3f)));
        encoded.push_back(
            static_cast<char>(
                0x80 | ((codepoint >> 6) & 0x3f)));
        encoded.push_back(
            static_cast<char>(0x80 | (codepoint & 0x3f)));
    }
    return encoded;
}

void CollectMissingCharacters(
    const std::string& text, ImFont& font,
    const std::string& knownCharacters,
    std::string& missingCharacters) {
    const char* cursor = text.data();
    const char* end = cursor + text.size();
    while (cursor < end) {
        unsigned int codepoint = 0;
        const int length =
            DecodeUtf8Character(cursor, end, codepoint);
        if (length <= 0) {
            break;
        }
        const std::string encoded(cursor, length);
        const bool non_ascii = codepoint >= 0x80;
        const bool already_known =
            knownCharacters.find(encoded) != std::string::npos ||
            missingCharacters.find(encoded) != std::string::npos;
        const bool glyph_missing =
            codepoint > 0xffff ||
            font.FindGlyphNoFallback(
                static_cast<ImWchar>(codepoint)) == nullptr;
        if (non_ascii && !already_known && glyph_missing) {
            missingCharacters += encoded;
        }
        cursor += length;
    }
}

std::string FindMissingCharacters(
    const NodeService& nodeService, const AppState& state,
    const ImGuiIO& io, ImFont& font,
    const std::string& knownCharacters) {
    std::string missing;
    for (const Node& node : nodeService.nodes()) {
        CollectMissingCharacters(
            node.title, font, knownCharacters, missing);
        for (const std::string& tag : node.tags) {
            CollectMissingCharacters(
                tag, font, knownCharacters, missing);
        }
    }
    CollectMissingCharacters(
        state.searchText, font, knownCharacters, missing);
    for (const auto& [tag, color] : state.tagColors) {
        (void)color;
        CollectMissingCharacters(
            tag, font, knownCharacters, missing);
    }
    for (const ImWchar codepoint : io.InputQueueCharacters) {
        CollectMissingCharacters(
            EncodeUtf8Character(codepoint), font,
            knownCharacters, missing);
    }
    return missing;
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
    FontCharacterRepository font_characters(
        repository.dataPath().parent_path());
    font_characters.ensureExists();
    std::string preloaded_characters =
        font_characters.load();

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImPlot::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.IniFilename = nullptr;

    LoadApplicationFont(state, preloaded_characters);

    UiRoot ui;
    ui.initializeTheme(state.themeStyle);
    if (!window.initializeImGuiBackend() || !renderer.initializeImGuiBackend()) {
        ImPlot::DestroyContext();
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
        if (window.takeOpenMainWindowRequest()) {
            state.windowMode = WindowMode::Home;
            state.desktopMinimal = false;
            window.setMinimalMode(false);
            window.setMode(state.windowMode, state.windowAnchor);
            repository.saveSettings(state);
        }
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

        bool font_characters_changed = false;
        const std::string missing_characters =
            FindMissingCharacters(
                node_service, state, io, *ImGui::GetFont(),
                preloaded_characters);
        if (!missing_characters.empty() &&
            font_characters.append(missing_characters)) {
            preloaded_characters += missing_characters;
            font_characters_changed = true;
        }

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
        if ((actions.fontChanged || font_characters_changed) &&
            LoadApplicationFont(state, preloaded_characters)) {
            renderer.rebuildFonts();
        }
    }

    node_service.pauseAllTimers();
    repository.save(node_service.nodes());
    repository.saveSettings(state);
    renderer.shutdownImGuiBackend();
    window.shutdownImGuiBackend();
    ImPlot::DestroyContext();
    ImGui::DestroyContext();
    return 0;
#else
    // Linux 平台适配器将在 GLFW/OpenGL 后端引入后接入相同的 Application 主循环。
    return 3;
#endif
}

} // namespace focustodo
