#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "gengine/core/types.hh"

namespace ge::cooker {
    struct CookReport {
        u32 cooked = 0;                   // cooked files written (manifest excluded)
        std::vector<std::string> errors;  // "<relative path>: <reason>", one per failed source asset
    };

    struct CookOptions {
        std::filesystem::path esbuild;  // the program that compiles .ts files; without it they are errors
    };

    // Cooks every .png, .gltf, .glb, .scene and .ts (but not .d.ts) under source (sorted by path) into output, then
    // writes the manifest.
    // Missing .meta files are created. A failed asset leaves none of its cooked files behind; other assets
    // still cook. The same sources always produce byte-identical output.
    CookReport cook_directory(const std::filesystem::path& source, const std::filesystem::path& output,
                              const CookOptions& options = {});
}  // namespace ge::cooker
