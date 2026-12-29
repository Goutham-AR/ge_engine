// Runs a game: by default the one that this program is packaged with.

#include <cstdio>
#include <filesystem>
#include <span>
#include <system_error>
#include <utility>

#include "game_folder.hh"
#include "gengine/platform/executable_path.hh"
#include "gengine/runtime/game.hh"
#include "options.hh"
#include "player_app.hh"

int main(int argc, char** argv) {  // NOLINT(bugprone-exception-escape)
    const std::span<const char* const> args(argv, static_cast<std::size_t>(argc));
    auto options = ge::player::parse_options(args.subspan(1));
    if (!options) {
        std::fprintf(stderr, "error: %s\n%s\n", options.error().message.c_str(), ge::player::kUsage);
        return 2;
    }
    if (options->help) {
        std::printf("%s\n", ge::player::kUsage);
        return 0;
    }
    const auto fail = [](const ge::Error& error) {
        std::fprintf(stderr, "error: %s\n", error.message.c_str());
        return 1;
    };
    const auto executable = ge::executable_path();
    if (!executable) {
        return fail(executable.error());
    }
    // Absolute, because creating the window of a packaged program changes the current folder.
    std::error_code ec;
    const auto folder = options->game_folder.empty() ? ge::player::default_game_folder(*executable)
                                                     : std::filesystem::absolute(options->game_folder, ec);
    auto game = ge::runtime::Game::load(folder);
    if (!game) {
        return fail(game.error());
    }
    // The shaders belong to the player, not to the game.
    ge::player::PlayerApp app(std::move(*game), {.shaders = ge::player::default_game_folder(*executable) / "shaders",
                                                 .driver = options->validate ? std::filesystem::path{}
                                                                             : ge::player::bundled_driver(*executable),
                                                 .validate = options->validate,
                                                 .frames = options->frames});
    const int code = app.run();
    return code != 0 ? code : app.exit_code();
}
