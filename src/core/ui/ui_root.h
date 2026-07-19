#pragma once

#include "app/app_state.h"
#include "service/node_service.h"

#include <array>
#include <set>
#include <vector>

namespace focustodo {

class UiRoot {
public:
    void initializeTheme(ThemeStyle themeStyle);
    UiActions render(AppState& state, NodeService& nodeService);

private:
    enum class HomePage {
        Projects,
        Timeline,
    };

    struct NodeHistoryEntry {
        std::vector<Node> beforeNodes;
        std::vector<Node> afterNodes;
        std::string beforeSelectedNodeId;
        std::string afterSelectedNodeId;
    };

    void pushNodeHistory(NodeHistoryEntry entry);
    bool undoNodeOperation(AppState& state, NodeService& nodeService);
    bool redoNodeOperation(AppState& state, NodeService& nodeService);
    void renderTitleBar(AppState& state, UiActions& actions);
    void renderHome(AppState& state, NodeService& nodeService, UiActions& actions);
    void renderTimelineArchive(
        AppState& state, const NodeService& nodeService);
    void renderDesktop(AppState& state, NodeService& nodeService, UiActions& actions);
    void renderSettings(
        AppState& state, NodeService& nodeService, UiActions& actions);
    void renderNodeTree(
        AppState& state, NodeService& nodeService, UiActions& actions,
        const std::string& parentId);
    bool nodeMatchesFilter(const Node& node, const NodeService& service, const std::string& filter) const;

    std::array<char, 160> search_buffer_{};
    std::array<char, 96> custom_tag_buffer_{};
    std::array<char, 256> edit_node_buffer_{};
    std::array<float, 3> edit_tag_color_{0.32f, 0.42f, 0.96f};
    bool settings_popup_requested_ = false;
    bool settings_popup_open_ = false;
    bool edit_node_focus_requested_ = false;
    bool edit_tag_focus_requested_ = false;
    std::string edit_node_id_;
    std::string edit_tag_node_id_;
    bool pending_add_node_ = false;
    std::string pending_add_parent_id_;
    std::string expand_node_id_after_add_;
    std::string pending_delete_node_id_;
    std::vector<NodeHistoryEntry> undo_history_;
    std::vector<NodeHistoryEntry> redo_history_;
    HomePage home_page_ = HomePage::Projects;
    int timeline_filter_ = 0;
    std::set<std::string> collapsed_timeline_days_;
    bool node_history_recorded_this_frame_ = false;
    bool node_history_applied_this_frame_ = false;
};

} // namespace focustodo
