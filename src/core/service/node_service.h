#pragma once

#include "model/node.h"

#include <string>
#include <vector>

namespace focustodo {

class NodeService {
public:
    std::vector<Node>& nodes();
    const std::vector<Node>& nodes() const;
    void replace(std::vector<Node> nodes);
    void createSeedData();

    Node& addNode(std::string title, NodeType type, std::string parentId = {});
    Node& addInboxTask(std::string title);
    bool renameNode(const std::string& id, std::string title);
    bool toggleTag(const std::string& id, const std::string& tag);
    bool removeTagFromAllNodes(const std::string& tag);
    bool moveNode(
        const std::string& id, const std::string& newParentId,
        const std::string& relativeSiblingId = {},
        bool insertAfterSibling = false);
    bool cycleTaskStatus(const std::string& id);
    bool startTimer(const std::string& id, Timestamp now = 0);
    bool pauseTimer(const std::string& id, Timestamp now = 0);
    bool pauseAllTimers(Timestamp now = 0);
    bool finishTimer(const std::string& id, Timestamp now = 0);
    bool clearTimer(const std::string& id, Timestamp now = 0);
    bool canArchiveNode(const std::string& id) const;
    bool archiveNode(const std::string& id);
    bool unarchiveNode(const std::string& id);
    bool removeNode(const std::string& id);

    Node* find(const std::string& id);
    const Node* find(const std::string& id) const;
    std::vector<const Node*> childrenOf(const std::string& parentId) const;
    bool isProject(const Node& node) const;
    bool supportsStatus(const Node& node) const;
    bool isDerivedStatus(const Node& node) const;
    float completionRatio(const Node& node) const;
    Timestamp elapsedMilliseconds(
        const Node& node, Timestamp now = 0) const;
    std::vector<ProjectTimeStats> projectTimeStats(
        Timestamp now = 0) const;
    ProjectStats projectStats(const std::string& projectId) const;
    static Timestamp currentTimestamp();

    int projectCount() const;
    int openTaskCount() const;
    int doneTaskCount() const;

private:
    TaskStatus calculateDerivedStatus(
        const Node& node, std::vector<std::string>& activeNodes) const;
    void collectLeafProgress(
        const Node& node, int& completed, int& total,
        std::vector<std::string>& activeNodes) const;
    void refreshDerivedStatuses();
    bool isDescendantOf(const Node& node, const std::string& parentId) const;
    std::string makeId();

    std::vector<Node> nodes_;
    unsigned long long nextId_ = 1;
};

} // namespace focustodo
