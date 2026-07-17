#pragma once

#include "app/app_state.h"
#include "model/node.h"

#include <filesystem>
#include <vector>

namespace focustodo {

class JsonRepository {
public:
    JsonRepository();
    explicit JsonRepository(std::filesystem::path applicationDataDirectory);

    bool load(std::vector<Node>& nodes) const;
    bool save(const std::vector<Node>& nodes) const;
    bool loadSettings(AppState& state) const;
    bool saveSettings(const AppState& state) const;
    const std::filesystem::path& dataPath() const;

private:
    std::filesystem::path data_path_;
    std::filesystem::path settings_path_;
};

} // namespace focustodo
