#include "service/node_service.h"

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

    assert(service.find(project_id)->status == TaskStatus::Todo);
    assert(service.completionRatio(*service.find(project_id)) == 0.0f);
    assert(!service.cycleTaskStatus(project_id));

    assert(service.cycleTaskStatus(first_id));
    assert(service.find(project_id)->status == TaskStatus::Doing);
    assert(std::abs(
        service.completionRatio(*service.find(project_id)) - 0.5f) < 0.001f);

    assert(service.cycleTaskStatus(second_id));
    assert(service.find(project_id)->status == TaskStatus::Done);
    assert(service.completionRatio(*service.find(project_id)) == 1.0f);

    const std::string complex_id =
        service.addNode("复杂任务", NodeType::Task).id;
    const std::string child_id =
        service.addNode("子任务", NodeType::Task, complex_id).id;
    assert(service.isDerivedStatus(*service.find(complex_id)));
    assert(service.find(complex_id)->status == TaskStatus::Todo);
    assert(service.cycleTaskStatus(child_id));
    assert(service.find(complex_id)->status == TaskStatus::Done);

    const std::string leaf_id =
        service.addNode("普通任务", NodeType::Task).id;
    assert(service.cycleTaskStatus(leaf_id));
    assert(service.find(leaf_id)->status == TaskStatus::Done);
    assert(service.cycleTaskStatus(leaf_id));
    assert(service.find(leaf_id)->status == TaskStatus::Todo);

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
    return 0;
}
