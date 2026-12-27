#pragma once

// Converts between a world and the text scene data of gengine/assets/scene_text.hh, using the component list
// (register_components() must have run). Entities without a Transform are not part of a scene file.

#include "gengine/assets/scene_text.hh"
#include "gengine/core/error.hh"
#include "gengine/scene/world.hh"

namespace ge::scene {
    // Gives every entity that has a Transform but no PersistentId a new random one, unique in the world.
    // Returns how many were assigned.
    u32 assign_persistent_ids(World& world);

    // Every registered field is written, even at its default. A Parent that is stale or has no Transform is left out,
    // as update_world_transforms treats such an entity as a root. InvalidArgument if the result could not be read back:
    // an entity without a PersistentId or a required component, two equal ids, or a number that is not finite.
    Result<assets::SceneText> to_scene_text(const World& world);

    // A new world with a PersistentId on every entity. Fields missing from the text keep their defaults. Errors are
    // InvalidArgument and name the line. `scene` must come from parse_scene_text or to_scene_text.
    Result<World> from_scene_text(const assets::SceneText& scene);
}  // namespace ge::scene
