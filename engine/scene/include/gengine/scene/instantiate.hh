#pragma once

#include <vector>

#include "gengine/assets/formats.hh"
#include "gengine/scene/world.hh"

namespace ge::scene {
    // Creates one entity per scene node, in node order, each with Name, Transform and (for nodes with a
    // parent, or roots when parent is alive) Parent. Nodes with a mesh also get a MeshRenderer.
    std::vector<Entity> instantiate(World& world, const assets::SceneData& scene, Entity parent = {});
}  // namespace ge::scene
