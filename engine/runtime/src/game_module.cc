#include "gengine/runtime/game_module.hh"

#include <dlfcn.h>

#include <system_error>

namespace ge::runtime {
    Result<std::unique_ptr<GameModule>> load_game_module(const std::filesystem::path& path) {
        std::error_code ec;
        if (!std::filesystem::is_regular_file(path, ec)) {
            return make_error(ErrorCode::NotFound, "game module {} does not exist", path.string());
        }
        // An absolute path, or dlopen would also look in the system's library folders. RTLD_NOW: a function that the
        // engine does not have is an error here, not a crash later.
        void* library = dlopen(std::filesystem::absolute(path, ec).c_str(), RTLD_NOW | RTLD_LOCAL);
        if (library == nullptr) {
            return make_error(ErrorCode::InvalidArgument, "cannot load the game module: {}", dlerror());
        }
        auto* create = reinterpret_cast<GameModuleCreate*>(dlsym(library, kGameModuleEntry));
        if (create == nullptr) {
            return make_error(ErrorCode::InvalidArgument, "{} is not a game module: it has no {}", path.string(),
                              kGameModuleEntry);
        }
        const EngineApi api;
        std::unique_ptr<GameModule> module(create(&api));
        if (!module) {
            return make_error(ErrorCode::Unsupported,
                              "game module {} was built for another engine version or build type; rebuild it",
                              path.string());
        }
        module->register_components();
        return module;
    }
}  // namespace ge::runtime
