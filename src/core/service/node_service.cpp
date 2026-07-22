#include "service/node_service.h"

#include <algorithm>
#include <chrono>
#include <utility>

namespace focustodo {
namespace {

bool HasTag(const Node& node, const char* tag) {
    return std::find(node.tags.begin(), node.tags.end(), tag) != node.tags.end();
}

constexpr char kArchivedTag[] = "#归档";

Timestamp NowTimestamp() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::system_clock::now().time_since_epoch())
        .count();
}

Timestamp ResolveTimestamp(Timestamp timestamp) {
    return timestamp > 0 ? timestamp : NowTimestamp();
}

void MarkUpdated(Node& node, Timestamp timestamp = NowTimestamp()) {
    node.updatedAt = std::max(timestamp, node.updatedAt + 1);
}

void ApplyStatus(Node& node, TaskStatus status, Timestamp timestamp) {
    if (node.status == status) {
        return;
    }
    node.status = status;
    MarkUpdated(node, timestamp);
    node.completedAt =
        status == TaskStatus::Done ? node.updatedAt : 0;
}

} // namespace

std::vector<Node>& NodeService::nodes() {
    return nodes_;
}

const std::vector<Node>& NodeService::nodes() const {
    return nodes_;
}

void NodeService::replace(std::vector<Node> nodes) {
    nodes_ = std::move(nodes);
    for (Node& node : nodes_) {
        node.trackedMilliseconds =
            std::max<Timestamp>(0, node.trackedMilliseconds);
        node.timerStartedAt =
            std::max<Timestamp>(0, node.timerStartedAt);
        if (node.type == NodeType::Project && !HasTag(node, "#project")) {
            node.tags.push_back("#project");
        }
        if (supportsStatus(node) && node.status == TaskStatus::None) {
            node.status = TaskStatus::Todo;
        }
        const auto archived_tag = std::find(
            node.tags.begin(), node.tags.end(), kArchivedTag);
        if (node.archived && archived_tag == node.tags.end()) {
            node.tags.push_back(kArchivedTag);
        } else if (!node.archived && archived_tag != node.tags.end()) {
            node.tags.erase(archived_tag);
        }
    }
    for (Node& node : nodes_) {
        if (supportsStatus(node) && !isDerivedStatus(node) &&
            node.status != TaskStatus::Todo && node.status != TaskStatus::Done) {
            node.status = TaskStatus::Todo;
        }
    }
    refreshDerivedStatuses();
}

void NodeService::createSeedData() {
    if (!nodes_.empty()) {
        return;
    }

    const std::string project_id =
        addNode("完成 FocusToDo 雏形", NodeType::Project).id;
    const std::string first_done_id =
        addNode("搭建跨平台应用接口", NodeType::Task, project_id).id;
    const std::string second_done_id =
        addNode("实现 Home 主界面", NodeType::Task, project_id).id;
    cycleTaskStatus(first_done_id);
    cycleTaskStatus(second_done_id);
    addNode("实现桌面窗口模式", NodeType::Task, project_id).status = TaskStatus::Todo;
    addNode("验证透明无边框窗口", NodeType::Task, project_id).status = TaskStatus::Todo;

    Node& second_project = addNode("准备第一个可用版本", NodeType::Project);
    const std::string second_id = second_project.id;
    addNode("完善任务树交互", NodeType::Task, second_id).status = TaskStatus::Todo;
    addNode("增加设置页面", NodeType::Task, second_id).status = TaskStatus::Todo;
    addNode("界面设计记录", NodeType::Note, second_id);
}

Node& NodeService::addNode(std::string title, NodeType type, std::string parentId) {
    Node node;
    node.id = makeId();
    node.parentId = std::move(parentId);
    node.title = std::move(title);
    node.type = type;
    if (type == NodeType::Project) {
        node.tags.push_back("#project");
    }
    node.status = type == NodeType::Task || type == NodeType::Project
        ? TaskStatus::Todo
        : TaskStatus::None;
    node.createdAt = NowTimestamp();
    node.updatedAt = node.createdAt;
    nodes_.push_back(std::move(node));
    refreshDerivedStatuses();
    return nodes_.back();
}

