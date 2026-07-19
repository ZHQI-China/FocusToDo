#pragma once

#include <filesystem>
#include <string>

namespace focustodo {

class FontCharacterRepository {
public:
    explicit FontCharacterRepository(
        std::filesystem::path applicationDataDirectory);

    bool ensureExists() const;
    std::string load() const;
    bool append(const std::string& characters) const;
    const std::filesystem::path& path() const;

private:
    std::filesystem::path path_;
};

} // namespace focustodo
