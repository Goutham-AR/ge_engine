#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "game_test_module.hh"
#include "gengine/assets/formats.hh"
#include "gengine/assets/manifest.hh"
#include "gengine/assets/scene_text.hh"
#include "gengine/core/log.hh"
#include "gengine/runtime/game.hh"
#include "gengine/scene/component_registry.hh"
#include "gengine/scene/components.hh"

using namespace ge;
using namespace ge::assets;
using namespace ge::runtime;
namespace fs = std::filesystem;

namespace {
    constexpr Guid kScene{1, 1};
    constexpr Guid kScript{2, 2};

    // A game folder with one scene, deleted at the end.
    class GameFolder {
    public:
        GameFolder() : path_(fs::temp_directory_path() / ("gengine_game_" + to_string(Guid::generate()))) {
            fs::create_directories(path_ / "cooked");
            config("scene main.scene\nmodule " GE_TEST_MODULE "\n");
            scene("  TestCounter\n  Private\n  Script\n    script " + to_string(kScript) + "\n");
            script(
                "export default class { constructor(e) { this.e = e; } update(dt) {"
                " const c = this.e.get(\"TestCounter\"); this.e.set(\"Transform\","
                " { translation: { x: c.updates, y: this.e.get(\"Transform\").translation.y, z: dt } }); } }");
            Log::set_sink([this](LogLevel, std::string_view message) { log.emplace_back(message); });
        }
        ~GameFolder() {
            Log::reset_sink();
            std::error_code ec;
            fs::remove_all(path_, ec);
        }
        GameFolder(const GameFolder&) = delete;
        GameFolder& operator=(const GameFolder&) = delete;
        GameFolder(GameFolder&&) = delete;
        GameFolder& operator=(GameFolder&&) = delete;

        [[nodiscard]] const fs::path& path() const { return path_; }
        void config(const std::string& text) const { write("game.txt", std::as_bytes(std::span{text})); }
        void scene(const std::string& components) const {
            const auto text = parse_scene_text(
                "gengine-scene 1\nentity 0000000000000001\n  Name\n    value \"Hero\"\n  Transform\n" + components);
            REQUIRE_MESSAGE(text.has_value(), text.error().message);
            write("cooked/" + to_string(kScene) + ".gworld", serialize(*text));
            const std::string manifest =
                write_manifest({{.guid = kScene, .type = AssetType::World, .source = "main.scene"},
                                {.guid = kScript, .type = AssetType::Script, .source = "hero.ts"}});
            write("cooked/manifest.txt", std::as_bytes(std::span{manifest}));
        }
        void script(const std::string& code) const {
            write("cooked/" + to_string(kScript) + ".gscript", serialize(ScriptData{.name = "hero.ts", .code = code}));
        }

        std::vector<std::string> log;

    private:
        void write(const std::string& name, std::span<const std::byte> bytes) const {
            std::ofstream out{path_ / name, std::ios::binary};
            out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        }
        fs::path path_;
    };

    scene::Entity hero(Game& game) {
        scene::Entity found;
        game.world().each<scene::Name>([&](scene::Entity entity, const scene::Name&) { found = entity; });
        return found;
    }

    std::string load_error(const GameFolder& folder) {
        const auto game = Game::load(folder.path());
        REQUIRE_FALSE(game.has_value());
        return game.error().message;
    }
}  // namespace

TEST_CASE("game.txt") {
    const auto config = parse_game_config("# a game\r\ntitle  My Game \r\n\nscene levels/main.scene\nmodule x/y.so");
    REQUIRE(config.has_value());
    CHECK(config->title == "My Game");
    CHECK(config->scene == "levels/main.scene");
    CHECK(config->module == "x/y.so");
    CHECK(parse_game_config("scene a").value().title == "g_engine");
    CHECK(parse_game_config("scene a").value().module.empty());
    CHECK(parse_game_config("title a\n").error().message.contains("scene"));
    CHECK(parse_game_config("\nscene\n").error().message.contains("line 2"));
    CHECK(parse_game_config("scene a\ncolour b").error().message.contains("line 2: unknown setting colour"));
}

TEST_CASE("the module and a script move an entity of a cooked scene") {
    const GameFolder folder;
    auto game = Game::load(folder.path());
    REQUIRE_MESSAGE(game.has_value(), game.error().message);
    Game& g = **game;
    const scene::Entity entity = hero(g);

    // The module's component is the same type here, although it was registered by code in another library.
    const auto* counter = g.world().get<TestCounter>(entity);
    REQUIRE(counter != nullptr);
    CHECK(counter->starts == 1);
    CHECK(counter->note == "from the module");
    CHECK(type_info<TestCounter>() == scene::find_component_type("TestCounter")->info);

    InputState input;
    input.set_key(Key::W, true);
    input.set_mouse_button(MouseButton::Left, true);
    g.fixed_update(0.5f, input);
    g.update(0.5f, input);
    CHECK(counter->forward);
    CHECK(counter->clicked);
    input.begin_frame();
    g.update(0.5f, input);
    counter = g.world().get<TestCounter>(entity);
    CHECK_FALSE(counter->clicked);
    CHECK(counter->fixed_updates == 1);
    CHECK(counter->updates == 2);
    // y from the module, x and z from the script, which runs after it.
    CHECK(g.world().get<scene::Transform>(entity)->translation == Vec3{2, 3, 0.5f});
    CHECK(g.script_errors() == 0);
}

