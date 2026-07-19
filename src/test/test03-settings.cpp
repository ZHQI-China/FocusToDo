#include "app/app_state.h"
#include "storage/font_character_repository.h"
#include "storage/json_repository.h"

#include <cassert>
#include <chrono>
#include <filesystem>
#include <fstream>

using namespace focustodo;

namespace {

class TemporaryDirectory {
public:
    TemporaryDirectory()
        : path_(std::filesystem::temp_directory_path() /
                ("focustodo-test03-settings-" +
                 std::to_string(std::chrono::steady_clock::now()
                                    .time_since_epoch()
                                    .count()))) {
        std::error_code error;
        std::filesystem::remove_all(path_, error);
        std::filesystem::create_directories(path_);
    }

    ~TemporaryDirectory() {
        std::error_code error;
        std::filesystem::remove_all(path_, error);
    }

    const std::filesystem::path& path() const {
        return path_;
    }

private:
    std::filesystem::path path_;
};

} // namespace

int main() {
    TemporaryDirectory temporary_directory;
    JsonRepository repository(temporary_directory.path());
    FontCharacterRepository font_characters(
        temporary_directory.path());
    assert(font_characters.ensureExists());
    assert(std::filesystem::exists(font_characters.path()));
    assert(font_characters.append(u8"函"));
    assert(font_characters.load() == u8"函");

    AppState default_state;
    assert(default_state.showTags);
    assert(default_state.showTaskTimers);
    assert(default_state.showVersionInfo);

    default_state.showTags = false;
    default_state.showTaskTimers = false;
    default_state.showVersionInfo = false;
    default_state.windowMode = WindowMode::Desktop;
    default_state.desktopMinimal = true;
    default_state.tagColors["#工作"] = {0.2f, 0.4f, 0.8f};
    assert(repository.saveSettings(default_state));

    AppState loaded_state;
    assert(repository.loadSettings(loaded_state));
    assert(!loaded_state.showTags);
    assert(!loaded_state.showTaskTimers);
    assert(!loaded_state.showVersionInfo);
    assert(loaded_state.windowMode == WindowMode::Desktop);
    assert(loaded_state.desktopMinimal);
    assert(loaded_state.tagColors.at("#工作")[0] == 0.2f);
    assert(loaded_state.tagColors.at("#工作")[1] == 0.4f);
    assert(loaded_state.tagColors.at("#工作")[2] == 0.8f);

    {
        std::ofstream settings(temporary_directory.path() / "settings.json",
                               std::ios::trunc);
        settings << R"({"version":1})";
    }

    AppState legacy_state;
    assert(repository.loadSettings(legacy_state));
    assert(legacy_state.showTags);
    assert(legacy_state.showVersionInfo);
    assert(legacy_state.windowMode == WindowMode::Home);
    assert(!legacy_state.desktopMinimal);
    assert(legacy_state.tagColors.empty());

    Node timeline_node;
    timeline_node.id = "timeline-node";
    timeline_node.title = "时间线测试任务";
    timeline_node.type = NodeType::Task;
    timeline_node.status = TaskStatus::Done;
    timeline_node.tags = {"#测试"};
    timeline_node.createdAt = 1000;
    timeline_node.updatedAt = 2000;
    timeline_node.completedAt = 2000;
    timeline_node.trackedMilliseconds = 12345;
    timeline_node.timerStartedAt = 9000;
    assert(repository.save({timeline_node}));

    std::vector<Node> loaded_nodes;
    assert(repository.load(loaded_nodes));
    assert(loaded_nodes.size() == 1);
    assert(loaded_nodes.front().createdAt == 1000);
    assert(loaded_nodes.front().updatedAt == 2000);
    assert(loaded_nodes.front().completedAt == 2000);
    assert(loaded_nodes.front().trackedMilliseconds == 12345);
    assert(loaded_nodes.front().timerStartedAt == 9000);

    {
        std::ofstream data(
            temporary_directory.path() / "data.json",
            std::ios::trunc);
        data << R"({"version":1,"nodes":[]})";
    }
    loaded_nodes.clear();
    assert(!repository.load(loaded_nodes));
    return 0;
}
