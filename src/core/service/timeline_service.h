#pragma once

#include "model/node.h"

#include <string>
#include <vector>

namespace focustodo {

enum class TimelineEventType {
    Created,
    Completed,
    Updated,
};

struct TimelineEvent {
    TimelineEventType type = TimelineEventType::Created;
    Timestamp time = 0;
    std::string nodeId;
    std::string title;
    std::string path;
};

class TimelineService {
public:
    static std::vector<TimelineEvent> buildEvents(
        const std::vector<Node>& nodes);
    static std::string dayKey(Timestamp timestamp);
    static std::string dateLabel(Timestamp timestamp);
    static std::string timeLabel(Timestamp timestamp);
    static const char* typeLabel(TimelineEventType type);
};

} // namespace focustodo