TEST_CASE("a game can be loaded again") {
    const GameFolder folder;
    for (int i = 0; i < 2; ++i) {
        const auto game = Game::load(folder.path());
        REQUIRE_MESSAGE(game.has_value(), game.error().message);
        CHECK((*game)->world().get<TestCounter>(hero(**game))->starts == 1);
    }
}

TEST_CASE("a game needs no module") {
    const GameFolder folder;
    folder.config("scene main.scene\n");
    folder.scene("");
    const auto game = Game::load(folder.path());
    REQUIRE_MESSAGE(game.has_value(), game.error().message);
    (*game)->fixed_update(0.1f, {});
    (*game)->update(0.1f, {});
}

TEST_CASE("a failing script is logged and counted, and the game goes on") {
    const GameFolder folder;
    folder.script("export default class { update() { throw new Error(\"broken\"); } }");
    const auto game = Game::load(folder.path());
    REQUIRE(game.has_value());
    (*game)->update(0.1f, {});
    (*game)->update(0.1f, {});
    CHECK((*game)->script_errors() == 1);
    REQUIRE(folder.log.size() == 1);
    CHECK(folder.log[0].contains("broken"));
    CHECK((*game)->world().get<TestCounter>(hero(**game))->updates == 2);
}

TEST_CASE("a script that is assigned while the game runs is loaded then") {
    const GameFolder folder;
    folder.scene("  TestCounter\n");
    const auto game = Game::load(folder.path());
    REQUIRE(game.has_value());
    const scene::Entity entity = hero(**game);
    (*game)->world().add<scene::Script>(entity, kScript);
    (*game)->update(0.1f, {});
    CHECK((*game)->world().get<scene::Transform>(entity)->translation.x == 1);
    (*game)->world().get<scene::Script>(entity)->script = Guid{9, 9};
    (*game)->update(0.1f, {});
    (*game)->update(0.1f, {});
    CHECK((*game)->script_errors() == 2);  // the asset is missing, so the entity's script is not loaded
}

TEST_CASE("games that cannot be loaded") {
    const GameFolder folder;
    SUBCASE("no game.txt") {
        fs::remove(folder.path() / "game.txt");
        CHECK(load_error(folder).contains("game.txt"));
    }
    SUBCASE("no such scene") {
        folder.config("scene other.scene\n");
        CHECK(load_error(folder).contains("other.scene"));
    }
    SUBCASE("no such module") {
        folder.config("scene main.scene\nmodule nothing.so\n");
        CHECK(load_error(folder).contains("nothing.so does not exist"));
    }
    SUBCASE("a file that is not a library") {
        folder.config("scene main.scene\nmodule game.txt\n");
        CHECK(load_error(folder).contains("cannot load the game module"));
    }
    SUBCASE("a module for another engine version") {
        folder.config("scene main.scene\nmodule " GE_TEST_WRONG_MODULE "\n");
        CHECK(load_error(folder).contains("rebuild it"));
    }
    SUBCASE("a component that nothing registers") {
        folder.scene("  Unheard\n");
        CHECK(load_error(folder).contains("unknown component Unheard"));
    }
    SUBCASE("a script with a syntax error") {
        folder.script("export default class {");
        CHECK(load_error(folder).contains("hero.ts"));
    }
}

TEST_CASE("the game passes the same input to the module and script") {
    const GameFolder folder;
    folder.script(R"(
        import { input } from "gengine";
        export default class {
            constructor(entity) {
                this.entity = entity;
                this.forward = input.isDown("W");
            }
            update() {
                const c = this.entity.get("TestCounter");
                if (this.forward && c.forward && c.clicked && input.mouseButtonPressed("Left")) {
                    this.entity.set("TestCounter", { note: "shared" });
                }
            }
        }
    )");
    const auto game = Game::load(folder.path());
    REQUIRE(game.has_value());
    InputState input;
    input.set_key(Key::W, true);
    input.set_mouse_button(MouseButton::Left, true);
    (*game)->fixed_update(0.1f, input);
    (*game)->update(0.1f, input);
    CHECK((*game)->script_errors() == 0);
    CHECK((*game)->world().get<TestCounter>(hero(**game))->note == "shared");
}
