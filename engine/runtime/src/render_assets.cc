#include "gengine/runtime/render_assets.hh"

#include <unordered_set>
#include <vector>

#include "gengine/core/profile.hh"
#include "gengine/scene/components.hh"

namespace ge::runtime {
    Result<u32> sync_render_assets(const scene::World& world, const assets::AssetLoader& loader,
                                   renderer::Renderer& renderer) {
        GE_PROFILE_ZONE("runtime::sync_render_assets");
        // Collect first (unique, in visit order), then load: loading never happens inside the query.
        std::vector<Guid> meshes;
        std::vector<Guid> textures;
        std::unordered_set<Guid> seen;
        world.each<scene::MeshRenderer>([&](scene::Entity, const scene::MeshRenderer& m) {
            if (m.mesh.valid() && !renderer.has_mesh(m.mesh) && seen.insert(m.mesh).second) {
                meshes.push_back(m.mesh);
            }
            if (m.texture.valid() && !renderer.has_texture(m.texture) && seen.insert(m.texture).second) {
                textures.push_back(m.texture);
            }
        });

        u32 uploaded = 0;
        for (const Guid& guid : meshes) {
            auto mesh = loader.load_mesh(guid);
            if (!mesh) {
                return std::unexpected(std::move(mesh.error()));
            }
            if (auto up = renderer.upload_mesh(guid, *mesh); !up) {
                return std::unexpected(std::move(up.error()));
            }
            ++uploaded;
        }
        for (const Guid& guid : textures) {
            auto texture = loader.load_texture(guid);
            if (!texture) {
                return std::unexpected(std::move(texture.error()));
            }
            if (auto up = renderer.upload_texture(guid, *texture); !up) {
                return std::unexpected(std::move(up.error()));
            }
            ++uploaded;
        }
        return uploaded;
    }
}  // namespace ge::runtime
