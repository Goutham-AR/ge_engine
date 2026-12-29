// Behaves like a module that was built for another engine version.
#include "gengine/runtime/game_module.hh"

extern "C" __attribute__((visibility("default"))) ge::runtime::GameModule* gengine_game_create(
    const ge::runtime::EngineApi* /*api*/) {
    return nullptr;
}
