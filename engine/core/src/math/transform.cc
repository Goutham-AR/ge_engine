#include "gengine/core/math/transform.hh"

#include <cmath>

namespace ge {
    Mat4 compose(const Trs& trs) { return translation(trs.translation) * to_mat4(trs.rotation) * scaling(trs.scale); }

    Trs decompose(const Mat4& m) {
        Trs out;
        out.translation = Vec3{m[3].x, m[3].y, m[3].z};
        const Vec3 c0{m[0].x, m[0].y, m[0].z};
        const Vec3 c1{m[1].x, m[1].y, m[1].z};
        const Vec3 c2{m[2].x, m[2].y, m[2].z};
        out.scale = Vec3{length(c0), length(c1), length(c2)};
        if (out.scale.x == 0.0f || out.scale.y == 0.0f || out.scale.z == 0.0f) {
            return out;  // degenerate: rotation is undefined, keep identity
        }
        if (determinant3x3(m) < 0.0f) {
            out.scale.x = -out.scale.x;  // move the mirror into the scale: the axes below must form a rotation
        }
        const Vec3 r0 = c0 / out.scale.x;
        const Vec3 r1 = c1 / out.scale.y;
        const Vec3 r2 = c2 / out.scale.z;
        // Rotation matrix element (row, column): rc.x is row 0 of column c.
        const f32 m00 = r0.x;
        const f32 m11 = r1.y;
        const f32 m22 = r2.z;
        const f32 trace = m00 + m11 + m22;
        Quat q;
        if (trace > 0.0f) {
            const f32 s = std::sqrt(trace + 1.0f) * 2.0f;
            q = Quat{(r1.z - r2.y) / s, (r2.x - r0.z) / s, (r0.y - r1.x) / s, 0.25f * s};
        } else if (m00 > m11 && m00 > m22) {
            const f32 s = std::sqrt(1.0f + m00 - m11 - m22) * 2.0f;
            q = Quat{0.25f * s, (r1.x + r0.y) / s, (r2.x + r0.z) / s, (r1.z - r2.y) / s};
        } else if (m11 > m22) {
            const f32 s = std::sqrt(1.0f + m11 - m00 - m22) * 2.0f;
            q = Quat{(r1.x + r0.y) / s, 0.25f * s, (r2.y + r1.z) / s, (r2.x - r0.z) / s};
        } else {
            const f32 s = std::sqrt(1.0f + m22 - m00 - m11) * 2.0f;
            q = Quat{(r2.x + r0.z) / s, (r2.y + r1.z) / s, 0.25f * s, (r0.y - r1.x) / s};
        }
        out.rotation = normalize(q);
        return out;
    }
}  // namespace ge
