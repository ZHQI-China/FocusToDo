#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace focustodo {

enum class NodeType {
    Note,
    Project,
    Task,
};

enum class TaskStatus {
    None,
    Todo,
    Doing,
    Done,
};

using Timestamp = std::int64_t;

struct Node {
    std::string id;
    std::string parentId;
    std::string title;
    NodeType type = NodeType::Note;
    TaskStatus status = TaskStatus::None;
    std::vector<std::string> tags;
    Timestamp createdAt = 0;
    Timestamp updatedAt = 0;
    Timestamp completedAt = 0;
    Timestamp trackedMilliseconds = 0;
    Timestamp timerStartedAt = 0;
    bool archived = false;
};

struct ProjectStats {
    int done = 0;
    int total = 0;
};

struct ProjectTimeStats {
    std::string projectId;
    std::string title;
    Timestamp trackedMilliseconds = 0;
};

} // namespace focustodo
