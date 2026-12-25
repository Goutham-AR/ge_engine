#pragma once

#include <array>
#include <optional>

#include "gengine/core/assert.hh"
#include "gengine/core/math/common.hh"
#include "gengine/core/math/vec.hh"
#include "gengine/core/types.hh"

namespace ge {

    // Column-major 4x4 matrix: m[c] is column c, so m[c].x is row 0. Right-handed, column vectors
    // (M * v), hence A * B applies B first.
    struct Mat4 {
        std::array<Vec4, 4> columns = {};

        static constexpr Mat4 identity() {
            return Mat4{{Vec4{1, 0, 0, 0}, Vec4{0, 1, 0, 0}, Vec4{0, 0, 1, 0}, Vec4{0, 0, 0, 1}}};
        }

        Vec4& operator[](int column) {
            GE_ASSERT(0 <= column && column < 4);
            return columns[static_cast<std::size_t>(column)];
        }
        const Vec4& operator[](int column) const {
            GE_ASSERT(0 <= column && column < 4);
            return columns[static_cast<std::size_t>(column)];
        }
    };

    constexpr Vec4 operator*(const Mat4& m, const Vec4& v) {
        return m.columns[0] * v.x + m.columns[1] * v.y + m.columns[2] * v.z + m.columns[3] * v.w;
    }

    constexpr Mat4 operator*(const Mat4& a, const Mat4& b) {
        return Mat4{{a * b.columns[0], a * b.columns[1], a * b.columns[2], a * b.columns[3]}};
    }

    constexpr Mat4 transpose(const Mat4& m) {
        const auto& c = m.columns;
        return Mat4{{Vec4{c[0].x, c[1].x, c[2].x, c[3].x}, Vec4{c[0].y, c[1].y, c[2].y, c[3].y},
                     Vec4{c[0].z, c[1].z, c[2].z, c[3].z}, Vec4{c[0].w, c[1].w, c[2].w, c[3].w}}};
    }

    constexpr bool approx_equal(const Mat4& a, const Mat4& b, f32 epsilon = 1e-5f) {
        for (std::size_t i = 0; i < 4; ++i) {
            if (!approx_equal(a.columns[i], b.columns[i], epsilon)) {
                return false;
            }
        }
        return true;
    }

    constexpr Mat4 translation(const Vec3& t) {
        Mat4 m = Mat4::identity();
        m.columns[3] = Vec4{t.x, t.y, t.z, 1.0f};
        return m;
    }

    constexpr Mat4 scaling(const Vec3& s) {
        return Mat4{{Vec4{s.x, 0, 0, 0}, Vec4{0, s.y, 0, 0}, Vec4{0, 0, s.z, 0}, Vec4{0, 0, 0, 1}}};
    }

    // w = 1, result divided by w.
    constexpr Vec3 transform_point(const Mat4& m, const Vec3& p) {
        const Vec4 r = m * Vec4{p.x, p.y, p.z, 1.0f};
        return Vec3{r.x, r.y, r.z} / r.w;
    }

    // w = 0: translation is ignored.
    constexpr Vec3 transform_direction(const Mat4& m, const Vec3& d) {
        const Vec4 r = m * Vec4{d.x, d.y, d.z, 0.0f};
        return Vec3{r.x, r.y, r.z};
    }

    // Determinant of the upper 3x3. Negative means the transform mirrors, which reverses triangle winding.
    constexpr f32 determinant3x3(const Mat4& m) {
        const auto& c = m.columns;
        return dot(cross(Vec3{c[0].x, c[0].y, c[0].z}, Vec3{c[1].x, c[1].y, c[1].z}), Vec3{c[2].x, c[2].y, c[2].z});
    }

    // Returns nullopt when |determinant| < 1e-8.
    std::optional<Mat4> inverse(const Mat4& m);

    // Right-handed view matrix; the camera looks down -Z.
    Mat4 look_at(const Vec3& eye, const Vec3& target, const Vec3& up);

    // Vulkan clip space: depth 0 (near) .. 1 (far), view +Y maps to clip -Y.
    Mat4 perspective(f32 fov_y_radians, f32 aspect, f32 z_near, f32 z_far);
    // Same, but depth 1 at near and 0 at far.
    Mat4 perspective_reverse_z(f32 fov_y_radians, f32 aspect, f32 z_near, f32 z_far);
    Mat4 orthographic(f32 left, f32 right, f32 bottom, f32 top, f32 z_near, f32 z_far);

}  // namespace ge