Node& NodeService::addInboxTask(std::string title) {
    Node& task = addNode(std::move(title), NodeType::Task);
    task.tags.push_back("#inbox");
    return task;
}

bool NodeService::renameNode(const std::string& id, std::string title) {
    Node* node = find(id);
    if (node == nullptr || title.empty() || node->title == title) {
        return false;
    }
    node->title = std::move(title);
    MarkUpdated(*node);
    return true;
}

bool NodeService::toggleTag(const std::string& id, const std::string& tag) {
    Node* node = find(id);
    if (node == nullptr || tag.empty()) {
        return false;
    }
    const auto existing = std::find(node->tags.begin(), node->tags.end(), tag);
    if (existing == node->tags.end()) {
        node->tags.push_back(tag);
    } else {
        node->tags.erase(existing);
    }
    if (supportsStatus(*node) && node->status == TaskStatus::None) {
        node->status = TaskStatus::Todo;
    } else if (!supportsStatus(*node)) {
        node->status = TaskStatus::None;
    }
    MarkUpdated(*node);
    refreshDerivedStatuses();
    return true;
}

bool NodeService::removeTagFromAllNodes(const std::string& tag) {
    if (tag.empty()) {
        return false;
    }
    bool removed = false;
    for (Node& node : nodes_) {
        const auto new_end =
            std::remove(node.tags.begin(), node.tags.end(), tag);
        if (new_end != node.tags.end()) {
            node.tags.erase(new_end, node.tags.end());
            MarkUpdated(node);
            removed = true;
        }
    }
    if (removed) {
        refreshDerivedStatuses();
    }
    return removed;
}

bool NodeService::moveNode(
    const std::string& id, const std::string& newParentId,
    const std::string& relativeSiblingId, bool insertAfterSibling) {
    const auto node_it = std::find_if(
        nodes_.begin(), nodes_.end(),
        [&](const Node& candidate) { return candidate.id == id; });
    if (node_it == nodes_.end() || id == newParentId) {
        return false;
    }
    const bool parent_changed = node_it->parentId != newParentId;
    if (!parent_changed && relativeSiblingId.empty()) {
        return false;
    }
    if (!newParentId.empty()) {
        const Node* new_parent = find(newParentId);
        if (new_parent == nullptr || isDescendantOf(*new_parent, id)) {
            return false;
        }
    }
    if (!relativeSiblingId.empty()) {
        const Node* sibling = find(relativeSiblingId);
        if (sibling == nullptr || sibling->id == id ||
            sibling->parentId != newParentId) {
            return false;
        }
    }

    Node moving_node = std::move(*node_it);
    nodes_.erase(node_it);
    moving_node.parentId = newParentId;
    MarkUpdated(moving_node);
    const auto inbox_tag = std::find(
        moving_node.tags.begin(), moving_node.tags.end(), "#inbox");
    if (moving_node.type == NodeType::Task && newParentId.empty()) {
        if (inbox_tag == moving_node.tags.end()) {
            moving_node.tags.push_back("#inbox");
        }
    } else if (inbox_tag != moving_node.tags.end()) {
        moving_node.tags.erase(inbox_tag);
    }

    auto insertion_it = nodes_.end();
    if (!relativeSiblingId.empty()) {
        insertion_it = std::find_if(
            nodes_.begin(), nodes_.end(),
            [&](const Node& candidate) {
                return candidate.id == relativeSiblingId;
            });
        if (insertAfterSibling && insertion_it != nodes_.end()) {
            ++insertion_it;
        }
    }
    nodes_.insert(insertion_it, std::move(moving_node));
    refreshDerivedStatuses();
    return true;
}

