#pragma once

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

struct Node {
    std::string id;
    std::string parentId;
    std::string title;
    NodeType type = NodeType::Note;
    TaskStatus status = TaskStatus::None;
    std::vector<std::string> tags;
};

struct ProjectStats {
    int done = 0;
    int total = 0;
};

} // namespace focustodo
