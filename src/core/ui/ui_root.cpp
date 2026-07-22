#include "ui/ui_root.h"

#include "app/version_info.h"
#include "imgui.h"
#include "implot.h"
#include "service/timeline_service.h"

#include <algorithm>
#include <cstdint>
#include <cmath>
#include <cstdio>
#include <set>
#include <utility>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#endif

namespace focustodo {
namespace {

constexpr float kTitleBarHeight = 56.0f;
constexpr float kNodeButtonSize = 27.0f;
constexpr float kResizeGutterHeight = 10.0f;
constexpr char kNodeDragPayload[] = "FOCUSTODO_NODE";
constexpr ImVec4 kAccent(0.32f, 0.42f, 0.96f, 1.0f);
constexpr ImVec4 kEditableStatusColor(0.66f, 0.48f, 0.96f, 1.0f);
constexpr ImVec4 kDerivedStatusColor(0.56f, 0.60f, 0.68f, 1.0f);
constexpr ImVec4 kCompletedStatusColor(0.18f, 0.92f, 0.40f, 1.0f);

void OpenExternalUrl(const char* url) {
#ifdef _WIN32
    ShellExecuteA(
        nullptr, "open", url, nullptr, nullptr, SW_SHOWNORMAL);
#else
    (void)url;
#endif
}

float NodeRowHeight() {
    return std::max(kNodeButtonSize, ImGui::GetFontSize() + 6.0f);
}

bool IsInternalTag(const std::string& tag) {
    return tag == "#project" || tag == "#inbox";
}

bool IsProtectedTag(const std::string& tag) {
    return IsInternalTag(tag) || tag == "#归档";
}

std::string NormalizeCustomTag(const char* value) {
    std::string tag = value != nullptr ? value : "";
    const std::size_t first = tag.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    const std::size_t last = tag.find_last_not_of(" \t\r\n");
    tag = tag.substr(first, last - first + 1);
    if (tag.front() != '#') tag.insert(tag.begin(), '#');
    return IsProtectedTag(tag) ? std::string{} : tag;
}

std::string TagDisplayName(const std::string& tag) {
    return !tag.empty() && tag.front() == '#' ? tag.substr(1) : tag;
}

ImVec4 DefaultTagColor(const std::string& tag) {
    std::uint32_t hash = 2166136261u;
    for (const unsigned char character : tag) {
        hash ^= character;
        hash *= 16777619u;
    }
    const float hue = static_cast<float>(hash % 360u) / 360.0f;
    float red = 0.0f;
    float green = 0.0f;
    float blue = 0.0f;
    ImGui::ColorConvertHSVtoRGB(hue, 0.56f, 0.88f, red, green, blue);
    return ImVec4(red, green, blue, 0.86f);
}

ImVec4 ResolveTagColor(const AppState& state, const std::string& tag) {
    const auto existing = state.tagColors.find(tag);
    if (existing == state.tagColors.end()) {
        return DefaultTagColor(tag);
    }
    return ImVec4(
        existing->second[0], existing->second[1],
        existing->second[2], 0.86f);
}

ImU32 TagTextColor(const ImVec4& background) {
    const float luminance =
        background.x * 0.299f +
        background.y * 0.587f +
        background.z * 0.114f;
    return luminance > 0.62f
        ? IM_COL32(24, 28, 38, 255)
        : IM_COL32(255, 255, 255, 255);
}

std::string FormatTrackedTime(Timestamp milliseconds) {
    const Timestamp total_seconds =
        std::max<Timestamp>(0, milliseconds) / 1000;
    const Timestamp hours = total_seconds / 3600;
    const Timestamp minutes = (total_seconds / 60) % 60;
    const Timestamp seconds = total_seconds % 60;
    std::array<char, 48> buffer{};
    std::snprintf(
        buffer.data(), buffer.size(),
        "[%02lld::%02lld::%02lld]",
        static_cast<long long>(hours),
        static_cast<long long>(minutes),
        static_cast<long long>(seconds));
    return buffer.data();
}

std::vector<std::string> TimelineAncestorTitles(
    const NodeService& nodeService, const std::string& nodeId) {
    std::vector<std::string> ancestors;
    std::vector<std::string> visited;
    const Node* current = nodeService.find(nodeId);
    while (current != nullptr && !current->parentId.empty()) {
        if (std::find(
                visited.begin(), visited.end(),
                current->parentId) != visited.end()) {
            break;
        }
        visited.push_back(current->parentId);
        current = nodeService.find(current->parentId);
        if (current != nullptr) {
            ancestors.push_back(current->title);
        }
    }
    std::reverse(ancestors.begin(), ancestors.end());
    return ancestors;
}

bool HasTimelineUpdate(const Node& node) {
    return node.updatedAt > node.createdAt &&
        node.updatedAt != node.completedAt;
}

std::string TimelineAttachedTime(
    Timestamp timestamp, Timestamp createdAt) {
    if (TimelineService::dayKey(timestamp) ==
        TimelineService::dayKey(createdAt)) {
        return TimelineService::timeLabel(timestamp);
    }
    const std::string day =
        TimelineService::dayKey(timestamp);
    return day.substr(5) + " " +
        TimelineService::timeLabel(timestamp);
}

enum class TitleIcon {
    Home,
    Desktop,
    Pin,
    Minimal,
    Settings,
    Minimize,
    Maximize,
    Close,
};

bool DrawTitleIconButton(
    const char* id, TitleIcon icon, const char* tooltip,
    bool active = false, bool danger = false) {
    constexpr float size = 42.0f;
    ImGui::InvisibleButton(id, ImVec2(size, size));
    const bool clicked = ImGui::IsItemClicked();
    const bool hovered = ImGui::IsItemHovered();
    const ImVec2 minimum = ImGui::GetItemRectMin();
    const ImVec2 maximum = ImGui::GetItemRectMax();
    const ImVec2 center(
        (minimum.x + maximum.x) * 0.5f,
        (minimum.y + maximum.y) * 0.5f);
    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    if (hovered || active) {
        const ImU32 background = danger && hovered
            ? IM_COL32(220, 48, 58, 235)
            : ImGui::GetColorU32(
                hovered ? ImGuiCol_ButtonHovered : ImGuiCol_Header);
        draw_list->AddRectFilled(minimum, maximum, background, 7.0f);
    }
    const ImU32 color = ImGui::GetColorU32(
        active ? kAccent : ImGui::GetStyleColorVec4(ImGuiCol_Text));
    constexpr float thickness = 2.0f;

    switch (icon) {
    case TitleIcon::Home: {
        const ImVec2 roof[] = {
            ImVec2(center.x - 9.0f, center.y - 1.0f),
            ImVec2(center.x, center.y - 10.0f),
            ImVec2(center.x + 9.0f, center.y - 1.0f),
        };
        draw_list->AddPolyline(roof, 3, color, 0, thickness);
        draw_list->AddRect(
            ImVec2(center.x - 7.0f, center.y - 1.0f),
            ImVec2(center.x + 7.0f, center.y + 9.0f), color, 1.5f, 0, thickness);
        draw_list->AddLine(
            ImVec2(center.x, center.y + 3.0f),
            ImVec2(center.x, center.y + 9.0f), color, thickness);
        break;
    }
    case TitleIcon::Desktop:
        draw_list->AddRect(
            ImVec2(center.x - 10.0f, center.y - 8.0f),
            ImVec2(center.x + 10.0f, center.y + 6.0f), color, 2.0f, 0, thickness);
        draw_list->AddLine(
            ImVec2(center.x, center.y + 6.0f),
            ImVec2(center.x, center.y + 10.0f), color, thickness);
        draw_list->AddLine(
            ImVec2(center.x - 6.0f, center.y + 10.0f),
            ImVec2(center.x + 6.0f, center.y + 10.0f), color, thickness);
        draw_list->AddCircleFilled(
            ImVec2(center.x + 6.0f, center.y + 2.0f), 1.5f, color);
        break;
    case TitleIcon::Pin: {
        const ImVec2 body[] = {
            ImVec2(center.x - 5.0f, center.y - 9.0f),
            ImVec2(center.x + 5.0f, center.y - 9.0f),
            ImVec2(center.x + 4.0f, center.y),
            ImVec2(center.x + 8.0f, center.y + 4.0f),
            ImVec2(center.x - 8.0f, center.y + 4.0f),
            ImVec2(center.x - 4.0f, center.y),
        };
        if (active) {
            draw_list->AddConvexPolyFilled(body, 6, color);
        } else {
            draw_list->AddPolyline(body, 6, color, ImDrawFlags_Closed, thickness);
        }
        draw_list->AddLine(
            ImVec2(center.x, center.y + 4.0f),
            ImVec2(center.x, center.y + 11.0f), color, thickness);
        break;
    }
    case TitleIcon::Minimal:
        draw_list->AddLine(
            ImVec2(center.x - 9.0f, center.y - 4.0f),
            ImVec2(center.x - 4.0f, center.y - 4.0f), color, thickness);
        draw_list->AddLine(
            ImVec2(center.x - 4.0f, center.y - 9.0f),
            ImVec2(center.x - 4.0f, center.y - 4.0f), color, thickness);
        draw_list->AddLine(
            ImVec2(center.x + 9.0f, center.y - 4.0f),
            ImVec2(center.x + 4.0f, center.y - 4.0f), color, thickness);
        draw_list->AddLine(
            ImVec2(center.x + 4.0f, center.y - 9.0f),
            ImVec2(center.x + 4.0f, center.y - 4.0f), color, thickness);
        draw_list->AddLine(
            ImVec2(center.x - 9.0f, center.y + 4.0f),
            ImVec2(center.x - 4.0f, center.y + 4.0f), color, thickness);
        draw_list->AddLine(
            ImVec2(center.x - 4.0f, center.y + 9.0f),
            ImVec2(center.x - 4.0f, center.y + 4.0f), color, thickness);
        draw_list->AddLine(
            ImVec2(center.x + 9.0f, center.y + 4.0f),
            ImVec2(center.x + 4.0f, center.y + 4.0f), color, thickness);
        draw_list->AddLine(
            ImVec2(center.x + 4.0f, center.y + 9.0f),
            ImVec2(center.x + 4.0f, center.y + 4.0f), color, thickness);
        break;
    case TitleIcon::Settings: {
        constexpr float pi = 3.14159265358979323846f;
        constexpr float gear_radius = 8.0f;
        constexpr float tooth_radius = 11.0f;
        for (int tooth = 0; tooth < 8; ++tooth) {
            const float angle = static_cast<float>(tooth) * pi / 4.0f;
            const ImVec2 direction(std::cos(angle), std::sin(angle));
            draw_list->AddLine(
                ImVec2(
                    center.x + direction.x * gear_radius,
                    center.y + direction.y * gear_radius),
                ImVec2(
                    center.x + direction.x * tooth_radius,
                    center.y + direction.y * tooth_radius),
                color, 3.0f);
        }
        draw_list->AddCircle(center, gear_radius, color, 0, thickness);
        draw_list->AddCircle(center, 3.0f, color, 0, thickness);
        break;
    }
    case TitleIcon::Minimize:
        draw_list->AddLine(
            ImVec2(center.x - 8.0f, center.y + 5.0f),
            ImVec2(center.x + 8.0f, center.y + 5.0f), color, thickness);
        break;
    case TitleIcon::Maximize:
        draw_list->AddRect(
            ImVec2(center.x - 7.0f, center.y - 7.0f),
            ImVec2(center.x + 7.0f, center.y + 7.0f), color, 1.0f, 0, thickness);
        break;
    case TitleIcon::Close:
        draw_list->AddLine(
            ImVec2(center.x - 7.0f, center.y - 7.0f),
            ImVec2(center.x + 7.0f, center.y + 7.0f), color, thickness);
        draw_list->AddLine(
            ImVec2(center.x + 7.0f, center.y - 7.0f),
            ImVec2(center.x - 7.0f, center.y + 7.0f), color, thickness);
        break;
    }

    if (hovered && tooltip != nullptr) {
        ImGui::BeginTooltip();
        ImGui::TextUnformatted(tooltip);
        ImGui::EndTooltip();
    }
    return clicked;
}

const char* StatusName(TaskStatus status) {
    switch (status) {
    case TaskStatus::Doing: return "进行中";
    case TaskStatus::Done: return "已完成";
    default: return "待办";
    }
}

void ShowStatusTooltip(TaskStatus status, bool derived, float completionRatio) {
    if (!ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) {
        return;
    }
    ImGui::BeginTooltip();
    ImGui::Text("当前状态：%s", StatusName(status));
    ImGui::Separator();
    ImGui::TextUnformatted(derived
        ? "该状态由直接子任务自动计算"
        : "点击切换：待办 ↔ 已完成");
    if (derived) {
        ImGui::Text("完成进度：%.0f%%", completionRatio * 100.0f);
    }
    ImGui::EndTooltip();
}

bool DrawExpandButton(bool expanded) {
    const float size = NodeRowHeight();
    ImGui::InvisibleButton(
        "##Expand", ImVec2(size, size));
    const bool clicked = ImGui::IsItemClicked();
    const bool hovered = ImGui::IsItemHovered();
    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    const ImVec2 minimum = ImGui::GetItemRectMin();
    const ImVec2 center(
        minimum.x + size * 0.5f,
        minimum.y + size * 0.5f);
    if (hovered) {
        draw_list->AddCircleFilled(
            center, 12.0f, ImGui::GetColorU32(ImGuiCol_HeaderHovered));
    }
    const ImU32 color = ImGui::GetColorU32(ImGuiCol_Text);
    if (expanded) {
        const ImVec2 points[] = {
            ImVec2(center.x - 5.0f, center.y - 2.8f),
            ImVec2(center.x + 5.0f, center.y - 2.8f),
            ImVec2(center.x, center.y + 4.2f),
        };
        draw_list->AddTriangleFilled(points[0], points[1], points[2], color);
    } else {
        const ImVec2 points[] = {
            ImVec2(center.x - 2.8f, center.y - 5.0f),
            ImVec2(center.x - 2.8f, center.y + 5.0f),
            ImVec2(center.x + 4.2f, center.y),
        };
        draw_list->AddTriangleFilled(points[0], points[1], points[2], color);
    }
    return clicked;
}

bool DrawStatusButton(TaskStatus status, bool derived, float completionRatio) {
    const float size = NodeRowHeight();
    ImGui::InvisibleButton(
        "##Status", ImVec2(size, size));
    const bool clicked = ImGui::IsItemClicked();
    const bool hovered = ImGui::IsItemHovered();
    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    const ImVec2 minimum = ImGui::GetItemRectMin();
    const ImVec2 center(
        minimum.x + size * 0.5f,
        minimum.y + size * 0.5f);
    const ImU32 status_color = ImGui::GetColorU32(
        status == TaskStatus::Done
            ? kCompletedStatusColor
            : (derived ? kDerivedStatusColor : kEditableStatusColor));
    if (hovered) {
        draw_list->AddCircleFilled(
            center, 12.0f, ImGui::GetColorU32(ImGuiCol_HeaderHovered));
    }
    if (derived) {
        constexpr float outer_radius = 10.2f;
        const float progress = std::clamp(completionRatio, 0.0f, 1.0f);
        if (progress >= 0.999f) {
            draw_list->AddCircleFilled(center, outer_radius, status_color);
        } else {
            constexpr float outline_thickness = 1.8f;
            const float inner_radius =
                (outer_radius - outline_thickness) * (1.0f - progress);
            const float ring_radius = (outer_radius + inner_radius) * 0.5f;
            const float ring_thickness = outer_radius - inner_radius;
            draw_list->AddCircle(
                center, ring_radius, status_color, 0, ring_thickness);
        }
    } else if (status == TaskStatus::Done) {
        draw_list->AddCircleFilled(center, 9.0f, status_color);
    } else {
        draw_list->AddCircle(center, 9.0f, status_color, 0, 2.1f);
    }
    return clicked && !derived;
}

void DrawMetric(const char* label, int value) {
    ImGui::BeginGroup();
    ImGui::TextDisabled("%s", label);
    ImGui::SameLine(0.0f, 6.0f);
    ImGui::Text("%d", value);
    ImGui::EndGroup();
}

} // namespace

void UiRoot::initializeTheme(ThemeStyle themeStyle) {
    if (themeStyle == ThemeStyle::Light) {
        ImGui::StyleColorsLight();
    } else {
        ImGui::StyleColorsDark();
    }
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 10.0f;
    style.ChildRounding = 10.0f;
    style.FrameRounding = 7.0f;
    style.PopupRounding = 8.0f;
    style.TabRounding = 6.0f;
    style.WindowBorderSize = 0.0f;
    style.ChildBorderSize = 1.0f;
    style.FramePadding = ImVec2(10.0f, 7.0f);
    style.ItemSpacing = ImVec2(9.0f, 8.0f);
    if (themeStyle == ThemeStyle::Light) {
        style.Colors[ImGuiCol_WindowBg] = ImVec4(0.96f, 0.97f, 0.99f, 0.94f);
        style.Colors[ImGuiCol_ChildBg] = ImVec4(0.99f, 0.99f, 1.0f, 0.92f);
        style.Colors[ImGuiCol_Border] = ImVec4(0.34f, 0.38f, 0.48f, 0.24f);
        style.Colors[ImGuiCol_Button] = ImVec4(0.86f, 0.88f, 0.93f, 0.96f);
        style.Colors[ImGuiCol_ButtonHovered] = ImVec4(0.76f, 0.81f, 0.96f, 1.0f);
        style.Colors[ImGuiCol_Header] = ImVec4(0.75f, 0.80f, 0.96f, 0.65f);
        style.Colors[ImGuiCol_HeaderHovered] = ImVec4(0.68f, 0.75f, 0.97f, 0.82f);
    } else {
        style.Colors[ImGuiCol_WindowBg] = ImVec4(0.055f, 0.065f, 0.085f, 0.92f);
        style.Colors[ImGuiCol_ChildBg] = ImVec4(0.075f, 0.085f, 0.11f, 0.88f);
        style.Colors[ImGuiCol_Border] = ImVec4(0.32f, 0.36f, 0.45f, 0.28f);
        style.Colors[ImGuiCol_Button] = ImVec4(0.16f, 0.18f, 0.24f, 0.95f);
        style.Colors[ImGuiCol_ButtonHovered] = ImVec4(0.25f, 0.30f, 0.46f, 1.0f);
        style.Colors[ImGuiCol_Header] = ImVec4(0.18f, 0.22f, 0.36f, 0.78f);
        style.Colors[ImGuiCol_HeaderHovered] = ImVec4(0.24f, 0.30f, 0.50f, 0.90f);
    }
    style.Colors[ImGuiCol_ButtonActive] = kAccent;
    style.Colors[ImGuiCol_CheckMark] = kAccent;
    style.Colors[ImGuiCol_SliderGrab] = kAccent;
}

void UiRoot::pushNodeHistory(NodeHistoryEntry entry) {
    constexpr std::size_t kMaxHistorySize = 100;
    undo_history_.push_back(std::move(entry));
    if (undo_history_.size() > kMaxHistorySize) {
        undo_history_.erase(undo_history_.begin());
    }
    redo_history_.clear();
    node_history_recorded_this_frame_ = true;
}

bool UiRoot::undoNodeOperation(
    AppState& state, NodeService& nodeService) {
    if (undo_history_.empty()) {
        return false;
    }
    NodeHistoryEntry entry = std::move(undo_history_.back());
    undo_history_.pop_back();
    nodeService.replace(entry.beforeNodes);
    state.selectedNodeId = entry.beforeSelectedNodeId;
    redo_history_.push_back(std::move(entry));
    node_history_applied_this_frame_ = true;
    return true;
}

bool UiRoot::redoNodeOperation(
    AppState& state, NodeService& nodeService) {
    if (redo_history_.empty()) {
        return false;
    }
    NodeHistoryEntry entry = std::move(redo_history_.back());
    redo_history_.pop_back();
    nodeService.replace(entry.afterNodes);
    state.selectedNodeId = entry.afterSelectedNodeId;
    undo_history_.push_back(std::move(entry));
    node_history_applied_this_frame_ = true;
    return true;
}

UiActions UiRoot::render(AppState& state, NodeService& nodeService) {
    UiActions actions;
    node_history_recorded_this_frame_ = false;
    node_history_applied_this_frame_ = false;
    const ImGuiIO& io = ImGui::GetIO();
    const bool dialog_open = settings_popup_open_;
    const bool node_shortcuts_enabled =
        edit_node_id_.empty() && edit_tag_node_id_.empty() &&
        !io.WantTextInput &&
        !ImGui::IsAnyItemActive() && !dialog_open;
    if (node_shortcuts_enabled && io.KeyCtrl &&
        ImGui::IsKeyPressed(ImGuiKey_Z, false)) {
        actions.dataChanged |= undoNodeOperation(state, nodeService);
    } else if (node_shortcuts_enabled && io.KeyCtrl &&
               ImGui::IsKeyPressed(ImGuiKey_Y, false)) {
        actions.dataChanged |= redoNodeOperation(state, nodeService);
    } else if (node_shortcuts_enabled && io.KeyCtrl &&
               ImGui::IsKeyPressed(ImGuiKey_N, false)) {
        pending_add_node_ = true;
        pending_add_parent_id_ =
            nodeService.find(state.selectedNodeId) != nullptr
            ? state.selectedNodeId
            : std::string{};
    } else if (node_shortcuts_enabled &&
               ImGui::IsKeyPressed(ImGuiKey_Delete, false) &&
               nodeService.find(state.selectedNodeId) != nullptr) {
        pending_delete_node_id_ = state.selectedNodeId;
    }
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->Pos);
    ImGui::SetNextWindowSize(viewport->Size);
    ImGui::SetNextWindowViewport(viewport->ID);
    ImGui::SetNextWindowBgAlpha(0.0f);

