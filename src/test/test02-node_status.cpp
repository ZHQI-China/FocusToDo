#include "service/node_service.h"
#include "service/timeline_service.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <string>

using namespace focustodo;

int main() {
    NodeService service;

    const std::string project_id =
        service.addNode("项目", NodeType::Project).id;
    const std::string first_id =
        service.addNode("任务一", NodeType::Task, project_id).id;
    const std::string second_id =
        service.addNode("任务二", NodeType::Task, project_id).id;

    assert(service.renameNode(project_id, "FocusToDo 雏形项目"));
    assert(service.find(project_id)->title == "FocusToDo 雏形项目");
    assert(service.find(project_id)->createdAt > 0);
    assert(
        service.find(project_id)->updatedAt >
        service.find(project_id)->createdAt);
    assert(!service.renameNode(project_id, ""));

    assert(service.find(project_id)->status == TaskStatus::Todo);
    assert(service.completionRatio(*service.find(project_id)) == 0.0f);
    assert(!service.cycleTaskStatus(project_id));

    assert(service.cycleTaskStatus(first_id));
    assert(service.find(first_id)->completedAt > 0);
    assert(
        service.find(first_id)->completedAt ==
        service.find(first_id)->updatedAt);
    assert(service.find(project_id)->status == TaskStatus::Doing);
    assert(std::abs(
        service.completionRatio(*service.find(project_id)) - 0.5f) < 0.001f);

    assert(service.cycleTaskStatus(second_id));
    assert(service.find(project_id)->status == TaskStatus::Done);
    assert(service.completionRatio(*service.find(project_id)) == 1.0f);

    assert(service.moveNode(second_id, project_id, first_id));
    std::vector<const Node*> project_children =
        service.childrenOf(project_id);
    assert(project_children[0]->id == second_id);
    assert(project_children[1]->id == first_id);
    assert(service.moveNode(first_id, project_id, second_id));
    project_children = service.childrenOf(project_id);
    assert(project_children[0]->id == first_id);
    assert(project_children[1]->id == second_id);
    assert(service.moveNode(first_id, project_id, second_id, true));
    project_children = service.childrenOf(project_id);
    assert(project_children[0]->id == second_id);
    assert(project_children[1]->id == first_id);

    const std::string complex_id =
        service.addNode("复杂任务", NodeType::Task).id;
    const std::string child_id =
        service.addNode("子任务", NodeType::Task, complex_id).id;
    assert(service.isDerivedStatus(*service.find(complex_id)));
    assert(service.find(complex_id)->status == TaskStatus::Todo);
    assert(service.cycleTaskStatus(child_id));
    assert(service.find(complex_id)->status == TaskStatus::Done);
    assert(service.canArchiveNode(complex_id));
    assert(!service.canArchiveNode(child_id));
    assert(service.archiveNode(complex_id));
    assert(service.find(complex_id)->archived);
    assert(std::find(
        service.find(complex_id)->tags.begin(),
        service.find(complex_id)->tags.end(), "#归档") !=
        service.find(complex_id)->tags.end());
    assert(service.find(child_id) != nullptr);
    assert(!service.archiveNode(complex_id));
    assert(service.unarchiveNode(complex_id));
    assert(!service.find(complex_id)->archived);
    assert(std::find(
        service.find(complex_id)->tags.begin(),
        service.find(complex_id)->tags.end(), "#归档") ==
        service.find(complex_id)->tags.end());
    assert(!service.unarchiveNode(complex_id));

    const std::string leaf_id =
        service.addNode("普通任务", NodeType::Task).id;
    assert(!service.canArchiveNode(leaf_id));
    assert(service.cycleTaskStatus(leaf_id));
    assert(service.find(leaf_id)->status == TaskStatus::Done);
    assert(service.find(leaf_id)->completedAt > 0);
    assert(service.cycleTaskStatus(leaf_id));
    assert(service.find(leaf_id)->status == TaskStatus::Todo);
    assert(service.find(leaf_id)->completedAt == 0);

    const Node& inbox_task = service.addInboxTask("收集箱任务");
    assert(inbox_task.parentId.empty());
    assert(inbox_task.type == NodeType::Task);
    assert(inbox_task.tags.size() == 1);
    assert(inbox_task.tags.front() == "#inbox");
    const std::string inbox_id = inbox_task.id;
    assert(service.toggleTag(inbox_id, "#important"));
    assert(service.find(inbox_id)->tags.size() == 2);
    assert(service.toggleTag(inbox_id, "#important"));
    assert(service.find(inbox_id)->tags.size() == 1);
    assert(service.toggleTag(inbox_id, "#important"));
    assert(service.toggleTag(first_id, "#important"));
    assert(service.toggleTag(first_id, "#keep"));
    assert(service.removeTagFromAllNodes("#important"));
    assert(service.find(inbox_id)->tags.size() == 1);
    assert(service.find(inbox_id)->tags.front() == "#inbox");
    assert(service.find(first_id)->tags.size() == 1);
    assert(service.find(first_id)->tags.front() == "#keep");
    assert(!service.removeTagFromAllNodes("#missing"));

    assert(service.moveNode(inbox_id, project_id));
    assert(service.find(inbox_id)->parentId == project_id);
    assert(service.find(inbox_id)->tags.empty());
    assert(service.find(project_id)->status == TaskStatus::Doing);
    assert(!service.moveNode(project_id, first_id));

    assert(service.moveNode(inbox_id, ""));
    assert(service.find(inbox_id)->parentId.empty());
    assert(service.find(inbox_id)->tags.size() == 1);
    assert(service.find(inbox_id)->tags.front() == "#inbox");
    assert(service.find(project_id)->status == TaskStatus::Done);

    const Timestamp timer_base =
        NodeService::currentTimestamp() + 1000;
    assert(service.startTimer(first_id, timer_base));
    assert(!service.startTimer(first_id, timer_base + 1));
    assert(service.find(first_id)->status == TaskStatus::Todo);
    assert(
        service.elapsedMilliseconds(
            *service.find(first_id), timer_base + 2500) == 2500);
    assert(service.pauseTimer(first_id, timer_base + 2500));
    assert(!service.pauseTimer(first_id, timer_base + 2501));
    assert(service.find(first_id)->trackedMilliseconds == 2500);
    assert(service.find(first_id)->timerStartedAt == 0);
    assert(service.startTimer(first_id, timer_base + 4000));
    assert(service.startTimer(inbox_id, timer_base + 4500));
    assert(service.pauseAllTimers(timer_base + 7000));
    assert(!service.pauseAllTimers(timer_base + 7001));
    assert(service.find(first_id)->trackedMilliseconds == 5500);
    assert(service.find(first_id)->timerStartedAt == 0);
    assert(service.find(inbox_id)->trackedMilliseconds == 2500);
    assert(service.find(inbox_id)->timerStartedAt == 0);
    assert(service.startTimer(first_id, timer_base + 8000));
    assert(service.finishTimer(first_id, timer_base + 9000));
    assert(service.find(first_id)->status == TaskStatus::Done);
    assert(service.find(first_id)->trackedMilliseconds == 6500);
    assert(service.find(first_id)->timerStartedAt == 0);
    const std::vector<ProjectTimeStats> time_stats =
        service.projectTimeStats(timer_base + 9000);
    const auto project_time = std::find_if(
        time_stats.begin(), time_stats.end(),
        [&](const ProjectTimeStats& stats) {
            return stats.projectId == project_id;
        });
    assert(project_time != time_stats.end());
    assert(project_time->trackedMilliseconds == 6500);
    assert(service.clearTimer(first_id, timer_base + 10000));
    assert(!service.clearTimer(first_id, timer_base + 10001));
    assert(service.find(first_id)->status == TaskStatus::Done);
    assert(service.find(first_id)->trackedMilliseconds == 0);
    assert(service.find(first_id)->timerStartedAt == 0);
    assert(service.startTimer(inbox_id, timer_base + 11000));
    assert(service.clearTimer(inbox_id, timer_base + 12000));
    assert(service.find(inbox_id)->status == TaskStatus::Todo);
    assert(service.find(inbox_id)->trackedMilliseconds == 0);
    assert(service.find(inbox_id)->timerStartedAt == 0);

    const std::vector<TimelineEvent> events =
        TimelineService::buildEvents(service.nodes());
    assert(std::any_of(
        events.begin(), events.end(),
        [&](const TimelineEvent& event) {
            return event.nodeId == first_id &&
                event.type == TimelineEventType::Created;
        }));
    assert(std::any_of(
        events.begin(), events.end(),
        [&](const TimelineEvent& event) {
            return event.nodeId == first_id &&
                event.type == TimelineEventType::Completed;
        }));
    assert(std::any_of(
        events.begin(), events.end(),
        [&](const TimelineEvent& event) {
            return event.nodeId == leaf_id &&
                event.type == TimelineEventType::Updated;
        }));
    return 0;
}
