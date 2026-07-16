#pragma once

#include "app/app_state.h"
#include "service/node_service.h"

#include <array>

namespace focustodo {

class UiRoot {
public:
    void initializeTheme(ThemeStyle themeStyle);
    UiActions render(AppState& state, NodeService& nodeService);

private:
    void renderTitleBar(AppState& state, UiActions& actions);
    void renderHome(AppState& state, NodeService& nodeService, UiActions& actions);
    void renderDesktop(AppState& state, NodeService& nodeService, UiActions& actions);
    void renderSettings(AppState& state, UiActions& actions);
    void renderNodeDialogs(
        AppState& state, NodeService& nodeService, UiActions& actions);
    void renderNodeTree(
        AppState& state, NodeService& nodeService, UiActions& actions,
        const std::string& parentId);
    bool nodeMatchesFilter(const Node& node, const NodeService& service, const std::string& filter) const;

    std::array<char, 160> new_project_buffer_{};
    std::array<char, 256> quick_add_buffer_{};
    std::array<char, 160> search_buffer_{};
    std::array<char, 160> context_add_buffer_{};
    std::array<char, 96> custom_tag_buffer_{};
    bool settings_popup_requested_ = false;
    bool settings_popup_open_ = false;
    bool add_child_popup_requested_ = false;
    bool add_child_popup_open_ = false;
    bool custom_tag_popup_requested_ = false;
    bool custom_tag_popup_open_ = false;
    std::string add_child_parent_id_;
    std::string custom_tag_node_id_;
    std::string pending_delete_node_id_;
};

} // namespace focustodo
