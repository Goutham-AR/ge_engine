#pragma once

#include <filesystem>

namespace ge::player {
    // Where a player looks for its files:
    //   Sample.app/Contents/MacOS/player      the program
    //   Sample.app/Contents/Resources/        the game folder: game.txt, cooked/, shaders/
    //   Sample.app/Contents/Frameworks/       libMoltenVK.dylib
    // Outside of an .app, the game folder is the program's folder.
    std::filesystem::path default_game_folder(const std::filesystem::path& executable);

    // The Vulkan driver in the .app, or empty if there is none: then an installed Vulkan loader is needed.
    std::filesystem::path bundled_driver(const std::filesystem::path& executable);
}  // namespace ge::player
