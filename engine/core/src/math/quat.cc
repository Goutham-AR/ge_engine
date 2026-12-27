#include "gengine/core/math/quat.hh"

#include <algorithm>
#include <cmath>

namespace ge {

    Quat from_axis_angle(Vec3 axis, f32 radians) {
        if (length_squared(axis) == 0.0f) {
            return Quat::identity();
        }
        const Vec3 n = normalize(axis);
        const f32 half = radians * 0.5f;
        const f32 s = std::sin(half);
        return Quat{n.x * s, n.y * s, n.z * s, std::cos(half)};
    }

    Quat from_euler(Vec3 radians) {
        return from_axis_angle({0.0f, 1.0f, 0.0f}, radians.y) * from_axis_angle({1.0f, 0.0f, 0.0f}, radians.x) *
               from_axis_angle({0.0f, 0.0f, 1.0f}, radians.z);
    }

    Vec3 to_euler(Quat q) {
        // Elements of the rotation matrix of yaw * pitch * roll, named m<row><column>:
        //   m02 = sin(yaw)cos(pitch), m12 = -sin(pitch), m22 = cos(yaw)cos(pitch)
        //   m10 = cos(pitch)sin(roll), m11 = cos(pitch)cos(roll)
        q = normalize(q);
        const Mat4 m = to_mat4(q);
        const f32 cos_pitch = std::hypot(m[0].y, m[1].y);
        const f32 pitch = std::atan2(-m[2].y, cos_pitch);
        if (cos_pitch < 1e-4f) {
            // Straight up or down: only yaw and roll together are defined, so all of it is yaw (m00, m20).
            return {pitch, std::atan2(-m[0].z, m[0].x), 0.0f};
        }
        const f32 yaw = std::atan2(m[2].x, m[2].z);
        // Roll is what yaw and pitch leave over. Reading it from m10 and m11 instead would add up two independent
        // rounding errors near ±90 degrees; this way roll corrects the error in yaw.
        Quat rest = conjugate(from_euler({pitch, yaw, 0.0f})) * q;
        if (rest.w < 0.0f) {
            rest = Quat{-rest.x, -rest.y, -rest.z, -rest.w};  // the same rotation, with roll within ±180 degrees
        }
        return {pitch, yaw, 2.0f * std::atan2(rest.z, rest.w)};
    }

    Quat normalize(Quat q) {
        const f32 len = std::sqrt(dot(q, q));
        if (len == 0.0f) {
            return Quat::identity();
        }
        const f32 inv = 1.0f / len;
        return Quat{q.x * inv, q.y * inv, q.z * inv, q.w * inv};
    }

    Quat inverse(Quat q) {
        const f32 d = dot(q, q);
        if (d == 0.0f) {
            return Quat::identity();
        }
        const f32 inv = 1.0f / d;
        return Quat{-q.x * inv, -q.y * inv, -q.z * inv, q.w * inv};
    }

    Vec3 rotate(Quat q, Vec3 v) {
        const Vec3 u{q.x, q.y, q.z};
        const Vec3 t = cross(u, v) * 2.0f;
        return v + t * q.w + cross(u, t);
    }

    Quat slerp(Quat a, Quat b, f32 t) {
        f32 d = dot(a, b);
        if (d < 0.0f) {
            b = Quat{-b.x, -b.y, -b.z, -b.w};
            d = -d;
        }
        if (d > 0.9995f) {
            return normalize(
                Quat{a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t});
        }
        const f32 theta = std::acos(std::clamp(d, -1.0f, 1.0f));
        const f32 sin_theta = std::sin(theta);
        const f32 wa = std::sin((1.0f - t) * theta) / sin_theta;
        const f32 wb = std::sin(t * theta) / sin_theta;
        return normalize(Quat{a.x * wa + b.x * wb, a.y * wa + b.y * wb, a.z * wa + b.z * wb, a.w * wa + b.w * wb});
    }

    Mat4 to_mat4(Quat q) {
        const f32 xx = q.x * q.x, yy = q.y * q.y, zz = q.z * q.z;
        const f32 xy = q.x * q.y, xz = q.x * q.z, yz = q.y * q.z;
        const f32 wx = q.w * q.x, wy = q.w * q.y, wz = q.w * q.z;
        Mat4 m = Mat4::identity();
        m[0] = Vec4{1.0f - 2.0f * (yy + zz), 2.0f * (xy + wz), 2.0f * (xz - wy), 0.0f};
        m[1] = Vec4{2.0f * (xy - wz), 1.0f - 2.0f * (xx + zz), 2.0f * (yz + wx), 0.0f};
        m[2] = Vec4{2.0f * (xz + wy), 2.0f * (yz - wx), 1.0f - 2.0f * (xx + yy), 0.0f};
        return m;
    }

}  // namespace ge