bool NodeService::cycleTaskStatus(const std::string& id) {
    Node* node = find(id);
    if (node == nullptr || !supportsStatus(*node) || isDerivedStatus(*node)) {
        return false;
    }
    ApplyStatus(
        *node,
        node->status == TaskStatus::Done
            ? TaskStatus::Todo
            : TaskStatus::Done,
        NowTimestamp());
    refreshDerivedStatuses();
    return true;
}

bool NodeService::startTimer(
    const std::string& id, Timestamp now) {
    Node* node = find(id);
    if (node == nullptr || node->timerStartedAt > 0) {
        return false;
    }
    const Timestamp timestamp = ResolveTimestamp(now);
    node->timerStartedAt = timestamp;
    if (supportsStatus(*node) && !isDerivedStatus(*node) &&
        node->status == TaskStatus::Done) {
        ApplyStatus(*node, TaskStatus::Todo, timestamp);
    } else {
        MarkUpdated(*node, timestamp);
    }
    refreshDerivedStatuses();
    return true;
}

bool NodeService::pauseTimer(
    const std::string& id, Timestamp now) {
    Node* node = find(id);
    if (node == nullptr || node->timerStartedAt <= 0) {
        return false;
    }
    const Timestamp timestamp = ResolveTimestamp(now);
    node->trackedMilliseconds +=
        std::max<Timestamp>(0, timestamp - node->timerStartedAt);
    node->timerStartedAt = 0;
    MarkUpdated(*node, timestamp);
    return true;
}

bool NodeService::pauseAllTimers(Timestamp now) {
    const Timestamp timestamp = ResolveTimestamp(now);
    bool paused = false;
    for (Node& node : nodes_) {
        if (node.timerStartedAt <= 0) {
            continue;
        }
        node.trackedMilliseconds +=
            std::max<Timestamp>(0, timestamp - node.timerStartedAt);
        node.timerStartedAt = 0;
        MarkUpdated(node, timestamp);
        paused = true;
    }
    return paused;
}

bool NodeService::finishTimer(
    const std::string& id, Timestamp now) {
    Node* node = find(id);
    if (node == nullptr ||
        (node->timerStartedAt <= 0 &&
         node->trackedMilliseconds <= 0)) {
        return false;
    }
    const Timestamp timestamp = ResolveTimestamp(now);
    if (node->timerStartedAt > 0) {
        node->trackedMilliseconds +=
            std::max<Timestamp>(
                0, timestamp - node->timerStartedAt);
        node->timerStartedAt = 0;
    }
    if (supportsStatus(*node) && !isDerivedStatus(*node)) {
        if (node->status != TaskStatus::Done) {
            ApplyStatus(*node, TaskStatus::Done, timestamp);
        } else {
            MarkUpdated(*node, timestamp);
        }
    } else {
        MarkUpdated(*node, timestamp);
    }
    refreshDerivedStatuses();
    return true;
}

bool NodeService::clearTimer(
    const std::string& id, Timestamp now) {
    Node* node = find(id);
    if (node == nullptr ||
        (node->timerStartedAt <= 0 &&
         node->trackedMilliseconds <= 0)) {
        return false;
    }
    node->timerStartedAt = 0;
    node->trackedMilliseconds = 0;
    MarkUpdated(*node, ResolveTimestamp(now));
    return true;
}

bool NodeService::canArchiveNode(const std::string& id) const {
    const Node* node = find(id);
    if (node == nullptr || node->archived) {
        return false;
    }

    bool has_subtask = false;
    for (const Node& child : nodes_) {
        if (child.parentId != id || !supportsStatus(child)) {
            continue;
        }
        has_subtask = true;
        if (child.status != TaskStatus::Done) {
            return false;
        }
    }
    return has_subtask;
}

bool NodeService::archiveNode(const std::string& id) {
    if (!canArchiveNode(id)) {
        return false;
    }
    Node* node = find(id);
    node->archived = true;
    if (!HasTag(*node, kArchivedTag)) {
        node->tags.push_back(kArchivedTag);
    }
    MarkUpdated(*node);
    return true;
}

