#pragma once

#include <unordered_set>
#include <vector>

#include "gengine/assets/loader.hh"
#include "gengine/core/error.hh"
#include "gengine/core/guid.hh"
#include "gengine/renderer/renderer.hh"
#include "gengine/scene/world.hh"

namespace ge::runtime {
    // Loads and uploads every mesh and texture referenced by a MeshRenderer that the renderer does not have
    // yet; returns how many assets were uploaded. The first load or upload error is returned unchanged
    // (a missing cooked file is NotFound naming its GUID).
    Result<u32> sync_render_assets(const scene::World& world, const assets::AssetLoader& loader,
                                   renderer::Renderer& renderer);

    struct AssetFailure {
        Guid guid;
        Error error;
    };

    struct AssetSyncReport {
        u32 uploaded = 0;
        std::vector<AssetFailure> failures;  // only those not reported before
    };

    // Like sync_render_assets, but an asset that fails does not stop the others. It is reported once and then left
    // alone, so a missing file is not read again every frame. For tools, which must keep running.
    class RenderAssetSync {
    public:
        AssetSyncReport update(const scene::World& world, const assets::AssetLoader& loader,
                               renderer::Renderer& renderer);
        // Forgets the failures: the next update() tries those assets again.
        void reset();

    private:
        std::unordered_set<Guid> failed_meshes_;
        std::unordered_set<Guid> failed_textures_;
    };
}  // namespace ge::runtime
