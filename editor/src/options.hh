#pragma once

#include <filesystem>
#include <optional>
#include <span>

#include "gengine/core/error.hh"

namespace ge::editor {
    inline constexpr const char* kUsage = "usage: editor [--assets <cooked-dir>] [file.scene]";

    struct EditorOptions {
        std::filesystem::path assets_dir;  // cooked assets
        std::optional<std::filesystem::path> scene;
        bool help = false;
    };

    // args excludes the program name. InvalidArgument for bad usage.
    Result<EditorOptions> parse_options(std::span<const char* const> args, const std::filesystem::path& default_assets);

    // Appends ".scene" unless the path already ends with it.
    std::filesystem::path with_scene_extension(std::filesystem::path path);
}  // namespace ge::editor