bool NodeService::unarchiveNode(const std::string& id) {
    Node* node = find(id);
    if (node == nullptr || !node->archived) {
        return false;
    }
    node->archived = false;
    const auto archived_tag = std::find(
        node->tags.begin(), node->tags.end(), kArchivedTag);
    if (archived_tag != node->tags.end()) {
        node->tags.erase(archived_tag);
    }
    MarkUpdated(*node);
    return true;
}

bool NodeService::removeNode(const std::string& id) {
    const auto old_size = nodes_.size();
    nodes_.erase(
        std::remove_if(nodes_.begin(), nodes_.end(), [&](const Node& node) {
            return node.id == id || isDescendantOf(node, id);
        }),
        nodes_.end());
    refreshDerivedStatuses();
    return nodes_.size() != old_size;
}

Node* NodeService::find(const std::string& id) {
    const auto it = std::find_if(nodes_.begin(), nodes_.end(), [&](const Node& node) {
        return node.id == id;
    });
    return it == nodes_.end() ? nullptr : &*it;
}

const Node* NodeService::find(const std::string& id) const {
    const auto it = std::find_if(nodes_.begin(), nodes_.end(), [&](const Node& node) {
        return node.id == id;
    });
    return it == nodes_.end() ? nullptr : &*it;
}

std::vector<const Node*> NodeService::childrenOf(const std::string& parentId) const {
    std::vector<const Node*> children;
    for (const Node& node : nodes_) {
        if (node.parentId == parentId) {
            children.push_back(&node);
        }
    }
    return children;
}

bool NodeService::supportsStatus(const Node& node) const {
    return node.type == NodeType::Task || isProject(node);
}

bool NodeService::isProject(const Node& node) const {
    return node.type == NodeType::Project || HasTag(node, "#project");
}

bool NodeService::isDerivedStatus(const Node& node) const {
    if (isProject(node)) {
        return true;
    }
    return std::any_of(nodes_.begin(), nodes_.end(), [&](const Node& child) {
        return child.parentId == node.id && supportsStatus(child);
    });
}

float NodeService::completionRatio(const Node& node) const {
    if (!isDerivedStatus(node)) {
        return node.status == TaskStatus::Done ? 1.0f : 0.0f;
    }
    int completed = 0;
    int total = 0;
    std::vector<std::string> active_nodes;
    collectLeafProgress(node, completed, total, active_nodes);
    return total > 0
        ? static_cast<float>(completed) / static_cast<float>(total)
        : 0.0f;
}

Timestamp NodeService::elapsedMilliseconds(
    const Node& node, Timestamp now) const {
    Timestamp elapsed =
        std::max<Timestamp>(0, node.trackedMilliseconds);
    if (node.timerStartedAt > 0) {
        elapsed += std::max<Timestamp>(
            0, ResolveTimestamp(now) - node.timerStartedAt);
    }
    return elapsed;
}

std::vector<ProjectTimeStats> NodeService::projectTimeStats(
    Timestamp now) const {
    const Timestamp timestamp = ResolveTimestamp(now);
    std::vector<ProjectTimeStats> result;
    for (const Node& node : nodes_) {
        if (isProject(node)) {
            result.push_back({node.id, node.title, 0});
        }
    }
    for (const Node& node : nodes_) {
        const Timestamp elapsed =
            elapsedMilliseconds(node, timestamp);
        if (elapsed <= 0) {
            continue;
        }
        const Node* current = &node;
        std::vector<std::string> visited;
        while (current != nullptr &&
               std::find(
                   visited.begin(), visited.end(), current->id) ==
                   visited.end()) {
            visited.push_back(current->id);
            if (isProject(*current)) {
                const auto project = std::find_if(
                    result.begin(), result.end(),
                    [&](const ProjectTimeStats& stats) {
                        return stats.projectId == current->id;
                    });
                if (project != result.end()) {
                    project->trackedMilliseconds += elapsed;
                }
                break;
            }
            current = current->parentId.empty()
                ? nullptr
                : find(current->parentId);
        }
    }
    return result;
}

