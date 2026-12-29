#pragma once

#include <filesystem>
#include <span>

#include "gengine/core/error.hh"
#include "gengine/core/types.hh"

namespace ge::player {
    inline constexpr const char* kUsage =
        "usage: player [--frames <count>] [--validate] [game-folder]\n"
        "  --frames    draw this many frames in a hidden window, then exit (for tests)\n"
        "  --validate  use the installed Vulkan SDK with its validation layer, not the bundled driver";

    struct PlayerOptions {
        std::filesystem::path game_folder;  // empty: the game that the player is packaged with
        u32 frames = 0;                     // 0: until the window is closed
        bool validate = false;
        bool help = false;
    };

    // args excludes the program name. InvalidArgument for bad usage.
    Result<PlayerOptions> parse_options(std::span<const char* const> args);
}  // namespace ge::player
