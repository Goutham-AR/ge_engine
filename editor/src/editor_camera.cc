#include "editor_camera.hh"

#include <algorithm>

#include "gengine/core/math/common.hh"
#include "gengine/core/math/transform.hh"

namespace ge::editor {
    namespace {
        constexpr f32 kLookRadiansPerPoint = 0.004f;
        constexpr f32 kMaxPitch = radians(89.0f);  // straight up or down, yaw would look like roll
        constexpr f32 kMetresPerSecond = 5.0f;
        constexpr f32 kMetresPerScrollStep = 0.5f;
        constexpr f32 kFastFactor = 4.0f;
        constexpr f32 kFovY = radians(60.0f);
        constexpr f32 kNear = 0.05f;
        constexpr f32 kFar = 2000.0f;
    }  // namespace

    void EditorCamera::update(const CameraInput& input, f32 dt) {
        if (input.active) {
            yaw_ -= input.look_x * kLookRadiansPerPoint;
            pitch_ = std::clamp(pitch_ - input.look_y * kLookRadiansPerPoint, -kMaxPitch, kMaxPitch);
        }
        Vec3 move = input.active ? input.move : Vec3{};
        if (const f32 size = length(move); size > 1.0f) {
            move = move * (1.0f / size);
        }
        Vec3 step = move * (kMetresPerSecond * dt);
        step.z += input.scroll * kMetresPerScrollStep;
        step = step * (input.fast ? kFastFactor : 1.0f);
        position_ = position_ + rotate(rotation(), Vec3{step.x, step.y, -step.z});
    }

    Quat EditorCamera::rotation() const { return from_euler({pitch_, yaw_, 0.0f}); }

    Mat4 EditorCamera::view() const { return to_mat4(inverse(rotation())) * translation(position_ * -1.0f); }

    Mat4 EditorCamera::projection(f32 aspect) const { return perspective_reverse_z(kFovY, aspect, kNear, kFar); }
}  // namespace ge::editor
