#include "gengine/runtime/render_assets.hh"

#include <unordered_set>
#include <utility>
#include <vector>

#include "gengine/core/profile.hh"
#include "gengine/scene/components.hh"

namespace ge::runtime {
    namespace {
        struct MissingAssets {
            std::vector<Guid> meshes;  // unique, in visit order
            std::vector<Guid> textures;
        };

        // What the world references and the renderer does not have. Collected first and loaded afterwards, so loading
        // never happens inside the query.
        MissingAssets find_missing(const scene::World& world, const renderer::Renderer& renderer) {
            MissingAssets missing;
            std::unordered_set<Guid> seen_meshes;
            std::unordered_set<Guid> seen_textures;
            world.each<scene::MeshRenderer>([&](scene::Entity, const scene::MeshRenderer& m) {
                if (m.mesh.valid() && !renderer.has_mesh(m.mesh) && seen_meshes.insert(m.mesh).second) {
                    missing.meshes.push_back(m.mesh);
                }
                if (m.texture.valid() && !renderer.has_texture(m.texture) && seen_textures.insert(m.texture).second) {
                    missing.textures.push_back(m.texture);
                }
            });
            return missing;
        }

        Result<void> load_mesh(const Guid& guid, const assets::AssetLoader& loader, renderer::Renderer& renderer) {
            return loader.load_mesh(guid).and_then(
                [&](const assets::MeshData& mesh) { return renderer.upload_mesh(guid, mesh); });
        }

        Result<void> load_texture(const Guid& guid, const assets::AssetLoader& loader, renderer::Renderer& renderer) {
            return loader.load_texture(guid).and_then(
                [&](const assets::TextureData& texture) { return renderer.upload_texture(guid, texture); });
        }
    }  // namespace

    Result<u32> sync_render_assets(const scene::World& world, const assets::AssetLoader& loader,
                                   renderer::Renderer& renderer) {
        GE_PROFILE_ZONE("runtime::sync_render_assets");
        const MissingAssets missing = find_missing(world, renderer);
        for (const Guid& guid : missing.meshes) {
            if (auto loaded = load_mesh(guid, loader, renderer); !loaded) {
                return std::unexpected(std::move(loaded.error()));
            }
        }
        for (const Guid& guid : missing.textures) {
            if (auto loaded = load_texture(guid, loader, renderer); !loaded) {
                return std::unexpected(std::move(loaded.error()));
            }
        }
        return static_cast<u32>(missing.meshes.size() + missing.textures.size());
    }

    AssetSyncReport RenderAssetSync::update(const scene::World& world, const assets::AssetLoader& loader,
                                            renderer::Renderer& renderer) {
        GE_PROFILE_ZONE("runtime::RenderAssetSync::update");
        AssetSyncReport report;
        const auto load_all = [&](const std::vector<Guid>& guids, std::unordered_set<Guid>& failed, auto load) {
            for (const Guid& guid : guids) {
                if (failed.contains(guid)) {
                    continue;
                }
                if (auto loaded = load(guid, loader, renderer); loaded) {
                    ++report.uploaded;
                } else {
                    failed.insert(guid);
                    report.failures.push_back({.guid = guid, .error = std::move(loaded.error())});
                }
            }
        };
        const MissingAssets missing = find_missing(world, renderer);
        load_all(missing.meshes, failed_meshes_, load_mesh);
        load_all(missing.textures, failed_textures_, load_texture);
        return report;
    }

    void RenderAssetSync::reset() {
        failed_meshes_.clear();
        failed_textures_.clear();
    }
}  // namespace ge::runtime
