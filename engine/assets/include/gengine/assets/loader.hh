#pragma once

// Synchronous loader for a cooked asset directory. Async, ref-counted loading arrives in M6.

#include <filesystem>
#include <string_view>
#include <vector>

#include "gengine/assets/formats.hh"
#include "gengine/assets/manifest.hh"
#include "gengine/core/error.hh"
#include "gengine/core/guid.hh"

namespace ge::assets {
    class AssetLoader {
    public:
        // Reads <cooked_dir>/manifest.txt; NotFound if it is missing.
        static Result<AssetLoader> open(std::filesystem::path cooked_dir);

        // NotFound (naming the GUID) if the cooked file is missing; InvalidArgument if it is corrupt.
        [[nodiscard]] Result<MeshData> load_mesh(const Guid& guid) const;
        [[nodiscard]] Result<TextureData> load_texture(const Guid& guid) const;
        [[nodiscard]] Result<SceneData> load_scene(const Guid& guid) const;
        [[nodiscard]] Result<SceneText> load_world(const Guid& guid) const;
        [[nodiscard]] Result<ScriptData> load_script(const Guid& guid) const;

        // The GUID of the asset cooked from source (a path relative to the source directory).
        [[nodiscard]] Result<Guid> find(std::string_view source, AssetType type) const;

        [[nodiscard]] const std::filesystem::path& directory() const { return directory_; }
        [[nodiscard]] const std::vector<ManifestEntry>& entries() const { return entries_; }

    private:
        AssetLoader(std::filesystem::path directory, std::vector<ManifestEntry> entries);
        [[nodiscard]] Result<std::vector<std::byte>> read(const Guid& guid, AssetType type) const;

        std::filesystem::path directory_;
        std::vector<ManifestEntry> entries_;
    };
}  // namespace ge::assets
