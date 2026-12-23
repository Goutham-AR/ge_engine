#pragma once

#include "gengine/assets/loader.hh"
#include "gengine/core/error.hh"
#include "gengine/renderer/renderer.hh"
#include "gengine/scene/world.hh"

namespace ge::runtime {
    // Loads and uploads every mesh and texture referenced by a MeshRenderer that the renderer does not have
    // yet; returns how many assets were uploaded. The first load or upload error is returned unchanged
    // (a missing cooked file is NotFound naming its GUID).
    Result<u32> sync_render_assets(const scene::World& world, const assets::AssetLoader& loader,
                                   renderer::Renderer& renderer);
}  // namespace ge::runtime
