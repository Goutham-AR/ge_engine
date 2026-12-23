#pragma once

#include "gengine/core/types.hh"
#include "gengine/renderer/render_world.hh"
#include "gengine/scene/world.hh"

namespace ge::runtime {
    // Copies what the renderer needs out of the ECS (the scene -> renderer bridge). Run after
    // scene::update_world_transforms. Uses the first entity found with Camera + WorldTransform:
    // view = inverse(camera world), projection = perspective_reverse_z. Adds one RenderObject per entity with
    // WorldTransform + MeshRenderer. Returns false (with out.objects cleared) when there is no usable camera.
    bool extract_render_world(const scene::World& world, f32 aspect, renderer::RenderWorld& out);
}  // namespace ge::runtime
