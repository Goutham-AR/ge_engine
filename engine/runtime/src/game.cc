#include "gengine/runtime/game.hh"

#include <utility>
#include <vector>

#include "gengine/core/file_io.hh"
#include "gengine/core/log.hh"
#include "gengine/core/profile.hh"
#include "gengine/scene/components.hh"
#include "gengine/scene/scene_text_io.hh"

namespace ge::runtime {
    namespace {
        constexpr std::string_view kSpace = " \t\r";

        std::string_view trimmed(std::string_view text) {
            const auto first = text.find_first_not_of(kSpace);
            return first == std::string_view::npos ? std::string_view{}
                                                   : text.substr(first, text.find_last_not_of(kSpace) - first + 1);
        }
    }  // namespace

    Result<GameConfig> parse_game_config(std::string_view text) {
        GameConfig config{.title = "g_engine"};
        for (u32 number = 1; !text.empty(); ++number) {
            const auto end = text.find('\n');
            const std::string_view line = trimmed(text.substr(0, end));
            text = end == std::string_view::npos ? std::string_view{} : text.substr(end + 1);
            if (line.empty() || line.starts_with('#')) {
                continue;
            }
            const auto split = line.find_first_of(kSpace);
            const std::string_view key = line.substr(0, split);
            const std::string_view value =
                split == std::string_view::npos ? std::string_view{} : trimmed(line.substr(split));
            if (value.empty()) {
                return make_error(ErrorCode::InvalidArgument, "line {}: {} has no value", number, key);
            }
            if (key == "title") {
                config.title = value;
            } else if (key == "scene") {
                config.scene = value;
            } else if (key == "module") {
                config.module = value;
            } else {
                return make_error(ErrorCode::InvalidArgument, "line {}: unknown setting {}", number, key);
            }
        }
        if (config.scene.empty()) {
            return make_error(ErrorCode::InvalidArgument, "there is no scene setting");
        }
        return config;
    }

    Game::Game(GameConfig config, assets::AssetLoader assets, scene::World world, std::unique_ptr<GameModule> module,
               std::unique_ptr<scripting::ScriptRuntime> scripts)
        : config_(std::move(config)),
          assets_(std::move(assets)),
          world_(std::move(world)),
          module_(std::move(module)),
          scripts_(std::move(scripts)) {}

    Result<std::unique_ptr<Game>> Game::load(const std::filesystem::path& folder) {
        const auto config_path = folder / "game.txt";
        const auto text = read_text(config_path);
        if (!text) {
            return std::unexpected(text.error());
        }
        auto config = parse_game_config(*text);
        if (!config) {
            return make_error(config.error().code, "{}: {}", config_path.string(), config.error().message);
        }
        auto assets = assets::AssetLoader::open(folder / "cooked");
        if (!assets) {
            return std::unexpected(std::move(assets.error()));
        }

        // Components first: the scene can only contain registered ones.
        scene::register_components();
        std::unique_ptr<GameModule> module;
        if (!config->module.empty()) {
            auto loaded = load_game_module(folder / config->module);
            if (!loaded) {
                return std::unexpected(std::move(loaded.error()));
            }
            module = std::move(*loaded);
        }

        auto world = assets->find(config->scene, assets::AssetType::World)
                         .and_then([&](const Guid& guid) { return assets->load_world(guid); })
                         .and_then(scene::from_scene_text);
        if (!world) {
            return make_error(world.error().code, "scene {}: {}", config->scene, world.error().message);
        }
        auto scripts = scripting::create_script_runtime();
        if (!scripts) {
            return std::unexpected(std::move(scripts.error()));
        }

        std::unique_ptr<Game> game(new Game(std::move(*config), std::move(*assets), std::move(*world),
                                            std::move(module), std::move(*scripts)));
        if (auto ok = game->load_new_scripts(); !ok) {
            return std::unexpected(std::move(ok.error()));
        }
        if (game->module_) {
            game->module_->start(game->world_);
        }
        return game;
    }

    Result<void> Game::load_new_scripts() {
        std::vector<Guid> missing;
        world_.each<scene::Script>([&](scene::Entity, const scene::Script& script) {
            if (script.script.valid() && tried_scripts_.insert(script.script).second) {
                missing.push_back(script.script);
            }
        });
        Result<void> result;
        for (const Guid& guid : missing) {
            auto ok = assets_.load_script(guid).and_then(
                [&](const assets::ScriptData& script) { return scripts_->load(guid, script.name, script.code); });
            if (!ok && result) {
                result = std::move(ok);
            }
        }
        return result;
    }

    void Game::fixed_update(f32 dt, const InputState& input) {
        GE_PROFILE_ZONE("runtime::Game::fixed_update");
        if (module_) {
            module_->fixed_update(world_, dt, input);
        }
    }

    void Game::update(f32 dt, const InputState& input) {
        GE_PROFILE_ZONE("runtime::Game::update");
        const auto report = [&](std::string_view error) {
            Log::error("{}", error);
            ++script_errors_;
        };
        if (module_) {
            module_->update(world_, dt, input);
        }
        if (auto ok = load_new_scripts(); !ok) {
            report(ok.error().message);
        }
        for (const std::string& error : scripts_->update(world_, dt, input)) {
            report(error);
        }
    }
}  // namespace ge::runtime
