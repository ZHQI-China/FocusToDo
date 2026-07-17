#include "app/app_state.h"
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

    AppState default_state;
    assert(default_state.showTags);
    assert(default_state.showVersionInfo);

    default_state.showTags = false;
    default_state.showVersionInfo = false;
    default_state.windowMode = WindowMode::Desktop;
    default_state.desktopMinimal = true;
    default_state.tagColors["#工作"] = {0.2f, 0.4f, 0.8f};
    assert(repository.saveSettings(default_state));

    AppState loaded_state;
    assert(repository.loadSettings(loaded_state));
    assert(!loaded_state.showTags);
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
    return 0;
}