    constexpr ImGuiWindowFlags root_flags =
        ImGuiWindowFlags_NoTitleBar |
        ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoCollapse |
        ImGuiWindowFlags_NoBringToFrontOnFocus |
        ImGuiWindowFlags_NoNavFocus |
        ImGuiWindowFlags_NoBackground;

    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::Begin("##FocusToDoRoot", nullptr, root_flags);
    ImGui::PopStyleVar(2);

    const bool minimal_desktop =
        state.windowMode == WindowMode::Desktop && state.desktopMinimal;
    if (!minimal_desktop) {
        renderTitleBar(state, actions);
    }
    ImGui::SetCursorPos(ImVec2(
        0.0f, minimal_desktop ? 0.0f : kTitleBarHeight));
    if (state.windowMode == WindowMode::Home) {
        renderHome(state, nodeService, actions);
    } else {
        renderDesktop(state, nodeService, actions);
    }
    if (!pending_delete_node_id_.empty()) {
        NodeHistoryEntry history;
        history.beforeNodes = nodeService.nodes();
        history.beforeSelectedNodeId = state.selectedNodeId;
        const bool removed = nodeService.removeNode(pending_delete_node_id_);
        if (!state.selectedNodeId.empty() &&
            nodeService.find(state.selectedNodeId) == nullptr) {
            state.selectedNodeId.clear();
        }
        if (removed) {
            history.afterNodes = nodeService.nodes();
            history.afterSelectedNodeId = state.selectedNodeId;
            pushNodeHistory(std::move(history));
            actions.dataChanged = true;
        }
        pending_delete_node_id_.clear();
    }
    if (!pending_archive_node_id_.empty()) {
        NodeHistoryEntry history;
        history.beforeNodes = nodeService.nodes();
        history.beforeSelectedNodeId = state.selectedNodeId;
        const bool archived =
            nodeService.archiveNode(pending_archive_node_id_);
        if (archived) {
            state.selectedNodeId.clear();
            history.afterNodes = nodeService.nodes();
            history.afterSelectedNodeId = state.selectedNodeId;
            pushNodeHistory(std::move(history));
            actions.dataChanged = true;
        }
        pending_archive_node_id_.clear();
    }
    if (!pending_unarchive_node_id_.empty()) {
        NodeHistoryEntry history;
        history.beforeNodes = nodeService.nodes();
        history.beforeSelectedNodeId = state.selectedNodeId;
        const bool unarchived =
            nodeService.unarchiveNode(pending_unarchive_node_id_);
        if (unarchived) {
            history.afterNodes = nodeService.nodes();
            history.afterSelectedNodeId = state.selectedNodeId;
            pushNodeHistory(std::move(history));
            actions.dataChanged = true;
        }
        pending_unarchive_node_id_.clear();
    }
    if (pending_add_node_) {
        const bool valid_parent =
            pending_add_parent_id_.empty() ||
            nodeService.find(pending_add_parent_id_) != nullptr;
        if (valid_parent) {
            NodeHistoryEntry history;
            history.beforeNodes = nodeService.nodes();
            history.beforeSelectedNodeId = state.selectedNodeId;
            Node& child = nodeService.addNode(
                "新任务", NodeType::Task, pending_add_parent_id_);
            edit_tag_node_id_.clear();
            edit_node_id_ = child.id;
            state.selectedNodeId = child.id;
            std::snprintf(
                edit_node_buffer_.data(), edit_node_buffer_.size(),
                "%s", child.title.c_str());
            edit_node_focus_requested_ = true;
            expand_node_id_after_add_ = pending_add_parent_id_;
            history.afterNodes = nodeService.nodes();
            history.afterSelectedNodeId = state.selectedNodeId;
            pushNodeHistory(std::move(history));
            actions.dataChanged = true;
        }
        pending_add_node_ = false;
        pending_add_parent_id_.clear();
    }
    renderSettings(state, nodeService, actions);
    if (minimal_desktop &&
        ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) &&
        !ImGui::IsAnyItemHovered()) {
        state.desktopMinimal = false;
        actions.minimalModeChanged = true;
        if (state.minimalAutoAlwaysOnTop) {
            state.desktopAlwaysOnTop = state.alwaysOnTopBeforeMinimal;
            actions.topMostChanged = true;
        }
    }
    if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) &&
        !ImGui::IsAnyItemHovered()) {
        state.selectedNodeId.clear();
    }
    if ((!actions.moveNodeId.empty() || actions.dataChanged) &&
        !node_history_recorded_this_frame_ &&
        !node_history_applied_this_frame_) {
        undo_history_.clear();
        redo_history_.clear();
    }
    ImGui::End();
    return actions;
}

