#include "gengine/assets/loader.hh"

#include <algorithm>
#include <string>
#include <utility>

#include "gengine/core/file_io.hh"

namespace ge::assets {
    namespace {
        template <typename T>
        Result<T> named(Result<T> result, const Guid& guid, AssetType type) {
            if (!result) {
                result.error().message =
                    std::format("{} {}: {}", to_string(type), to_string(guid), result.error().message);
            }
            return result;
        }
    }  // namespace

    AssetLoader::AssetLoader(std::filesystem::path directory, std::vector<ManifestEntry> entries)
        : directory_(std::move(directory)), entries_(std::move(entries)) {}

    Result<AssetLoader> AssetLoader::open(std::filesystem::path cooked_dir) {
        auto text = read_text(cooked_dir / kManifestFile);
        if (!text) {
            return std::unexpected(std::move(text.error()));
        }
        auto entries = parse_manifest(*text);
        if (!entries) {
            return std::unexpected(std::move(entries.error()));
        }
        return AssetLoader{std::move(cooked_dir), std::move(*entries)};
    }

    Result<std::vector<std::byte>> AssetLoader::read(const Guid& guid, AssetType type) const {
        return read_file(directory_ / (to_string(guid) + "." + std::string{extension(type)}));
    }

    Result<MeshData> AssetLoader::load_mesh(const Guid& guid) const {
        return named(read(guid, AssetType::Mesh).and_then(deserialize_mesh), guid, AssetType::Mesh);
    }

    Result<TextureData> AssetLoader::load_texture(const Guid& guid) const {
        return named(read(guid, AssetType::Texture).and_then(deserialize_texture), guid, AssetType::Texture);
    }

    Result<SceneData> AssetLoader::load_scene(const Guid& guid) const {
        return named(read(guid, AssetType::Scene).and_then(deserialize_scene), guid, AssetType::Scene);
    }

    Result<SceneText> AssetLoader::load_world(const Guid& guid) const {
        return named(read(guid, AssetType::World).and_then(deserialize_world), guid, AssetType::World);
    }

    Result<ScriptData> AssetLoader::load_script(const Guid& guid) const {
        return named(read(guid, AssetType::Script).and_then(deserialize_script), guid, AssetType::Script);
    }

    Result<Guid> AssetLoader::find(std::string_view source, AssetType type) const {
        const auto it = std::ranges::find_if(
            entries_, [&](const ManifestEntry& e) { return e.type == type && e.source == source; });
        if (it == entries_.end()) {
            return make_error(ErrorCode::NotFound, "no cooked {} for source \"{}\"", to_string(type), source);
        }
        return it->guid;
    }
}  // namespace ge::assets
