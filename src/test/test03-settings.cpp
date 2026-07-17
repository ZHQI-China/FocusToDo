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

    default_state.showTags = false;
    assert(repository.saveSettings(default_state));

    AppState loaded_state;
    assert(repository.loadSettings(loaded_state));
    assert(!loaded_state.showTags);

    {
        std::ofstream settings(temporary_directory.path() / "settings.json",
                               std::ios::trunc);
        settings << R"({"version":1})";
    }

    AppState legacy_state;
    assert(repository.loadSettings(legacy_state));
    assert(legacy_state.showTags);
    return 0;
}
