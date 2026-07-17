#include "service/timeline_service.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <ctime>

namespace focustodo {
namespace {

std::tm LocalTime(Timestamp timestamp) {
    const std::time_t time =
        static_cast<std::time_t>(timestamp / 1000);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &time);
#else
    localtime_r(&time, &local);
#endif
    return local;
}

const Node* FindNode(
    const std::vector<Node>& nodes, const std::string& id) {
    const auto found = std::find_if(
        nodes.begin(), nodes.end(),
        [&](const Node& node) { return node.id == id; });
    return found == nodes.end() ? nullptr : &*found;
}

std::string BuildPath(
    const std::vector<Node>& nodes, const Node& node) {
    std::vector<std::string> parts;
    const Node* current = &node;
    std::vector<std::string> visited;
    while (current != nullptr &&
           std::find(
               visited.begin(), visited.end(), current->id) ==
               visited.end()) {
        visited.push_back(current->id);
        parts.push_back(current->title);
        current = current->parentId.empty()
            ? nullptr
            : FindNode(nodes, current->parentId);
    }
    std::reverse(parts.begin(), parts.end());

    std::string path;
    for (const std::string& part : parts) {
        if (!path.empty()) {
            path += " / ";
        }
        path += part;
    }
    return path;
}

void AddEvent(
    std::vector<TimelineEvent>& events,
    TimelineEventType type, Timestamp time,
    const Node& node, const std::vector<Node>& nodes) {
    if (time <= 0) {
        return;
    }
    events.push_back(
        {type, time, node.id, node.title, BuildPath(nodes, node)});
}

} // namespace

std::vector<TimelineEvent> TimelineService::buildEvents(
    const std::vector<Node>& nodes) {
    std::vector<TimelineEvent> events;
    events.reserve(nodes.size() * 3);
    for (const Node& node : nodes) {
        AddEvent(
            events, TimelineEventType::Created,
            node.createdAt, node, nodes);
        AddEvent(
            events, TimelineEventType::Completed,
            node.completedAt, node, nodes);
        if (node.updatedAt != node.createdAt &&
            node.updatedAt != node.completedAt) {
            AddEvent(
                events, TimelineEventType::Updated,
                node.updatedAt, node, nodes);
        }
    }
    std::sort(
        events.begin(), events.end(),
        [](const TimelineEvent& left, const TimelineEvent& right) {
            if (left.time != right.time) {
                return left.time > right.time;
            }
            return left.type > right.type;
        });
    return events;
}

std::string TimelineService::dayKey(Timestamp timestamp) {
    const std::tm local = LocalTime(timestamp);
    std::array<char, 16> buffer{};
    std::snprintf(
        buffer.data(), buffer.size(), "%04d-%02d-%02d",
        local.tm_year + 1900, local.tm_mon + 1, local.tm_mday);
    return buffer.data();
}

std::string TimelineService::dateLabel(Timestamp timestamp) {
    static constexpr const char* weekdays[] = {
        "周日", "周一", "周二", "周三", "周四", "周五", "周六"};
    const std::tm local = LocalTime(timestamp);
    std::array<char, 64> buffer{};
    std::snprintf(
        buffer.data(), buffer.size(), "%d年%d月%d日 %s",
        local.tm_year + 1900, local.tm_mon + 1, local.tm_mday,
        weekdays[local.tm_wday]);
    return buffer.data();
}

std::string TimelineService::timeLabel(Timestamp timestamp) {
    const std::tm local = LocalTime(timestamp);
    std::array<char, 8> buffer{};
    std::snprintf(
        buffer.data(), buffer.size(), "%02d:%02d",
        local.tm_hour, local.tm_min);
    return buffer.data();
}

const char* TimelineService::typeLabel(TimelineEventType type) {
    switch (type) {
    case TimelineEventType::Completed: return "完成";
    case TimelineEventType::Updated: return "更新";
    default: return "创建";
    }
}

} // namespace focustodo
