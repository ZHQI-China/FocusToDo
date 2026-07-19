#include "storage/font_character_repository.h"

#include <fstream>
#include <sstream>
#include <utility>

namespace focustodo {

FontCharacterRepository::FontCharacterRepository(
    std::filesystem::path applicationDataDirectory)
    : path_(
          std::move(applicationDataDirectory) /
          "preload_zh_characters.txt") {}

bool FontCharacterRepository::ensureExists() const {
    try {
        std::filesystem::create_directories(path_.parent_path());
        if (std::filesystem::exists(path_)) {
            return true;
        }
        std::ofstream output(path_, std::ios::binary);
        return output.good();
    } catch (...) {
        return false;
    }
}

std::string FontCharacterRepository::load() const {
    try {
        std::ifstream input(path_, std::ios::binary);
        std::ostringstream contents;
        contents << input.rdbuf();
        return contents.str();
    } catch (...) {
        return {};
    }
}

bool FontCharacterRepository::append(
    const std::string& characters) const {
    if (characters.empty()) {
        return false;
    }
    try {
        std::filesystem::create_directories(path_.parent_path());
        std::ofstream output(
            path_, std::ios::binary | std::ios::app);
        if (!output) {
            return false;
        }
        output << characters;
        return output.good();
    } catch (...) {
        return false;
    }
}

const std::filesystem::path&
FontCharacterRepository::path() const {
    return path_;
}

} // namespace focustodo
