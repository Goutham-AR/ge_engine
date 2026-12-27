#pragma once

#include "gengine/core/math/mat4.hh"
#include "gengine/core/math/quat.hh"
#include "gengine/core/math/vec.hh"
#include "gengine/core/types.hh"

namespace ge::editor {
    // What the user did since the last frame.
    struct CameraInput {
        bool active = false;  // the look button is held: move and look apply
        Vec3 move;            // right, up, forward, each in [-1, 1]
        f32 look_x = 0.0f;    // mouse movement in points, right and down positive
        f32 look_y = 0.0f;
        f32 scroll = 0.0f;  // forward positive; applies even when not active
        bool fast = false;
    };

    // The viewport's own camera: flies freely and is not part of the scene. It has no roll.
    class EditorCamera {
    public:
        void update(const CameraInput& input, f32 dt);

        [[nodiscard]] Mat4 view() const;
        [[nodiscard]] Mat4 projection(f32 aspect) const;  // reverse-Z
        [[nodiscard]] Vec3 position() const { return position_; }

    private:
        [[nodiscard]] Quat rotation() const;

        // Level, looking down -Z at the origin from a little further than a new scene's camera.
        Vec3 position_{0.0f, 2.0f, 9.0f};
        f32 yaw_ = 0.0f;  // radians
        f32 pitch_ = 0.0f;
    };
}  // namespace ge::editor
