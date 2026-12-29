// asset_cooker [--esbuild <program>] <source-dir> <output-dir>
// Cooks every .png, .gltf, .glb, .scene and .ts under <source-dir> into <output-dir> and writes manifest.txt.
// Exits 1 if any asset failed (each failure is printed as "error: <path>: <reason>"), 2 on bad usage.

#include <cstdio>
#include <filesystem>
#include <span>
#include <string_view>

#include "cook.hh"

int main(int argc, char** argv) {  // NOLINT(bugprone-exception-escape): like vk_caps; allocation failure aborts
    std::span<char*> args(argv + 1, static_cast<std::size_t>(argc) - 1);
    ge::cooker::CookOptions options{.esbuild = GE_ESBUILD};
    if (args.size() >= 2 && std::string_view(args[0]) == "--esbuild") {
        options.esbuild = args[1];
        args = args.subspan(2);
    }
    if (args.size() != 2 || std::string_view(args[0]).starts_with("--")) {
        std::fprintf(stderr, "usage: asset_cooker [--esbuild <program>] <source-dir> <output-dir>\n");
        return 2;
    }
    const ge::cooker::CookReport report = ge::cooker::cook_directory(args[0], args[1], options);
    for (const auto& error : report.errors) {
        std::fprintf(stderr, "error: %s\n", error.c_str());
    }
    std::printf("asset_cooker: %u file(s) cooked, %zu error(s)\n", report.cooked, report.errors.size());
    return report.errors.empty() ? 0 : 1;
}