void UiRoot::renderTitleBar(AppState& state, UiActions& actions) {
    const ImVec2 position = ImGui::GetWindowPos();
    const float width = ImGui::GetWindowWidth();
    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    const bool light = state.themeStyle == ThemeStyle::Light;
    draw_list->AddRectFilled(
        position, ImVec2(position.x + width, position.y + kTitleBarHeight),
        light ? IM_COL32(244, 246, 251, 242) : IM_COL32(20, 24, 33, 232));
    draw_list->AddLine(
        ImVec2(position.x, position.y + kTitleBarHeight),
        ImVec2(position.x + width, position.y + kTitleBarHeight),
        light ? IM_COL32(90, 100, 125, 48) : IM_COL32(100, 110, 130, 60));

    const float title_y = (kTitleBarHeight - ImGui::GetFontSize()) * 0.5f;
    ImGui::SetCursorPos(ImVec2(15.0f, title_y));
    ImGui::TextColored(kAccent, "●");
    ImGui::SameLine();
    ImGui::Text("FocusToDo-%s", FOCUSTODO_VERSION);

    if (state.windowMode == WindowMode::Home) {
        ImGui::SetCursorPos(ImVec2(width - 218.0f, 7.0f));
        if (DrawTitleIconButton(
                "##Settings", TitleIcon::Settings, "设置")) {
            settings_popup_requested_ = true;
        }
        ImGui::SameLine(0.0f, 2.0f);
        if (DrawTitleIconButton(
                "##Desktop", TitleIcon::Desktop, "贴到桌面")) {
            actions.switchMode = true;
            actions.targetMode = WindowMode::Desktop;
            state.desktopAlwaysOnTop = state.desktopDefaultAlwaysOnTop;
            actions.topMostChanged = true;
        }
        ImGui::SameLine(0.0f, 2.0f);
        if (DrawTitleIconButton(
                "##Minimize", TitleIcon::Minimize, "最小化")) {
            actions.windowAction = WindowAction::Minimize;
        }
        ImGui::SameLine(0.0f, 2.0f);
        if (DrawTitleIconButton(
                "##Maximize", TitleIcon::Maximize, "最大化 / 还原")) {
            actions.windowAction = WindowAction::MaximizeOrRestore;
        }
        ImGui::SameLine(0.0f, 2.0f);
    } else {
        ImGui::SetCursorPos(ImVec2(width - 174.0f, 7.0f));
        if (DrawTitleIconButton(
                "##Home", TitleIcon::Home, "返回 Home")) {
            actions.switchMode = true;
            actions.targetMode = WindowMode::Home;
            state.desktopAlwaysOnTop = false;
            actions.topMostChanged = true;
        }
        ImGui::SameLine(0.0f, 2.0f);
        if (DrawTitleIconButton(
                "##Pin", TitleIcon::Pin,
                state.desktopAlwaysOnTop ? "取消置顶" : "置顶",
                state.desktopAlwaysOnTop)) {
            state.desktopAlwaysOnTop = !state.desktopAlwaysOnTop;
            actions.topMostChanged = true;
        }
        ImGui::SameLine(0.0f, 2.0f);
        if (DrawTitleIconButton(
                "##Minimal", TitleIcon::Minimal, "极简模式")) {
            state.alwaysOnTopBeforeMinimal = state.desktopAlwaysOnTop;
            if (state.minimalAutoAlwaysOnTop) {
                state.desktopAlwaysOnTop = true;
                actions.topMostChanged = true;
            }
            state.desktopMinimal = true;
            actions.minimalModeChanged = true;
        }
        ImGui::SameLine(0.0f, 2.0f);
    }
    if (DrawTitleIconButton(
            "##Close", TitleIcon::Close, "关闭", false, true)) {
        actions.windowAction = WindowAction::Close;
    }
}

