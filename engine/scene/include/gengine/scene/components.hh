#pragma once

// Engine-provided components. All are plain structs; reflection for the editor and serializer is
// registered by register_components().

#include <string>

#include "gengine/core/guid.hh"
#include "gengine/core/math/mat4.hh"
#include "gengine/core/math/quat.hh"
#include "gengine/core/math/vec.hh"
#include "gengine/core/types.hh"
#include "gengine/scene/entity.hh"

namespace ge::scene {
    struct Name {
        std::string value;
    };

    // Local transform, relative to Parent (or the world when there is none).
    struct Transform {
        Vec3 translation;
        Quat rotation;
        Vec3 scale{1.0f, 1.0f, 1.0f};
    };

    struct Parent {
        Entity entity;
    };

    // Identifies an entity in scene files, where entity handles would change on every run. Assigned by
    // assign_persistent_ids; not registered, so editors do not show it.
    struct PersistentId {
        u64 value = 0;  // 0: not assigned yet
    };

    // Written by update_world_transforms; read by render extraction.
    struct WorldTransform {
        Mat4 matrix = Mat4::identity();
    };

    struct MeshRenderer {
        Guid mesh;
        Guid texture;  // null: untextured
        Vec4 base_color{1.0f, 1.0f, 1.0f, 1.0f};
        f32 metallic = 0.0f;
        f32 roughness = 1.0f;
    };

    struct Camera {
        f32 fov_y_radians = 1.0472f;  // 60 degrees
        f32 z_near = 0.1f;
        f32 z_far = 1000.0f;
    };

    // Runs a script asset on the entity (see gengine/scripting/script_runtime.hh).
    struct Script {
        Guid script;
    };

    // Registers Name, Transform, MeshRenderer, Camera and Script (see component_registry.hh). Parent and WorldTransform
    // are not registered: the hierarchy handles parents, and WorldTransform is always computed. Idempotent.
    void register_components();
}  // namespace ge::scene
