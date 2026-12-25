#pragma once

#include <cstddef>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

#include "gengine/core/error.hh"

namespace ge::assets::detail {
    // NotFound if the file does not exist, IoError if it cannot be read.
    Result<std::vector<std::byte>> read_file(const std::filesystem::path& path);
    Result<std::string> read_text(const std::filesystem::path& path);
    // Writes the whole file atomically (temp file + rename, replacing any existing one); IoError on failure.
    Result<void> write_file(const std::filesystem::path& path, std::span<const std::byte> bytes);
}  // namespace ge::assets::detail