void UiRoot::renderHome(
    AppState& state, NodeService& nodeService, UiActions& actions) {
    const float content_height = ImGui::GetWindowHeight() - kTitleBarHeight;
    const float opacity = static_cast<float>(state.panelOpacityPercent) / 100.0f;
    const bool light = state.themeStyle == ThemeStyle::Light;

    ImGui::PushStyleColor(ImGuiCol_ChildBg, light
        ? ImVec4(0.98f, 0.985f, 1.0f, opacity * 0.92f)
        : ImVec4(0.045f, 0.052f, 0.07f, opacity * 0.82f));
    ImGui::BeginChild("HomeContent", ImVec2(0.0f, content_height), false);
    ImGui::Dummy(ImVec2(0.0f, 8.0f));

    if (ImGui::BeginTable("Metrics", 3, ImGuiTableFlags_SizingStretchSame)) {
        ImGui::TableNextColumn(); DrawMetric("项目", nodeService.projectCount());
        ImGui::TableNextColumn(); DrawMetric("未完成任务", nodeService.openTaskCount());
        ImGui::TableNextColumn(); DrawMetric("累计完成", nodeService.doneTaskCount());
        ImGui::EndTable();
    }

    ImGui::Spacing();
    const float available_width = ImGui::GetContentRegionAvail().x;
    const float available_height = ImGui::GetContentRegionAvail().y;
    const float left_width = available_width * 0.52f;
    const float time_card_height = std::clamp(
        available_height * 0.38f, 200.0f, 310.0f);

    ImGui::BeginChild(
        "HomeLeftColumn", ImVec2(left_width, 0.0f), false);
    ImGui::BeginChild(
        "ProjectTimeCard",
        ImVec2(0.0f, time_card_height), true);
    ImGui::TextUnformatted("项目耗时统计");
    ImGui::Separator();
    const Timestamp now = NodeService::currentTimestamp();
    std::vector<std::string> project_time_labels;
    std::vector<double> project_time_values;
    for (const ProjectTimeStats& stats :
         nodeService.projectTimeStats(now)) {
        if (stats.trackedMilliseconds <= 0) {
            continue;
        }
        project_time_labels.push_back(
            stats.title + "  " +
            FormatTrackedTime(stats.trackedMilliseconds) +
            "###" + stats.projectId);
        project_time_values.push_back(
            static_cast<double>(stats.trackedMilliseconds));
    }
    if (project_time_values.empty()) {
        ImGui::TextDisabled("暂无项目计时数据");
    } else {
        std::vector<const char*> labels;
        labels.reserve(project_time_labels.size());
        for (const std::string& label : project_time_labels) {
            labels.push_back(label.c_str());
        }
        if (ImPlot::BeginPlot(
                "##ProjectTimePie",
                ImVec2(
                    -1.0f,
                    std::max(
                        120.0f,
                        time_card_height - 48.0f)),
                ImPlotFlags_Equal |
                    ImPlotFlags_NoMouseText |
                    ImPlotFlags_NoMenus |
                    ImPlotFlags_NoBoxSelect)) {
            ImPlot::SetupAxes(
                nullptr, nullptr,
                ImPlotAxisFlags_NoDecorations,
                ImPlotAxisFlags_NoDecorations);
            ImPlot::SetupAxesLimits(0, 1, 0, 1);
            ImPlot::PlotPieChart(
                labels.data(), project_time_values.data(),
                static_cast<int>(project_time_values.size()),
                0.5, 0.5, 0.42, nullptr, 90,
                ImPlotPieChartFlags_Normalize);
            ImPlot::EndPlot();
        }
    }
    ImGui::EndChild();

    ImGui::Spacing();
    ImGui::BeginChild(
        "ProjectTreeCard", ImVec2(0.0f, 0.0f), true);
    ImGui::TextUnformatted("项目与任务");
    ImGui::Separator();
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::InputTextWithHint(
            "##Search", "搜索节点或标签…",
            search_buffer_.data(), search_buffer_.size())) {
        state.searchText = search_buffer_.data();
    }
    ImGui::Spacing();
    renderNodeTree(state, nodeService, actions, "");
    ImGui::EndChild();
    ImGui::EndChild();

    ImGui::SameLine();
    ImGui::BeginChild(
        "HomeTimelineColumn", ImVec2(0.0f, 0.0f), false);
    renderTimelineArchive(state, nodeService);
    ImGui::EndChild();

    ImGui::EndChild();
    ImGui::PopStyleColor();
}

