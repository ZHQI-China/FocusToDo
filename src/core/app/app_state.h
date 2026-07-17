#pragma once

#include <string>

namespace focustodo {

enum class WindowMode {
    Home,
    Desktop,
};

enum class WindowAction {
    None,
    Minimize,
    MaximizeOrRestore,
    Close,
};

enum class ThemeStyle {
    Dark,
    Light,
};

enum class WindowAnchor {
    TopLeft,
    TopRight,
    BottomLeft,
    BottomRight,
    Center,
};

struct AppState {
    WindowMode windowMode = WindowMode::Home;
    std::string selectedNodeId;
    std::string searchText;
    bool desktopAlwaysOnTop = false;
    bool desktopDefaultAlwaysOnTop = true;
    bool minimalAutoAlwaysOnTop = true;
    bool alwaysOnTopBeforeMinimal = false;
    bool desktopMinimal = false;
    int panelOpacityPercent = 88;
    ThemeStyle themeStyle = ThemeStyle::Dark;
    WindowAnchor windowAnchor = WindowAnchor::TopRight;
    float fontSize = 24.0f;
    bool showHoverHelp = false;
    bool showTags = true;
};

struct UiActions {
    WindowAction windowAction = WindowAction::None;
    bool switchMode = false;
    WindowMode targetMode = WindowMode::Home;
    bool topMostChanged = false;
    bool minimalModeChanged = false;
    bool dataChanged = false;
    bool settingsChanged = false;
    bool fontChanged = false;
};

} // namespace focustodo
