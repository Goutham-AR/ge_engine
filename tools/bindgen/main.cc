// bindgen [--module <game-module>] [--check] <file.d.ts>
// Writes the TypeScript declarations for scripts, from the reflection data of the engine's components and those of
// the game module. With --check nothing is written; exits 1 if the file is not up to date. 2 on bad usage.

#include <cstdio>
#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <string_view>

#include "gengine/core/error.hh"
#include "gengine/core/file_io.hh"
#include "gengine/runtime/game_module.hh"
#include "gengine/scene/component_registry.hh"
#include "gengine/scene/components.hh"
#include "gengine/scripting/declarations.hh"

namespace {
    int fail(const ge::Error& error) {
        std::fprintf(stderr, "error: %s\n", error.message.c_str());
        return 1;
    }
}  // namespace

int main(int argc, char** argv) {  // NOLINT(bugprone-exception-escape): like vk_caps; allocation failure aborts
    std::filesystem::path module_path;
    std::filesystem::path output;
    bool check = false;
    bool usage_ok = true;
    const std::span<char*> args(argv, static_cast<std::size_t>(argc));
    for (std::size_t i = 1; i < args.size(); ++i) {
        const std::string_view arg = args[i];
        if (arg == "--module" && i + 1 < args.size()) {
            module_path = args[++i];
        } else if (arg == "--check") {
            check = true;
        } else if (!arg.starts_with('-') && output.empty()) {
            output = arg;
        } else {
            usage_ok = false;
        }
    }
    if (!usage_ok || output.empty()) {
        std::fprintf(stderr, "usage: bindgen [--module <game-module>] [--check] <file.d.ts>\n");
        return 2;
    }

    ge::scene::register_components();
    std::unique_ptr<ge::runtime::GameModule> module;
    if (!module_path.empty()) {
        auto loaded = ge::runtime::load_game_module(module_path);
        if (!loaded) {
            return fail(loaded.error());
        }
        module = std::move(*loaded);
    }
    const std::string text = ge::scripting::script_declarations(ge::scene::component_types());
    const auto existing = ge::read_text(output);
    if (existing && *existing == text) {
        return 0;
    }
    if (check) {
        std::fprintf(stderr, "error: %s is not up to date\n", output.c_str());
        return 1;
    }
    if (const auto written = ge::write_file(output, std::as_bytes(std::span{text})); !written) {
        return fail(written.error());
    }
    std::printf("bindgen: wrote %s\n", output.c_str());
    return 0;
}
