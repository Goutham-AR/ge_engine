#pragma once

// A game's C++ code: a shared library that the player and the editor load. It uses the engine's ordinary headers for
// core, platform, assets and scene, and has no copy of the engine: it finds those functions in the program that loads
// it. Build one with ge_add_game() (cmake/Game.cmake):
//
//   class Sample final : public ge::runtime::GameModule {
//   public:
//       void register_components() override { ge::scene::register_component<Spin>("Spin").field(...); }
//       void update(ge::scene::World& world, ge::f32 dt, const ge::InputState& input) override { ... }
//   };
//   GE_GAME_MODULE(Sample)

#include <filesystem>
#include <memory>
#include <string_view>

#include "gengine/core/error.hh"
#include "gengine/core/types.hh"
#include "gengine/platform/input.hh"
#include "gengine/scene/world.hh"

namespace ge::runtime {
    // Raise this whenever a class that modules use changes its layout or its virtual functions.
    inline constexpr u32 kGameModuleVersion = 2;

    // Classes can have another layout in another build, so a module only fits a program built the same way.
    inline constexpr std::string_view kGameModuleBuild = __VERSION__
#ifdef NDEBUG
        ", release";
#else
        ", debug";
#endif

    // What the program tells the module when it loads it.
    struct EngineApi {
        u32 version = kGameModuleVersion;
        std::string_view build = kGameModuleBuild;
    };

    class GameModule {
    public:
        GameModule() = default;
        virtual ~GameModule() = default;
        GameModule(const GameModule&) = delete;
        GameModule& operator=(const GameModule&) = delete;
        GameModule(GameModule&&) = delete;
        GameModule& operator=(GameModule&&) = delete;

        // Called once, before any scene is loaded. The editor calls only this.
        virtual void register_components() {}
        // The scene is loaded; nothing has been updated yet.
        virtual void start(scene::World& /*world*/) {}
        // All fixed steps and the update share this frame's input. Read edges once in update.
        virtual void fixed_update(scene::World& /*world*/, f32 /*dt*/, const InputState& /*input*/) {}
        // Once per frame, before the scripts.
        virtual void update(scene::World& /*world*/, f32 /*dt*/, const InputState& /*input*/) {}
    };

    // The module's only entry point. Null if the module does not fit the program.
    using GameModuleCreate = GameModule*(const EngineApi*);
    inline constexpr const char* kGameModuleEntry = "gengine_game_create";

    // Loads the library and registers its components. The library stays loaded until the program ends, because the
    // component registry keeps pointers into its code.
    Result<std::unique_ptr<GameModule>> load_game_module(const std::filesystem::path& path);
}  // namespace ge::runtime

// Exports a GameModule class from the library. Use it once, outside of any namespace.
#define GE_GAME_MODULE(Class)                                                                       \
    extern "C" __attribute__((visibility("default"))) ge::runtime::GameModule* gengine_game_create( \
        const ge::runtime::EngineApi* api) {                                                        \
        const bool fits = api != nullptr && api->version == ge::runtime::kGameModuleVersion &&      \
                          api->build == ge::runtime::kGameModuleBuild;                              \
        return fits ? new Class() : nullptr;                                                        \
    }