void UiRoot::renderTimelineArchive(
    AppState& state, const NodeService& nodeService) {
    const std::vector<TimelineEvent> events =
        TimelineService::buildEvents(nodeService.nodes());
    ImGui::BeginChild("TimelineArchiveCard", ImVec2(0.0f, 0.0f), true);
    ImDrawList* timeline_draw_list = ImGui::GetWindowDrawList();
    const ImVec2 timeline_clip_min =
        timeline_draw_list->GetClipRectMin();
    const ImVec2 timeline_clip_max =
        timeline_draw_list->GetClipRectMax();
    ImGui::TextUnformatted("时间线归档");

    const auto draw_filter_button =
        [&](const char* label, int filter) {
            if (timeline_filter_ == filter) {
                ImGui::PushStyleColor(ImGuiCol_Button, kAccent);
                ImGui::PushStyleColor(
                    ImGuiCol_ButtonHovered,
                    ImVec4(0.40f, 0.50f, 1.0f, 1.0f));
            }
            const bool clicked =
                ImGui::Button(label, ImVec2(72.0f, 0.0f));
            if (timeline_filter_ == filter) {
                ImGui::PopStyleColor(2);
            }
            if (clicked) {
                timeline_filter_ = filter;
            }
        };

    ImGui::Spacing();
    draw_filter_button("全部", 0);
    ImGui::SameLine();
    draw_filter_button("已完成", 1);
    ImGui::SameLine();
    draw_filter_button("有更新", 2);
    ImGui::Separator();

    std::vector<const TimelineEvent*> filtered;
    filtered.reserve(nodeService.nodes().size());
    for (const TimelineEvent& event : events) {
        if (event.type != TimelineEventType::Created) {
            continue;
        }
        const Node* node = nodeService.find(event.nodeId);
        if (node == nullptr) {
            continue;
        }
        const bool matches =
            timeline_filter_ == 0 ||
            (timeline_filter_ == 1 &&
             node->completedAt > 0) ||
            (timeline_filter_ == 2 &&
             HasTimelineUpdate(*node));
        if (matches) {
            filtered.push_back(&event);
        }
    }
    if (filtered.empty()) {
        ImGui::Spacing();
        ImGui::TextDisabled("没有符合条件的时间记录");
        ImGui::EndChild();
        return;
    }

    std::size_t first = 0;
    while (first < filtered.size()) {
        const std::string day =
            TimelineService::dayKey(filtered[first]->time);
        std::size_t last = first + 1;
        while (last < filtered.size() &&
               TimelineService::dayKey(filtered[last]->time) == day) {
            ++last;
        }

        ImGui::Spacing();
        ImGui::PushID(day.c_str());
        const bool collapsed =
            collapsed_timeline_days_.find(day) !=
            collapsed_timeline_days_.end();
        if (ImGui::ArrowButton(
                "##ToggleTimelineDay",
                collapsed ? ImGuiDir_Right : ImGuiDir_Down)) {
            if (collapsed) {
                collapsed_timeline_days_.erase(day);
            } else {
                collapsed_timeline_days_.insert(day);
            }
        }
        ImGui::SameLine();
        ImGui::TextUnformatted(
            TimelineService::dateLabel(filtered[first]->time).c_str());
        ImGui::SameLine();
        ImGui::TextDisabled(
            "%d 个节点", static_cast<int>(last - first));

        ImVec2 previous_dot_center{};
        bool has_previous_dot = false;
        for (std::size_t index = first;
             !collapsed && index < last; ++index) {
            const TimelineEvent& event = *filtered[index];
            const Node* node = nodeService.find(event.nodeId);
            if (node == nullptr) {
                continue;
            }
            const std::vector<std::string> ancestors =
                TimelineAncestorTitles(nodeService, event.nodeId);
            const float hierarchy_font_size =
                std::max(10.0f, ImGui::GetFontSize() * 0.68f);
            const float hierarchy_line_height =
                hierarchy_font_size + 3.0f;
            struct AttachedEvent {
                const char* label;
                Timestamp time;
                ImVec4 color;
            };
            std::vector<AttachedEvent> attached_events{
                {"创建", node->createdAt, kAccent}};
            if (HasTimelineUpdate(*node)) {
                attached_events.push_back(
                    {"更新", node->updatedAt,
                     kEditableStatusColor});
            }
            if (node->completedAt > 0) {
                attached_events.push_back(
                    {"完成", node->completedAt,
                     kCompletedStatusColor});
            }
            std::sort(
                attached_events.begin(), attached_events.end(),
                [](const AttachedEvent& left,
                   const AttachedEvent& right) {
                    return left.time > right.time;
                });
            const float attached_font_size =
                std::max(10.0f, ImGui::GetFontSize() * 0.76f);
            const float attached_line_height =
                attached_font_size + 0.5f;
            const float content_height = std::max(
                static_cast<float>(ancestors.size()) *
                        hierarchy_line_height +
                    ImGui::GetTextLineHeightWithSpacing(),
                static_cast<float>(attached_events.size()) *
                    attached_line_height);
            const float event_row_height =
                content_height +
                ImGui::GetStyle().CellPadding.y * 2.0f + 4.0f;
            ImGui::PushID(event.nodeId.c_str());
            if (ImGui::BeginTable(
                    "##TimelineEvent", 3,
                    ImGuiTableFlags_RowBg |
                        ImGuiTableFlags_SizingStretchProp |
                        ImGuiTableFlags_BordersInnerH)) {
                ImGui::TableSetupColumn(
                    "##Meta",
                    ImGuiTableColumnFlags_WidthStretch, 1.0f);
                ImGui::TableSetupColumn(
                    "##Axis", ImGuiTableColumnFlags_WidthFixed, 30.0f);
                ImGui::TableSetupColumn(
                    "##Event",
                    ImGuiTableColumnFlags_WidthStretch, 2.0f);
                ImGui::TableNextRow(
                    ImGuiTableRowFlags_None,
                    event_row_height);
                ImGui::TableSetColumnIndex(0);
                const float attached_block_height =
                    static_cast<float>(attached_events.size()) *
                    attached_line_height;
                ImGui::SetCursorPosY(
                    ImGui::GetCursorPosY() +
                    std::max(
                        0.0f,
                        (content_height -
                         attached_block_height) * 0.5f));
                for (const AttachedEvent& attached :
                     attached_events) {
                    const std::string attached_label =
                        std::string(attached.label) + "  " +
                        TimelineAttachedTime(
                            attached.time, node->createdAt);
                    const float attached_width =
                        ImGui::GetFont()->CalcTextSizeA(
                            attached_font_size, 100000.0f,
                            0.0f, attached_label.c_str()).x;
                    const float attached_available =
                        ImGui::GetContentRegionAvail().x;
                    const ImVec2 attached_position(
                        ImGui::GetCursorScreenPos().x +
                            std::max(
                                0.0f,
                                attached_available -
                                    attached_width - 5.0f),
                        ImGui::GetCursorScreenPos().y);
                    timeline_draw_list->AddText(
                        ImGui::GetFont(), attached_font_size,
                        attached_position,
                        ImGui::GetColorU32(attached.color),
                        attached_label.c_str());
                    ImGui::Dummy(
                        ImVec2(0.0f, attached_line_height));
                }

                ImGui::TableSetColumnIndex(1);
                const ImVec4 dot_color =
                    node->completedAt > 0
                    ? kCompletedStatusColor
                    : (HasTimelineUpdate(*node)
                        ? kEditableStatusColor
                        : kAccent);
                const ImVec2 dot_cursor =
                    ImGui::GetCursorScreenPos();
                const float dot_radius = 4.5f;
                const ImVec2 dot_center(
                    dot_cursor.x +
                        ImGui::GetContentRegionAvail().x * 0.5f,
                    dot_cursor.y +
                        std::max(
                            ImGui::GetTextLineHeight() * 0.5f,
                            event_row_height * 0.5f -
                                ImGui::GetStyle().CellPadding.y));
                timeline_draw_list->PushClipRect(
                    timeline_clip_min, timeline_clip_max, false);
                if (has_previous_dot) {
                    timeline_draw_list->AddLine(
                        ImVec2(
                            previous_dot_center.x,
                            previous_dot_center.y + dot_radius),
                        ImVec2(
                            dot_center.x,
                            dot_center.y - dot_radius),
                        ImGui::GetColorU32(
                            ImVec4(
                                kAccent.x, kAccent.y,
                                kAccent.z, 0.48f)),
                        2.0f);
                }
                timeline_draw_list->AddCircleFilled(
                    dot_center, dot_radius,
                    ImGui::GetColorU32(dot_color));
                timeline_draw_list->PopClipRect();
                ImGui::Dummy(
                    ImVec2(
                        ImGui::GetContentRegionAvail().x,
                        ImGui::GetTextLineHeight()));
                previous_dot_center = dot_center;
                has_previous_dot = true;

                ImGui::TableSetColumnIndex(2);
                const ImVec2 tree_origin =
                    ImGui::GetCursorScreenPos();
                const ImU32 hierarchy_text_color =
                    ImGui::GetColorU32(ImVec4(
                        ImGui::GetStyleColorVec4(
                            ImGuiCol_TextDisabled).x,
                        ImGui::GetStyleColorVec4(
                            ImGuiCol_TextDisabled).y,
                        ImGui::GetStyleColorVec4(
                            ImGuiCol_TextDisabled).z,
                        0.42f));
                const ImU32 hierarchy_line_color =
                    ImGui::GetColorU32(ImVec4(
                        kDerivedStatusColor.x,
                        kDerivedStatusColor.y,
                        kDerivedStatusColor.z, 0.40f));
                std::vector<ImVec2> tree_points;
                tree_points.reserve(ancestors.size() + 1);
                for (std::size_t ancestor_index = 0;
                     ancestor_index < ancestors.size();
                     ++ancestor_index) {
                    const ImVec2 point(
                        tree_origin.x + 5.0f +
                            static_cast<float>(
                                ancestor_index) * 14.0f,
                        tree_origin.y +
                            hierarchy_font_size * 0.5f +
                            static_cast<float>(
                                ancestor_index) *
                                hierarchy_line_height);
                    tree_points.push_back(point);
                    timeline_draw_list->AddText(
                        ImGui::GetFont(), hierarchy_font_size,
                        ImVec2(
                            point.x + 8.0f,
                            point.y -
                                hierarchy_font_size * 0.5f),
                        hierarchy_text_color,
                        ancestors[ancestor_index].c_str());
                }
                const ImVec2 current_tree_point(
                    tree_origin.x + 5.0f +
                        static_cast<float>(
                            ancestors.size()) * 14.0f,
                    tree_origin.y +
                        static_cast<float>(
                            ancestors.size()) *
                            hierarchy_line_height +
                        ImGui::GetTextLineHeight() * 0.5f);
                tree_points.push_back(current_tree_point);
                for (std::size_t point_index = 1;
                     point_index < tree_points.size();
                     ++point_index) {
                    const ImVec2& parent_point =
                        tree_points[point_index - 1];
                    const ImVec2& child_point =
                        tree_points[point_index];
                    timeline_draw_list->AddLine(
                        parent_point,
                        ImVec2(
                            parent_point.x, child_point.y),
                        hierarchy_line_color, 1.4f);
                    timeline_draw_list->AddLine(
                        ImVec2(
                            parent_point.x, child_point.y),
                        child_point,
                        hierarchy_line_color, 1.4f);
                }
                for (std::size_t point_index = 0;
                     point_index < ancestors.size();
                     ++point_index) {
                    timeline_draw_list->AddCircleFilled(
                        tree_points[point_index], 3.0f,
                        hierarchy_line_color);
                }
                if (node->completedAt > 0) {
                    timeline_draw_list->AddCircleFilled(
                        current_tree_point, 4.5f,
                        ImGui::GetColorU32(dot_color));
                } else {
                    timeline_draw_list->AddCircle(
                        current_tree_point, 4.5f,
                        ImGui::GetColorU32(dot_color),
                        0, 1.6f);
                }
                ImGui::SetCursorScreenPos(ImVec2(
                    current_tree_point.x + 8.0f,
                    current_tree_point.y -
                        ImGui::GetTextLineHeight() * 0.5f));
                const ImVec2 timeline_title_size(
                    ImGui::GetContentRegionAvail().x,
                    ImGui::GetTextLineHeightWithSpacing());
                const bool timeline_title_clicked = ImGui::Selectable(
                    "##TimelineNode", false,
                    ImGuiSelectableFlags_AllowDoubleClick,
                    timeline_title_size);
                const ImVec2 timeline_title_min =
                    ImGui::GetItemRectMin();
                const ImVec2 timeline_title_max =
                    ImGui::GetItemRectMax();
                const float timeline_title_y =
                    timeline_title_min.y +
                    (timeline_title_max.y - timeline_title_min.y -
                     ImGui::GetTextLineHeight()) * 0.5f;
                float timeline_title_clip_right =
                    timeline_title_max.x;
                if (node->archived) {
                    constexpr char archived_tag[] = "#归档";
                    constexpr char archived_label[] = "归档";
                    const float tag_font_size = std::max(
                        10.0f, ImGui::GetFontSize() * 0.72f);
                    constexpr float tag_padding_x = 6.0f;
                    const float pill_height = tag_font_size + 4.0f;
                    const float pill_width =
                        ImGui::GetFont()->CalcTextSizeA(
                            tag_font_size, 100000.0f, 0.0f,
                            archived_label).x +
                        tag_padding_x * 2.0f;
                    const float pill_x = std::max(
                        timeline_title_min.x,
                        timeline_title_max.x - pill_width - 3.0f);
                    const float pill_y =
                        timeline_title_min.y +
                        (timeline_title_max.y - timeline_title_min.y -
                         pill_height) * 0.5f;
                    const ImVec4 tag_color =
                        ResolveTagColor(state, archived_tag);
                    timeline_draw_list->AddRectFilled(
                        ImVec2(pill_x, pill_y),
                        ImVec2(
                            pill_x + pill_width,
                            pill_y + pill_height),
                        ImGui::GetColorU32(tag_color),
                        pill_height * 0.42f);
                    timeline_draw_list->AddText(
                        ImGui::GetFont(), tag_font_size,
                        ImVec2(
                            pill_x + tag_padding_x,
                            pill_y +
                                (pill_height - tag_font_size) * 0.5f),
                        TagTextColor(tag_color), archived_label);
                    timeline_title_clip_right = pill_x - 5.0f;
                }
                timeline_draw_list->PushClipRect(
                    timeline_title_min,
                    ImVec2(
                        timeline_title_clip_right,
                        timeline_title_max.y),
                    true);
                timeline_draw_list->AddText(
                    ImVec2(timeline_title_min.x, timeline_title_y),
                    ImGui::GetColorU32(ImGuiCol_Text),
                    event.title.c_str());
                timeline_draw_list->PopClipRect();
                if (timeline_title_clicked) {
                    state.selectedNodeId = event.nodeId;
                    state.searchText.clear();
                    search_buffer_.fill('\0');
                }
                ImGui::EndTable();
            }
            ImGui::PopID();
        }
        ImGui::PopID();
        first = last;
    }
    ImGui::EndChild();
}

void UiRoot::renderDesktop(
    AppState& state, NodeService& nodeService, UiActions& actions) {
    const float opacity = static_cast<float>(state.panelOpacityPercent) / 100.0f;
    const float top_height = state.desktopMinimal ? 0.0f : kTitleBarHeight;
    const float height =
        ImGui::GetWindowHeight() - top_height - kResizeGutterHeight;
    const bool light = state.themeStyle == ThemeStyle::Light;
    ImGui::PushStyleColor(ImGuiCol_ChildBg, light
        ? ImVec4(0.97f, 0.98f, 1.0f, opacity)
        : ImVec4(0.055f, 0.065f, 0.085f, opacity));
    ImGui::BeginChild("DesktopWidget", ImVec2(0.0f, height), true);

    if (state.desktopMinimal) {
        ImGui::Dummy(ImVec2(0.0f, 30.0f));
        ImGui::BeginChild("DesktopTreeMinimal", ImVec2(-10.0f, 0.0f), false);
        renderNodeTree(state, nodeService, actions, "");
        if (ImGui::BeginPopupContextWindow(
                "##DesktopRootContext",
                ImGuiPopupFlags_MouseButtonRight |
                    ImGuiPopupFlags_NoOpenOverItems)) {
            if (ImGui::MenuItem("添加根节点")) {
                pending_add_node_ = true;
                pending_add_parent_id_.clear();
            }
            ImGui::EndPopup();
        }
        ImGui::EndChild();
        ImGui::EndChild();
        ImGui::PopStyleColor();
        return;
    }

    ImGui::BeginChild("DesktopTree", ImVec2(0.0f, -48.0f), false);
    renderNodeTree(state, nodeService, actions, "");
    if (ImGui::BeginPopupContextWindow(
            "##DesktopRootContext",
            ImGuiPopupFlags_MouseButtonRight |
                ImGuiPopupFlags_NoOpenOverItems)) {
        if (ImGui::MenuItem("添加根节点")) {
            pending_add_node_ = true;
            pending_add_parent_id_.clear();
        }
        ImGui::EndPopup();
    }
    ImGui::EndChild();
    ImGui::Separator();
    ImGui::TextDisabled(
        "未完成 %d    已完成 %d",
        nodeService.openTaskCount(), nodeService.doneTaskCount());
    ImGui::EndChild();
    ImGui::PopStyleColor();
}

