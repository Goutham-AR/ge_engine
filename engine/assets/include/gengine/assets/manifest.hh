#pragma once

// manifest.txt in a cooked directory: one "<guid> <type> <source>" line per cooked asset, sorted by
// GUID. <source> is the path relative to the source directory, with "#<sub-asset>" for glTF parts.

#include <string>
#include <string_view>
#include <vector>

#include "gengine/assets/formats.hh"
#include "gengine/core/error.hh"
#include "gengine/core/guid.hh"

namespace ge::assets {
    inline constexpr std::string_view kManifestFile = "manifest.txt";

    struct ManifestEntry {
        Guid guid;
        AssetType type = AssetType::Mesh;
        std::string source;
    };

    std::string write_manifest(std::vector<ManifestEntry> entries);
    // InvalidArgument naming the line for malformed input.
    Result<std::vector<ManifestEntry>> parse_manifest(std::string_view text);
}  // namespace ge::assets