Timestamp NodeService::currentTimestamp() {
    return NowTimestamp();
}

void NodeService::collectLeafProgress(
    const Node& node, int& completed, int& total,
    std::vector<std::string>& activeNodes) const {
    if (std::find(activeNodes.begin(), activeNodes.end(), node.id) != activeNodes.end()) {
        return;
    }
    activeNodes.push_back(node.id);

    for (const Node& child : nodes_) {
        if (child.parentId != node.id || !supportsStatus(child)) {
            continue;
        }
        if (isDerivedStatus(child)) {
            collectLeafProgress(child, completed, total, activeNodes);
        } else {
            ++total;
            if (child.status == TaskStatus::Done) {
                ++completed;
            }
        }
    }
    activeNodes.pop_back();
}

TaskStatus NodeService::calculateDerivedStatus(
    const Node& node, std::vector<std::string>& activeNodes) const {
    if (std::find(activeNodes.begin(), activeNodes.end(), node.id) != activeNodes.end()) {
        return TaskStatus::Todo;
    }
    activeNodes.push_back(node.id);

    bool has_subtask = false;
    bool all_todo = true;
    bool all_done = true;
    for (const Node& child : nodes_) {
        if (child.parentId != node.id || !supportsStatus(child)) {
            continue;
        }
        has_subtask = true;
        const TaskStatus child_status = isDerivedStatus(child)
            ? calculateDerivedStatus(child, activeNodes)
            : child.status;
        all_todo = all_todo && child_status == TaskStatus::Todo;
        all_done = all_done && child_status == TaskStatus::Done;
    }
    activeNodes.pop_back();

    if (!has_subtask) return TaskStatus::Todo;
    if (all_todo) return TaskStatus::Todo;
    if (all_done) return TaskStatus::Done;
    return TaskStatus::Doing;
}

void NodeService::refreshDerivedStatuses() {
    const Timestamp timestamp = NowTimestamp();
    for (Node& node : nodes_) {
        if (isDerivedStatus(node)) {
            std::vector<std::string> active_nodes;
            ApplyStatus(
                node, calculateDerivedStatus(node, active_nodes),
                timestamp);
        }
    }
}

ProjectStats NodeService::projectStats(const std::string& projectId) const {
    ProjectStats stats;
    for (const Node& node : nodes_) {
        if (node.type == NodeType::Task && isDescendantOf(node, projectId)) {
            ++stats.total;
            if (node.status == TaskStatus::Done) {
                ++stats.done;
            }
        }
    }
    return stats;
}

int NodeService::projectCount() const {
    return static_cast<int>(std::count_if(nodes_.begin(), nodes_.end(), [](const Node& node) {
        return node.type == NodeType::Project || HasTag(node, "#project");
    }));
}

int NodeService::openTaskCount() const {
    return static_cast<int>(std::count_if(nodes_.begin(), nodes_.end(), [](const Node& node) {
        return node.type == NodeType::Task && node.status != TaskStatus::Done;
    }));
}

int NodeService::doneTaskCount() const {
    return static_cast<int>(std::count_if(nodes_.begin(), nodes_.end(), [](const Node& node) {
        return node.type == NodeType::Task && node.status == TaskStatus::Done;
    }));
}

bool NodeService::isDescendantOf(const Node& node, const std::string& parentId) const {
    std::string current = node.parentId;
    while (!current.empty()) {
        if (current == parentId) {
            return true;
        }
        const Node* parent = find(current);
        if (parent == nullptr || parent->parentId == current) {
            break;
        }
        current = parent->parentId;
    }
    return false;
}

std::string NodeService::makeId() {
    const auto ticks = std::chrono::steady_clock::now().time_since_epoch().count();
    return "node-" + std::to_string(ticks) + "-" + std::to_string(nextId_++);
}

} // namespace focustodo
