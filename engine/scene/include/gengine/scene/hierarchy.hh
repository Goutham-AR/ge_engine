#pragma once

#include <vector>

#include "gengine/core/types.hh"
#include "gengine/scene/world.hh"

namespace ge::scene {
    // WorldTransform = parent's WorldTransform * compose(Transform), for every entity with a Transform
    // (adding WorldTransform where missing). An entity whose Parent is stale or has no Transform is a
    // root. A parent cycle is reported with a warning and broken by treating one member as a root.
    void update_world_transforms(World& world);

    // Every entity below root, at all levels, without root itself. Empty if root is stale. Safe with parent cycles.
    std::vector<Entity> descendants(const World& world, Entity root);

    // Destroys root and all of its descendants; returns how many entities were destroyed (0 if stale).
    u32 destroy_hierarchy(World& world, Entity root);
}  // namespace ge::scene
