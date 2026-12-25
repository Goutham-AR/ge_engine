#pragma once

#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

#include "gengine/assets/formats.hh"
#include "gengine/core/error.hh"
#include "gengine/core/guid.hh"

namespace ge::cooker {
    // One cooked file produced from a source asset.
    struct CookedOutput {
        Guid guid;
        assets::AssetType type = assets::AssetType::Mesh;
        std::string source;  // manifest source: relative path, "#<sub-asset>" for glTF parts
        std::vector<std::byte> bytes;
    };

    // Imports a .gltf/.glb into a scene (GUID = guid), one mesh per primitive and any embedded PNG images.
    // External images must be PNG files inside source_root; they are referenced by their own .meta GUID.
    // relative is the file's path relative to source_root, used for manifest names.
    Result<std::vector<CookedOutput>> import_gltf(const std::filesystem::path& file,
                                                  const std::filesystem::path& source_root, const std::string& relative,
                                                  const Guid& guid);
}  // namespace ge::cooker
