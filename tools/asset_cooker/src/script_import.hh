#pragma once

#include <filesystem>
#include <string>

#include "gengine/assets/formats.hh"
#include "gengine/core/error.hh"

namespace ge::cooker {
    // Compiles a TypeScript file and everything it imports into one JavaScript module. "gengine" stays an import: the
    // engine provides it. Types are removed but not checked; a wrong type is not an error here.
    // relative is the file's path relative to source_root. temp is overwritten and removed.
    Result<assets::ScriptData> import_script(const std::filesystem::path& source_root, const std::string& relative,
                                             const std::filesystem::path& esbuild, const std::filesystem::path& temp);
}  // namespace ge::cooker
