#pragma once

// A game without its window: the cooked scene, the game module and the scripts.

#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_set>

#include "gengine/assets/loader.hh"
#include "gengine/core/error.hh"
#include "gengine/core/guid.hh"
#include "gengine/core/types.hh"
#include "gengine/runtime/game_module.hh"
#include "gengine/scene/world.hh"
#include "gengine/scripting/script_runtime.hh"

namespace ge::runtime {
    // game.txt: one "<key> <value>" per line. Blank lines and lines that start with # are skipped.
    struct GameConfig {
        std::string title;             // optional: "g_engine"
        std::string scene;             // the start scene's source path, as in the manifest: main.scene
        std::filesystem::path module;  // optional; relative to the game folder
    };
    Result<GameConfig> parse_game_config(std::string_view text);

    class Game {
    public:
        // Loads a game folder: game.txt and the cooked assets in cooked/. Fails if the module, the scene or a script
        // that the scene uses cannot be loaded.
        static Result<std::unique_ptr<Game>> load(const std::filesystem::path& folder);
        ~Game() = default;
        Game(const Game&) = delete;
        Game& operator=(const Game&) = delete;
        Game(Game&&) = delete;
        Game& operator=(Game&&) = delete;

        void fixed_update(f32 dt, const InputState& input);
        // The module first, then the scripts. A script that fails is logged and stops; the game goes on.
        void update(f32 dt, const InputState& input);

        [[nodiscard]] const GameConfig& config() const { return config_; }
        [[nodiscard]] scene::World& world() { return world_; }
        [[nodiscard]] const assets::AssetLoader& assets() const { return assets_; }
        [[nodiscard]] u32 script_errors() const { return script_errors_; }

    private:
        Game(GameConfig config, assets::AssetLoader assets, scene::World world, std::unique_ptr<GameModule> module,
             std::unique_ptr<scripting::ScriptRuntime> scripts);
        // Loads the scripts that the world uses and that were not tried before; returns the first error.
        Result<void> load_new_scripts();

        GameConfig config_;
        assets::AssetLoader assets_;
        scene::World world_;
        std::unique_ptr<GameModule> module_;  // after the world: it may still use it in its destructor
        std::unique_ptr<scripting::ScriptRuntime> scripts_;
        std::unordered_set<Guid> tried_scripts_;
        u32 script_errors_ = 0;
    };
}  // namespace ge::runtime
