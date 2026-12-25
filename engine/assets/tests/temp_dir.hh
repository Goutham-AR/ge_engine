#pragma once

#include <filesystem>
#include <system_error>

#include "gengine/core/guid.hh"

// A unique directory under the system temp dir, removed when the object goes out of scope.
class TempDir {
public:
    TempDir()
        : path_(std::filesystem::temp_directory_path() / ("ge_assets_test_" + ge::to_string(ge::Guid::generate()))) {
        std::filesystem::create_directories(path_);
    }
    ~TempDir() {
        std::error_code ec;
        std::filesystem::remove_all(path_, ec);
    }
    TempDir(const TempDir&) = delete;
    TempDir& operator=(const TempDir&) = delete;
    TempDir(TempDir&&) = delete;
    TempDir& operator=(TempDir&&) = delete;

    [[nodiscard]] const std::filesystem::path& path() const { return path_; }

private:
    std::filesystem::path path_;
};
