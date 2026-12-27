#pragma once

#include "gengine/core/math/mat4.hh"
#include "gengine/core/math/vec.hh"
#include "gengine/core/types.hh"

namespace ge {

    // Hamilton quaternion: (x, y, z) is the vector part, w the scalar part. Default is identity.
    // q1 * q2 applies q2 first, matching Mat4 composition.
    struct Quat {
        f32 x = 0.0f;
        f32 y = 0.0f;
        f32 z = 0.0f;
        f32 w = 1.0f;

        static constexpr Quat identity() { return Quat{0.0f, 0.0f, 0.0f, 1.0f}; }

        // Exact, component by component; approx_equal also treats q and -q as equal.
        friend constexpr bool operator==(const Quat& a, const Quat& b) = default;
    };

    constexpr Quat operator*(const Quat& a, const Quat& b) {
        return Quat{a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
                    a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
    }

    constexpr Quat conjugate(const Quat& q) { return Quat{-q.x, -q.y, -q.z, q.w}; }

    constexpr f32 dot(const Quat& a, const Quat& b) { return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w; }

    // q and -q represent the same rotation, so both count as equal.
    constexpr bool approx_equal(const Quat& a, const Quat& b, f32 epsilon = 1e-5f) {
        const bool same = approx_equal(a.x, b.x, epsilon) && approx_equal(a.y, b.y, epsilon) &&
                          approx_equal(a.z, b.z, epsilon) && approx_equal(a.w, b.w, epsilon);
        const bool negated = approx_equal(a.x, -b.x, epsilon) && approx_equal(a.y, -b.y, epsilon) &&
                             approx_equal(a.z, -b.z, epsilon) && approx_equal(a.w, -b.w, epsilon);
        return same || negated;
    }

    // Zero axis yields identity.
    Quat from_axis_angle(Vec3 axis, f32 radians);
    // Euler angles in radians: x = pitch (about X), y = yaw (about Y), z = roll (about Z), combined as
    // yaw * pitch * roll, so roll is applied first.
    Quat from_euler(Vec3 radians);
    // The inverse of from_euler. q need not be unit length. Pitch is within ±90 degrees; exactly there, yaw and roll
    // turn about the same axis, so roll is returned as 0.
    Vec3 to_euler(Quat q);
    // Zero quaternion yields identity.
    Quat normalize(Quat q);
    // conjugate / dot(q, q); zero quaternion yields identity.
    Quat inverse(Quat q);
    // Assumes q is unit length.
    Vec3 rotate(Quat q, Vec3 v);
    // Shortest-path interpolation; result is normalized.
    Quat slerp(Quat a, Quat b, f32 t);
    // Rotation matrix of a unit quaternion.
    Mat4 to_mat4(Quat q);

}  // namespace ge