void UiRoot::renderSettings(
    AppState& state, NodeService& nodeService, UiActions& actions) {
    if (settings_popup_requested_) {
        ImGui::OpenPopup("设置");
        settings_popup_requested_ = false;
        settings_popup_open_ = true;
    }

    ImGui::SetNextWindowSize(ImVec2(500.0f, 560.0f), ImGuiCond_Appearing);
    if (!ImGui::BeginPopupModal(
            "设置", &settings_popup_open_, ImGuiWindowFlags_NoResize)) {
        return;
    }

    if (ImGui::BeginTabBar("##SettingsNavigation")) {
        if (ImGui::BeginTabItem("界面设置")) {
            ImGui::Spacing();
            constexpr float settings_control_x = 150.0f;
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted("面板透明度");
            ImGui::SameLine(settings_control_x);
            ImGui::SetNextItemWidth(-1.0f);
            if (ImGui::SliderInt(
                    "##PanelOpacity", &state.panelOpacityPercent,
                    35, 100, "%d%%")) {
                actions.settingsChanged = true;
            }

            const char* theme_names[] = {"黑色", "白色"};
            int theme_index =
                state.themeStyle == ThemeStyle::Dark ? 0 : 1;
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted("样式");
            ImGui::SameLine(settings_control_x);
            ImGui::SetNextItemWidth(-1.0f);
            if (ImGui::Combo(
                    "##ThemeStyle", &theme_index, theme_names, 2)) {
                state.themeStyle = theme_index == 0
                    ? ThemeStyle::Dark
                    : ThemeStyle::Light;
                initializeTheme(state.themeStyle);
                actions.settingsChanged = true;
            }

            const char* anchor_names[] = {
                "左上", "右上", "左下", "右下", "居中"};
            int anchor_index = static_cast<int>(state.windowAnchor);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted("窗口切换锚点");
            ImGui::SameLine(settings_control_x);
            ImGui::SetNextItemWidth(-1.0f);
            if (ImGui::Combo(
                    "##WindowAnchor", &anchor_index,
                    anchor_names, 5)) {
                state.windowAnchor =
                    static_cast<WindowAnchor>(anchor_index);
                actions.settingsChanged = true;
            }

            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted("字体大小");
            ImGui::SameLine(settings_control_x);
            ImGui::SetNextItemWidth(-1.0f);
            if (ImGui::SliderFloat(
                    "##FontSize", &state.fontSize,
                    14.0f, 30.0f, "%.0f px")) {
                actions.settingsChanged = true;
            }
            if (ImGui::IsItemDeactivatedAfterEdit()) {
                actions.fontChanged = true;
            }

            if (ImGui::Checkbox("显示 Tag", &state.showTags)) {
                actions.settingsChanged = true;
            }
            if (ImGui::Checkbox(
                    "显示任务计时", &state.showTaskTimers)) {
                actions.settingsChanged = true;
            }
            if (ImGui::Checkbox(
                    "开启任务状态悬停说明", &state.showHoverHelp)) {
                actions.settingsChanged = true;
            }
            if (ImGui::Checkbox(
                    "小窗口默认置顶",
                    &state.desktopDefaultAlwaysOnTop)) {
                actions.settingsChanged = true;
            }
            if (ImGui::Checkbox(
                    "极简模式自动置顶",
                    &state.minimalAutoAlwaysOnTop)) {
                actions.settingsChanged = true;
            }
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("标签管理器")) {
            ImGui::Spacing();
            ImGui::TextDisabled(
                "修改颜色后，所有同名标签会同步更新");
            ImGui::Separator();

            std::vector<std::string> tags;
            for (const Node& node : nodeService.nodes()) {
                for (const std::string& tag : node.tags) {
                    if (IsProtectedTag(tag) ||
                        std::find(tags.begin(), tags.end(), tag) !=
                            tags.end()) {
                        continue;
                    }
                    tags.push_back(tag);
                }
            }
            for (const auto& [tag, color] : state.tagColors) {
                if (!IsProtectedTag(tag) &&
                    std::find(tags.begin(), tags.end(), tag) ==
                        tags.end()) {
                    tags.push_back(tag);
                }
            }
            std::sort(tags.begin(), tags.end());
            std::string tag_to_delete;

            if (tags.empty()) {
                ImGui::TextDisabled("暂无自定义标签");
            } else if (ImGui::BeginTable(
                    "##TagManagerTable", 2,
                    ImGuiTableFlags_RowBg |
                        ImGuiTableFlags_BordersInnerH |
                        ImGuiTableFlags_SizingStretchProp)) {
                ImGui::TableSetupColumn(
                    "标签", ImGuiTableColumnFlags_WidthStretch);
                ImGui::TableSetupColumn(
                    "颜色", ImGuiTableColumnFlags_WidthFixed, 76.0f);
                ImGui::TableHeadersRow();

                for (const std::string& tag : tags) {
                    ImGui::PushID(tag.c_str());
                    ImGui::TableNextRow();
                    ImGui::TableSetColumnIndex(0);
                    ImGui::AlignTextToFramePadding();
                    const std::string display_name =
                        TagDisplayName(tag);
                    ImGui::TextUnformatted(display_name.c_str());
                    if (ImGui::BeginPopupContextItem(
                            "##TagContextMenu")) {
                        if (ImGui::MenuItem("删除标签")) {
                            tag_to_delete = tag;
                        }
                        ImGui::EndPopup();
                    }

                    ImGui::TableSetColumnIndex(1);
                    const ImVec4 resolved =
                        ResolveTagColor(state, tag);
                    std::array<float, 3> color{
                        resolved.x, resolved.y, resolved.z};
                    if (ImGui::ColorButton(
                            "##ManagerColorButton",
                            ImVec4(
                                color[0], color[1],
                                color[2], 1.0f),
                            ImGuiColorEditFlags_NoTooltip |
                                ImGuiColorEditFlags_NoDragDrop,
                            ImVec2(
                                ImGui::GetFrameHeight(),
                                ImGui::GetFrameHeight()))) {
                        ImGui::OpenPopup("##ManagerColorPicker");
                    }
                    if (ImGui::BeginPopup(
                            "##ManagerColorPicker")) {
                        ImGui::SetNextItemWidth(
                            ImGui::GetFontSize() * 6.0f);
                        if (ImGui::ColorPicker3(
                                "##ManagerColorValue",
                                color.data(),
                                ImGuiColorEditFlags_NoInputs |
                                    ImGuiColorEditFlags_NoLabel |
                                    ImGuiColorEditFlags_NoSidePreview |
                                    ImGuiColorEditFlags_PickerHueBar |
                                    ImGuiColorEditFlags_DisplayRGB)) {
                            state.tagColors[tag] = color;
                            actions.settingsChanged = true;
                        }
                        ImGui::EndPopup();
                    }
                    ImGui::PopID();
                }
                ImGui::EndTable();
            }
            if (!tag_to_delete.empty()) {
                actions.dataChanged |=
                    nodeService.removeTagFromAllNodes(tag_to_delete);
                if (state.tagColors.erase(tag_to_delete) > 0) {
                    actions.settingsChanged = true;
                }
            }
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("关于")) {
            ImGui::Spacing();
            ImGui::Text("FocusToDo-%s", FOCUSTODO_VERSION);
            ImGui::TextDisabled("专注于项目、任务与时间记录");
            ImGui::Separator();
            ImGui::Spacing();

            if (ImGui::BeginTable(
                    "##AboutInfo", 2,
                    ImGuiTableFlags_RowBg |
                        ImGuiTableFlags_BordersInnerH |
                        ImGuiTableFlags_SizingStretchProp)) {
                ImGui::TableSetupColumn(
                    "项目", ImGuiTableColumnFlags_WidthFixed, 80.0f);
                ImGui::TableSetupColumn(
                    "信息", ImGuiTableColumnFlags_WidthStretch);

                const auto draw_about_row =
                    [](const char* label, const char* value) {
                        ImGui::TableNextRow();
                        ImGui::TableSetColumnIndex(0);
                        ImGui::TextDisabled("%s", label);
                        ImGui::TableSetColumnIndex(1);
                        ImGui::TextWrapped("%s", value);
                    };
                draw_about_row("版本", FOCUSTODO_VERSION);
                draw_about_row("作者", FOCUSTODO_AUTHOR);
                draw_about_row("邮箱", FOCUSTODO_AUTHOR_EMAIL);

                const auto draw_link_row =
                    [](const char* label, const char* url) {
                        ImGui::TableNextRow();
                        ImGui::TableSetColumnIndex(0);
                        ImGui::TextDisabled("%s", label);
                        ImGui::TableSetColumnIndex(1);
                        ImGui::PushStyleColor(
                            ImGuiCol_Text, kAccent);
                        ImGui::TextWrapped("%s", url);
                        ImGui::PopStyleColor();
                        if (ImGui::IsItemHovered()) {
                            ImGui::SetMouseCursor(
                                ImGuiMouseCursor_Hand);
                        }
                        if (ImGui::IsItemClicked()) {
                            OpenExternalUrl(url);
                        }
                    };
                draw_link_row(
                    "Gitee",
                    "https://gitee.com/zhqiii/FocusToDo");
                draw_link_row(
                    "GitHub",
                    "https://github.com/ZHQI-China/FocusToDo");
                ImGui::EndTable();
            }
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }

    ImGui::EndPopup();
}

void UiRoot::renderNodeTree(
    AppState& state, NodeService& nodeService, UiActions& actions,
    const std::string& parentId) {
    const std::vector<const Node*> children = nodeService.childrenOf(parentId);
    for (const Node* node : children) {
        if (state.windowMode == WindowMode::Desktop && node->archived) {
            continue;
        }
        if (!nodeMatchesFilter(*node, nodeService, state.searchText)) {
            continue;
        }

        ImGui::PushID(node->id.c_str());
        const float row_height = NodeRowHeight();
        const std::vector<const Node*> descendants = nodeService.childrenOf(node->id);
        const bool has_children = std::any_of(
            descendants.begin(), descendants.end(),
            [&](const Node* child) {
                return state.windowMode == WindowMode::Home ||
                    !child->archived;
            });
        const ImGuiID open_id = ImGui::GetID("##NodeOpen");
        bool open = ImGui::GetStateStorage()->GetBool(open_id, true);
        if (expand_node_id_after_add_ == node->id) {
            open = true;
            ImGui::GetStateStorage()->SetBool(open_id, true);
            expand_node_id_after_add_.clear();
        }
        if (has_children) {
            if (DrawExpandButton(open)) {
                open = !open;
                ImGui::GetStateStorage()->SetBool(open_id, open);
            }
        } else {
            ImGui::Dummy(ImVec2(row_height, row_height));
        }

        ImGui::SameLine(0.0f, 2.0f);
        if (nodeService.supportsStatus(*node)) {
            const bool derived_status = nodeService.isDerivedStatus(*node);
            const float completion_ratio = nodeService.completionRatio(*node);
            if (DrawStatusButton(
                    node->status, derived_status, completion_ratio)) {
                actions.dataChanged |= nodeService.cycleTaskStatus(node->id);
            }
            if (state.showHoverHelp) {
                ShowStatusTooltip(
                    node->status, derived_status, completion_ratio);
            }
            ImGui::SameLine(0.0f, 3.0f);
        }

        std::string label;
        if (nodeService.isProject(*node)) {
            const ProjectStats stats = nodeService.projectStats(node->id);
            label = node->title + "  " +
                std::to_string(stats.done) + "/" + std::to_string(stats.total);
        } else {
            label = node->title;
        }
        const bool editing_node = edit_node_id_ == node->id;
        const bool editing_tag = edit_tag_node_id_ == node->id;
        if (editing_node) {
            if (edit_node_focus_requested_) {
                ImGui::SetKeyboardFocusHere();
                edit_node_focus_requested_ = false;
            }
            ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
            ImGui::PushStyleVar(
                ImGuiStyleVar_FramePadding,
                ImVec2(
                    6.0f,
                    std::max(1.0f, (row_height - ImGui::GetFontSize()) * 0.5f)));
            const bool submitted = ImGui::InputText(
                "##NodeEditInline", edit_node_buffer_.data(),
                edit_node_buffer_.size(),
                ImGuiInputTextFlags_EnterReturnsTrue |
                    ImGuiInputTextFlags_AutoSelectAll);
            ImGui::PopStyleVar();
            const bool focus_lost =
                ImGui::IsItemDeactivated() ||
                !ImGui::IsWindowFocused(
                    ImGuiFocusedFlags_RootAndChildWindows);
            if (ImGui::IsKeyPressed(ImGuiKey_Escape)) {
                edit_node_id_.clear();
            } else if (submitted || focus_lost) {
                if (edit_node_buffer_[0] != '\0') {
                    NodeHistoryEntry history;
                    history.beforeNodes = nodeService.nodes();
                    history.beforeSelectedNodeId = state.selectedNodeId;
                    if (nodeService.renameNode(
                            node->id, edit_node_buffer_.data())) {
                        history.afterNodes = nodeService.nodes();
                        history.afterSelectedNodeId = state.selectedNodeId;
                        pushNodeHistory(std::move(history));
                        actions.dataChanged = true;
                    }
                }
                edit_node_id_.clear();
            }
        } else if (editing_tag) {
            ImGui::Dummy(
                ImVec2(ImGui::GetContentRegionAvail().x, row_height));
        } else {
            if (ImGui::Selectable(
                    "##NodeSelect", state.selectedNodeId == node->id,
                    0, ImVec2(ImGui::GetContentRegionAvail().x, row_height))) {
                state.selectedNodeId = node->id;
            }
            if (ImGui::IsItemHovered() &&
                ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                edit_tag_node_id_.clear();
                edit_node_id_ = node->id;
                std::snprintf(
                    edit_node_buffer_.data(), edit_node_buffer_.size(),
                    "%s", node->title.c_str());
                edit_node_focus_requested_ = true;
            }
        }
        const ImVec2 item_min = ImGui::GetItemRectMin();
        const ImVec2 item_max = ImGui::GetItemRectMax();
        if (!editing_node && !editing_tag &&
            ImGui::BeginDragDropSource()) {
            ImGui::SetDragDropPayload(
                kNodeDragPayload, node->id.c_str(), node->id.size() + 1);
            ImGui::TextUnformatted(node->title.c_str());
            if (state.showHoverHelp) {
                ImGui::TextDisabled(
                    "上方/下方：同层排序；节点本体：设为子节点");
            }
            ImGui::EndDragDropSource();
        }
        if (!editing_node && !editing_tag &&
            ImGui::BeginDragDropTarget()) {
            if (const ImGuiPayload* payload =
                    ImGui::AcceptDragDropPayload(
                        kNodeDragPayload,
                        ImGuiDragDropFlags_AcceptBeforeDelivery |
                            ImGuiDragDropFlags_AcceptNoDrawDefaultRect)) {
                const char* source_id = payload->Data != nullptr
                    ? static_cast<const char*>(payload->Data)
                    : "";
                const Node* source = nodeService.find(source_id);
                const bool valid_target =
                    source != nullptr && source->id != node->id;
                const float row_height = item_max.y - item_min.y;
                const float edge_height =
                    std::min(9.0f, row_height * 0.30f);
                const float mouse_y = ImGui::GetMousePos().y;
                const bool reorder_before =
                    valid_target && mouse_y < item_min.y + edge_height;
                const bool reorder_after =
                    valid_target && mouse_y >= item_max.y - edge_height;
                if (reorder_before || reorder_after) {
                    const float line_y =
                        reorder_before ? item_min.y : item_max.y;
                    ImGui::GetWindowDrawList()->AddLine(
                        ImVec2(item_min.x, line_y),
                        ImVec2(item_max.x, line_y),
                        ImGui::GetColorU32(kAccent), 3.0f);
                } else if (valid_target) {
                    ImGui::GetWindowDrawList()->AddRect(
                        item_min, item_max, ImGui::GetColorU32(kAccent),
                        3.0f, 0, 2.0f);
                }
                if (payload->IsDelivery() && valid_target) {
                    actions.moveNodeId = source_id;
                    if (reorder_before || reorder_after) {
                        actions.moveParentId = node->parentId;
                        actions.moveRelativeSiblingId = node->id;
                        actions.moveAfterSibling = reorder_after;
                    } else {
                        actions.moveParentId = node->id;
                        actions.moveRelativeSiblingId.clear();
                        actions.moveAfterSibling = false;
                    }
                }
            }
            ImGui::EndDragDropTarget();
        }
        if (!editing_node) {
            const float text_height = ImGui::CalcTextSize(label.c_str()).y;
            const float text_y = item_min.y + (row_height - text_height) * 0.5f;
            const bool timer_visible =
                state.showTaskTimers &&
                (node->trackedMilliseconds > 0 ||
                 node->timerStartedAt > 0);
            const std::string timer_text = timer_visible
                ? FormatTrackedTime(
                    nodeService.elapsedMilliseconds(*node))
                : std::string{};
            const float timer_width = timer_visible
                ? ImGui::CalcTextSize(timer_text.c_str()).x
                : 0.0f;
            const float tag_font_size =
                std::max(10.0f, ImGui::GetFontSize() * 0.72f);
            constexpr float tag_padding_x = 6.0f;
            constexpr float tag_spacing = 4.0f;
            std::vector<std::string> visible_tags;
            if (!editing_tag && state.showTags) {
                for (const std::string& tag : node->tags) {
                    if (IsInternalTag(tag)) continue;
                    visible_tags.push_back(tag);
                }
            }
            const float item_width = item_max.x - item_min.x;
            const float tag_input_width = std::min(
                item_width, std::max(90.0f, item_width * 0.45f));
            const auto pill_width = [&](const std::string& tag) {
                const std::string display_name = TagDisplayName(tag);
                return ImGui::GetFont()->CalcTextSizeA(
                    tag_font_size, 100000.0f, 0.0f,
                    display_name.c_str()).x + tag_padding_x * 2.0f;
            };
            float visible_tag_width = 0.0f;
            for (const std::string& tag : visible_tags) {
                if (visible_tag_width > 0.0f) {
                    visible_tag_width += tag_spacing;
                }
                visible_tag_width += pill_width(tag);
            }
            const float max_tag_width = timer_visible
                ? std::max(
                    0.0f,
                    item_width - timer_width -
                        std::max(64.0f, item_width * 0.24f) - 20.0f)
                : item_width * 0.55f;
            const std::size_t minimum_visible_tags =
                timer_visible ? 0u : 1u;
            while (visible_tags.size() > minimum_visible_tags &&
                   visible_tag_width > max_tag_width) {
                visible_tag_width -=
                    pill_width(visible_tags.front()) + tag_spacing;
                visible_tags.erase(visible_tags.begin());
            }
            const float tag_width = editing_tag
                ? tag_input_width
                : visible_tag_width;
            const float tag_x = editing_tag
                ? item_max.x - tag_input_width
                : (visible_tags.empty()
                    ? item_max.x
                    : std::max(
                        item_min.x, item_max.x - tag_width - 7.0f));
            const float label_width =
                ImGui::CalcTextSize(label.c_str()).x;
            const float content_right =
                std::max(item_min.x, tag_x - 7.0f);
            const float timer_x = timer_visible
                ? std::max(
                    item_min.x,
                    std::min(
                        item_min.x + label_width + 8.0f,
                        content_right - timer_width))
                : content_right;
            const float label_clip_right = timer_visible
                ? std::max(item_min.x, timer_x - 5.0f)
                : content_right;
            ImDrawList* row_draw_list = ImGui::GetWindowDrawList();
            row_draw_list->PushClipRect(
                item_min,
                ImVec2(label_clip_right, item_max.y),
                true);
            row_draw_list->AddText(
                ImVec2(item_min.x, text_y), ImGui::GetColorU32(ImGuiCol_Text),
                label.c_str());
            row_draw_list->PopClipRect();
            if (timer_visible) {
                row_draw_list->PushClipRect(
                    ImVec2(item_min.x, item_min.y),
                    ImVec2(content_right, item_max.y),
                    true);
                row_draw_list->AddText(
                    ImVec2(timer_x, text_y),
                    node->timerStartedAt > 0
                        ? ImGui::GetColorU32(kAccent)
                        : (node->status == TaskStatus::Done
                            ? ImGui::GetColorU32(
                                kCompletedStatusColor)
                            : ImGui::GetColorU32(
                                ImGuiCol_TextDisabled)),
                    timer_text.c_str());
                row_draw_list->PopClipRect();
            }
            if (!visible_tags.empty()) {
                const float pill_height = tag_font_size + 4.0f;
                const float pill_y =
                    item_min.y + (row_height - pill_height) * 0.5f;
                float pill_x = tag_x;
                for (const std::string& tag : visible_tags) {
                    const std::string display_name = TagDisplayName(tag);
                    const float width = pill_width(tag);
                    const ImVec4 color = ResolveTagColor(state, tag);
                    row_draw_list->AddRectFilled(
                        ImVec2(pill_x, pill_y),
                        ImVec2(pill_x + width, pill_y + pill_height),
                        ImGui::GetColorU32(color), pill_height * 0.42f);
                    row_draw_list->AddText(
                        ImGui::GetFont(), tag_font_size,
                        ImVec2(
                            pill_x + tag_padding_x,
                            pill_y + (pill_height - tag_font_size) * 0.5f),
                        TagTextColor(color), display_name.c_str());
                    pill_x += width + tag_spacing;
                }
            }
            if (nodeService.supportsStatus(*node) &&
                node->status == TaskStatus::Done) {
                const float text_width = ImGui::CalcTextSize(label.c_str()).x;
                const float line_y = (item_min.y + item_max.y) * 0.5f;
                row_draw_list->AddLine(
                    ImVec2(item_min.x, line_y),
                    ImVec2(std::min(
                        item_min.x + text_width,
                        timer_visible
                            ? label_clip_right
                            : ((editing_tag || !visible_tags.empty())
                                ? tag_x - 7.0f
                                : item_max.x)),
                        line_y),
                    ImGui::GetColorU32(kCompletedStatusColor), 2.6f);
            }

            if (editing_tag) {
                const ImVec2 restore_cursor = ImGui::GetCursorScreenPos();
                ImGui::SetCursorScreenPos(ImVec2(tag_x, item_min.y));
                if (edit_tag_focus_requested_) {
                    ImGui::SetKeyboardFocusHere();
                    edit_tag_focus_requested_ = false;
                }
                const float color_button_width = row_height;
                const float text_input_width = std::max(
                    48.0f,
                    tag_input_width - color_button_width - 3.0f);
                ImGui::SetNextItemWidth(text_input_width);
                ImGui::PushStyleVar(
                    ImGuiStyleVar_FramePadding,
                    ImVec2(
                        6.0f,
                        std::max(
                            1.0f,
                            (row_height - ImGui::GetFontSize()) * 0.5f)));
                const bool submitted = ImGui::InputTextWithHint(
                    "##TagEditInline", "输入标签",
                    custom_tag_buffer_.data(), custom_tag_buffer_.size(),
                    ImGuiInputTextFlags_EnterReturnsTrue |
                        ImGuiInputTextFlags_AutoSelectAll);
                ImGui::PopStyleVar();
                const bool input_hovered = ImGui::IsItemHovered();
                ImGui::SameLine(0.0f, 3.0f);
                const ImVec4 selected_color(
                    edit_tag_color_[0], edit_tag_color_[1],
                    edit_tag_color_[2], 1.0f);
                if (ImGui::ColorButton(
                        "##TagColorButton", selected_color,
                        ImGuiColorEditFlags_NoTooltip |
                            ImGuiColorEditFlags_NoDragDrop,
                        ImVec2(color_button_width, color_button_width))) {
                    ImGui::OpenPopup("##TagColorPicker");
                }
                const bool color_hovered = ImGui::IsItemHovered();
                const bool color_active = ImGui::IsItemActive();
                bool color_popup_open =
                    ImGui::IsPopupOpen("##TagColorPicker");
                if (ImGui::BeginPopup("##TagColorPicker")) {
                    color_popup_open = true;
                    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 6.0f);
                    ImGui::ColorPicker3(
                        "##TagColorPickerValue", edit_tag_color_.data(),
                        ImGuiColorEditFlags_NoInputs |
                            ImGuiColorEditFlags_NoLabel |
                            ImGuiColorEditFlags_NoSidePreview |
                            ImGuiColorEditFlags_PickerHueBar |
                            ImGuiColorEditFlags_DisplayRGB);
                    ImGui::EndPopup();
                }
                const bool clicked_elsewhere =
                    ImGui::IsMouseClicked(ImGuiMouseButton_Left) &&
                    !input_hovered && !color_hovered &&
                    !color_active && !color_popup_open;
                const bool focus_lost =
                    clicked_elsewhere ||
                    !ImGui::IsWindowFocused(
                        ImGuiFocusedFlags_RootAndChildWindows);
                if (ImGui::IsKeyPressed(ImGuiKey_Escape)) {
                    edit_tag_node_id_.clear();
                } else if (submitted || focus_lost) {
                    const std::string tag =
                        NormalizeCustomTag(custom_tag_buffer_.data());
                    const bool tag_exists = std::find(
                        node->tags.begin(), node->tags.end(), tag) !=
                        node->tags.end();
                    if (!tag.empty() && !IsProtectedTag(tag) && !tag_exists) {
                        actions.dataChanged |=
                            nodeService.toggleTag(node->id, tag);
                        state.tagColors[tag] = edit_tag_color_;
                        actions.settingsChanged = true;
                    }
                    edit_tag_node_id_.clear();
                }
                ImGui::SetCursorScreenPos(restore_cursor);
            } else if (ImGui::BeginPopupContextItem("##NodeContext")) {
            if (state.windowMode == WindowMode::Desktop &&
                ImGui::MenuItem("添加子任务")) {
                pending_add_node_ = true;
                pending_add_parent_id_ = node->id;
                ImGui::GetStateStorage()->SetBool(
                    ImGui::GetID("##NodeOpen"), true);
            }
            const bool timer_running = node->timerStartedAt > 0;
            const bool has_tracked_time =
                timer_running || node->trackedMilliseconds > 0;
            if (timer_running) {
                if (ImGui::MenuItem("暂停计时")) {
                    actions.dataChanged |=
                        nodeService.pauseTimer(node->id);
                }
            } else if (ImGui::MenuItem(
                           has_tracked_time
                               ? "继续计时"
                               : "开始计时")) {
                actions.dataChanged |=
                    nodeService.startTimer(node->id);
            }
            if (has_tracked_time) {
                const bool completes_task =
                    nodeService.supportsStatus(*node) &&
                    !nodeService.isDerivedStatus(*node);
                if (ImGui::MenuItem(
                        completes_task
                            ? "结束计时并完成任务"
                            : "结束计时")) {
                    actions.dataChanged |=
                        nodeService.finishTimer(node->id);
                }
                if (ImGui::MenuItem("清除计时")) {
                    actions.dataChanged |=
                        nodeService.clearTimer(node->id);
                }
            }
            ImGui::Separator();
            if (ImGui::BeginMenu("标签")) {
                std::vector<std::string> available_tags;
                for (const Node& candidate : nodeService.nodes()) {
                    for (const std::string& tag : candidate.tags) {
                        if (IsProtectedTag(tag) || std::find(
                                available_tags.begin(), available_tags.end(), tag) !=
                                available_tags.end()) {
                            continue;
                        }
                        available_tags.push_back(tag);
                    }
                }
                std::sort(available_tags.begin(), available_tags.end());
                for (const std::string& tag : available_tags) {
                    const bool selected = std::find(
                        node->tags.begin(), node->tags.end(), tag) != node->tags.end();
                    if (ImGui::MenuItem(tag.c_str(), nullptr, selected)) {
                        actions.dataChanged |= nodeService.toggleTag(node->id, tag);
                    }
                }
                if (!available_tags.empty()) ImGui::Separator();
                if (ImGui::MenuItem("添加自定义标签…")) {
                    edit_node_id_.clear();
                    edit_tag_node_id_ = node->id;
                    custom_tag_buffer_[0] = '\0';
                    edit_tag_color_ = {0.32f, 0.42f, 0.96f};
                    edit_tag_focus_requested_ = true;
                }
                ImGui::EndMenu();
            }
            ImGui::Separator();
            if (state.windowMode == WindowMode::Desktop) {
                const bool can_archive =
                    nodeService.canArchiveNode(node->id);
                if (ImGui::MenuItem(
                        "归档", nullptr, false, can_archive)) {
                    pending_archive_node_id_ = node->id;
                }
                ImGui::Separator();
            } else if (node->archived) {
                if (ImGui::MenuItem("取消归档")) {
                    pending_unarchive_node_id_ = node->id;
                }
                ImGui::Separator();
            }
            if (ImGui::MenuItem("删除节点")) {
                pending_delete_node_id_ = node->id;
            }
                ImGui::EndPopup();
            }
        }

        if (open && has_children) {
            ImGui::Indent(kNodeButtonSize * 0.75f);
            renderNodeTree(state, nodeService, actions, node->id);
            ImGui::Unindent(kNodeButtonSize * 0.75f);
        }
        ImGui::PopID();
    }

    if (parentId.empty()) {
        const ImVec2 available = ImGui::GetContentRegionAvail();
        ImGui::InvisibleButton(
            "##RootDropTarget",
            ImVec2(std::max(1.0f, available.x), std::max(30.0f, available.y)));
        if (ImGui::IsItemClicked()) {
            state.selectedNodeId.clear();
        }
        if (state.desktopMinimal &&
            ImGui::IsItemHovered() &&
            ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
            state.desktopMinimal = false;
            actions.minimalModeChanged = true;
            if (state.minimalAutoAlwaysOnTop) {
                state.desktopAlwaysOnTop = state.alwaysOnTopBeforeMinimal;
                actions.topMostChanged = true;
            }
        }
        if (ImGui::BeginDragDropTarget()) {
            if (const ImGuiPayload* payload =
                    ImGui::AcceptDragDropPayload(kNodeDragPayload)) {
                if (payload->IsDelivery() && payload->Data != nullptr) {
                    actions.moveNodeId =
                        static_cast<const char*>(payload->Data);
                    actions.moveParentId.clear();
                    actions.moveRelativeSiblingId.clear();
                    actions.moveAfterSibling = false;
                }
            }
            ImGui::EndDragDropTarget();
        }
    }
}

bool UiRoot::nodeMatchesFilter(
    const Node& node, const NodeService& service, const std::string& filter) const {
    if (filter.empty()) {
        return true;
    }
    const bool tag_filter = filter.front() == '#';
    if ((!tag_filter && node.title.find(filter) != std::string::npos) ||
        (tag_filter &&
         std::any_of(
             node.tags.begin(), node.tags.end(),
             [&](const std::string& tag) {
                 return tag.find(filter) != std::string::npos;
             }))) {
        return true;
    }
    for (const Node* child : service.childrenOf(node.id)) {
        if (nodeMatchesFilter(*child, service, filter)) {
            return true;
        }
    }
    return false;
}

} // namespace focustodo
