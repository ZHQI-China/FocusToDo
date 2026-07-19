#include "storage/json_repository.h"

#include <nlohmann/json.hpp>

#include <cstdlib>
#include <fstream>
#include <algorithm>
#include <array>

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#elif defined(__linux__)
#include <unistd.h>
#endif

namespace focustodo {
namespace {

std::string ToString(NodeType type) {
    switch (type) {
    case NodeType::Project: return "project";
    case NodeType::Task: return "task";
    default: return "note";
    }
}

NodeType NodeTypeFromString(const std::string& value) {
    if (value == "project") return NodeType::Project;
    if (value == "task") return NodeType::Task;
    return NodeType::Note;
}

std::string ToString(TaskStatus status) {
    switch (status) {
    case TaskStatus::Todo: return "todo";
    case TaskStatus::Doing: return "doing";
    case TaskStatus::Done: return "done";
    default: return "none";
    }
}

TaskStatus TaskStatusFromString(const std::string& value) {
    if (value == "todo") return TaskStatus::Todo;
    if (value == "doing") return TaskStatus::Doing;
    if (value == "review") return TaskStatus::Doing;
    if (value == "done") return TaskStatus::Done;
    return TaskStatus::None;
}

std::string ToString(WindowAnchor anchor) {
    switch (anchor) {
    case WindowAnchor::TopLeft: return "top-left";
    case WindowAnchor::BottomLeft: return "bottom-left";
    case WindowAnchor::BottomRight: return "bottom-right";
    case WindowAnchor::Center: return "center";
    default: return "top-right";
    }
}

WindowAnchor WindowAnchorFromString(const std::string& value) {
    if (value == "top-left") return WindowAnchor::TopLeft;
    if (value == "bottom-left") return WindowAnchor::BottomLeft;
    if (value == "bottom-right") return WindowAnchor::BottomRight;
    if (value == "center") return WindowAnchor::Center;
    return WindowAnchor::TopRight;
}

std::string ToString(WindowMode mode) {
    return mode == WindowMode::Desktop ? "desktop" : "home";
}

WindowMode WindowModeFromString(const std::string& value) {
    return value == "desktop" ? WindowMode::Desktop : WindowMode::Home;
}

std::filesystem::path ExecutableDirectory() {
#ifdef _WIN32
    std::array<wchar_t, 32768> path{};
    const DWORD length = GetModuleFileNameW(
        nullptr, path.data(), static_cast<DWORD>(path.size()));
    if (length > 0 && length < path.size()) {
        return std::filesystem::path(path.data()).parent_path();
    }
#elif defined(__linux__)
    std::array<char, 4096> path{};
    const ssize_t length = readlink("/proc/self/exe", path.data(), path.size() - 1);
    if (length > 0) {
        path[static_cast<std::size_t>(length)] = '\0';
        return std::filesystem::path(path.data()).parent_path();
    }
#endif
    return std::filesystem::current_path();
}

std::filesystem::path ApplicationDataDirectory() {
    return ExecutableDirectory() / "data";
}

} // namespace

JsonRepository::JsonRepository()
    : JsonRepository(ApplicationDataDirectory()) {}

JsonRepository::JsonRepository(
    std::filesystem::path applicationDataDirectory)
    : data_path_(applicationDataDirectory / "data.json"),
      settings_path_(applicationDataDirectory / "settings.json") {}

bool JsonRepository::load(std::vector<Node>& nodes) const {
    try {
        if (!std::filesystem::exists(data_path_)) {
            return false;
        }

        std::ifstream input(data_path_);
        nlohmann::json root;
        input >> root;
        if (root.at("version").get<int>() != 2) {
            return false;
        }

        std::vector<Node> loaded;
        for (const auto& item : root.at("nodes")) {
            Node node;
            node.id = item.at("id").get<std::string>();
            node.parentId = item.at("parentId").get<std::string>();
            node.title = item.at("title").get<std::string>();
            node.type = NodeTypeFromString(
                item.at("type").get<std::string>());
            node.status = TaskStatusFromString(
                item.at("status").get<std::string>());
            node.tags =
                item.at("tags").get<std::vector<std::string>>();
            node.createdAt = item.at("createdAt").get<Timestamp>();
            node.updatedAt = item.at("updatedAt").get<Timestamp>();
            node.completedAt =
                item.at("completedAt").get<Timestamp>();
            node.trackedMilliseconds =
                item.value("trackedMilliseconds", Timestamp{0});
            node.timerStartedAt =
                item.value("timerStartedAt", Timestamp{0});
            if (!node.id.empty()) {
                loaded.push_back(std::move(node));
            }
        }
        nodes = std::move(loaded);
        return !nodes.empty();
    } catch (...) {
        return false;
    }
}

bool JsonRepository::save(const std::vector<Node>& nodes) const {
    try {
        std::filesystem::create_directories(data_path_.parent_path());
        nlohmann::json root;
        root["version"] = 2;
        root["nodes"] = nlohmann::json::array();
        for (const Node& node : nodes) {
            root["nodes"].push_back({
                {"id", node.id},
                {"parentId", node.parentId},
                {"title", node.title},
                {"type", ToString(node.type)},
                {"status", ToString(node.status)},
                {"tags", node.tags},
                {"createdAt", node.createdAt},
                {"updatedAt", node.updatedAt},
                {"completedAt", node.completedAt},
                {"trackedMilliseconds", node.trackedMilliseconds},
                {"timerStartedAt", node.timerStartedAt},
            });
        }

        const std::filesystem::path temporary = data_path_.string() + ".tmp";
        {
            std::ofstream output(temporary, std::ios::trunc);
            output << root.dump(2);
        }
        std::error_code error;
        std::filesystem::remove(data_path_, error);
        std::filesystem::rename(temporary, data_path_);
        return true;
    } catch (...) {
        return false;
    }
}

bool JsonRepository::loadSettings(AppState& state) const {
    try {
        if (!std::filesystem::exists(settings_path_)) {
            return false;
        }
        std::ifstream input(settings_path_);
        nlohmann::json root;
        input >> root;
        state.panelOpacityPercent = std::clamp(
            root.value("panelOpacityPercent", state.panelOpacityPercent), 35, 100);
        state.themeStyle = root.value("theme", std::string("dark")) == "light"
            ? ThemeStyle::Light
            : ThemeStyle::Dark;
        state.windowAnchor = WindowAnchorFromString(
            root.value("windowAnchor", std::string("top-right")));
        state.windowMode = WindowModeFromString(
            root.value("windowMode", std::string("home")));
        state.desktopMinimal = root.value(
            "desktopMinimal", state.desktopMinimal);
        if (state.windowMode == WindowMode::Home) {
            state.desktopMinimal = false;
        }
        state.fontSize = std::clamp(
            root.value("fontSize", state.fontSize), 14.0f, 30.0f);
        state.showHoverHelp = root.value("showHoverHelp", state.showHoverHelp);
        state.showTags = root.value("showTags", state.showTags);
        state.showTaskTimers = root.value(
            "showTaskTimers", state.showTaskTimers);
        state.showVersionInfo = root.value(
            "showVersionInfo", state.showVersionInfo);
        state.desktopDefaultAlwaysOnTop = root.value(
            "desktopDefaultAlwaysOnTop", state.desktopDefaultAlwaysOnTop);
        state.minimalAutoAlwaysOnTop = root.value(
            "minimalAutoAlwaysOnTop", state.minimalAutoAlwaysOnTop);
        state.tagColors.clear();
        const auto colors = root.find("tagColors");
        if (colors != root.end() && colors->is_object()) {
            for (const auto& [tag, value] : colors->items()) {
                if (!value.is_array() || value.size() < 3) {
                    continue;
                }
                state.tagColors[tag] = {
                    std::clamp(value[0].get<float>(), 0.0f, 1.0f),
                    std::clamp(value[1].get<float>(), 0.0f, 1.0f),
                    std::clamp(value[2].get<float>(), 0.0f, 1.0f),
                };
            }
        }
        return true;
    } catch (...) {
        return false;
    }
}

bool JsonRepository::saveSettings(const AppState& state) const {
    try {
        std::filesystem::create_directories(settings_path_.parent_path());
        nlohmann::json root = {
            {"version", 1},
            {"panelOpacityPercent", state.panelOpacityPercent},
            {"theme", state.themeStyle == ThemeStyle::Light ? "light" : "dark"},
            {"windowAnchor", ToString(state.windowAnchor)},
            {"windowMode", ToString(state.windowMode)},
            {"desktopMinimal", state.desktopMinimal},
            {"fontSize", state.fontSize},
            {"showHoverHelp", state.showHoverHelp},
            {"showTags", state.showTags},
            {"showTaskTimers", state.showTaskTimers},
            {"showVersionInfo", state.showVersionInfo},
            {"desktopDefaultAlwaysOnTop", state.desktopDefaultAlwaysOnTop},
            {"minimalAutoAlwaysOnTop", state.minimalAutoAlwaysOnTop},
            {"tagColors", state.tagColors},
        };
        const std::filesystem::path temporary = settings_path_.string() + ".tmp";
        {
            std::ofstream output(temporary, std::ios::trunc);
            output << root.dump(2);
        }
        std::error_code error;
        std::filesystem::remove(settings_path_, error);
        std::filesystem::rename(temporary, settings_path_);
        return true;
    } catch (...) {
        return false;
    }
}

const std::filesystem::path& JsonRepository::dataPath() const {
    return data_path_;
}

} // namespace focustodo
