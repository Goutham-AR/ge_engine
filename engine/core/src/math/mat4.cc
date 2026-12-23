#include "gengine/core/math/mat4.hh"

#include <array>
#include <cmath>

namespace ge {

    std::optional<Mat4> inverse(const Mat4& m) {
        // a[r][c] is row r, column c.
        const auto& col = m.columns;
        const std::array<std::array<f32, 4>, 4> a{{{{col[0].x, col[1].x, col[2].x, col[3].x}},
                                                   {{col[0].y, col[1].y, col[2].y, col[3].y}},
                                                   {{col[0].z, col[1].z, col[2].z, col[3].z}},
                                                   {{col[0].w, col[1].w, col[2].w, col[3].w}}}};

        // 2x2 sub-determinants of the top two rows (s) and bottom two rows (c).
        const f32 s0 = a[0][0] * a[1][1] - a[1][0] * a[0][1];
        const f32 s1 = a[0][0] * a[1][2] - a[1][0] * a[0][2];
        const f32 s2 = a[0][0] * a[1][3] - a[1][0] * a[0][3];
        const f32 s3 = a[0][1] * a[1][2] - a[1][1] * a[0][2];
        const f32 s4 = a[0][1] * a[1][3] - a[1][1] * a[0][3];
        const f32 s5 = a[0][2] * a[1][3] - a[1][2] * a[0][3];

        const f32 c5 = a[2][2] * a[3][3] - a[3][2] * a[2][3];
        const f32 c4 = a[2][1] * a[3][3] - a[3][1] * a[2][3];
        const f32 c3 = a[2][1] * a[3][2] - a[3][1] * a[2][2];
        const f32 c2 = a[2][0] * a[3][3] - a[3][0] * a[2][3];
        const f32 c1 = a[2][0] * a[3][2] - a[3][0] * a[2][2];
        const f32 c0 = a[2][0] * a[3][1] - a[3][0] * a[2][1];

        const f32 det = s0 * c5 - s1 * c4 + s2 * c3 + s3 * c2 - s4 * c1 + s5 * c0;
        if (std::abs(det) < 1e-8f) {
            return std::nullopt;
        }
        const f32 inv_det = 1.0f / det;

        // r[row][column] of the inverse.
        std::array<std::array<f32, 4>, 4> r{};
        r[0][0] = (a[1][1] * c5 - a[1][2] * c4 + a[1][3] * c3) * inv_det;
        r[0][1] = (-a[0][1] * c5 + a[0][2] * c4 - a[0][3] * c3) * inv_det;
        r[0][2] = (a[3][1] * s5 - a[3][2] * s4 + a[3][3] * s3) * inv_det;
        r[0][3] = (-a[2][1] * s5 + a[2][2] * s4 - a[2][3] * s3) * inv_det;

        r[1][0] = (-a[1][0] * c5 + a[1][2] * c2 - a[1][3] * c1) * inv_det;
        r[1][1] = (a[0][0] * c5 - a[0][2] * c2 + a[0][3] * c1) * inv_det;
        r[1][2] = (-a[3][0] * s5 + a[3][2] * s2 - a[3][3] * s1) * inv_det;
        r[1][3] = (a[2][0] * s5 - a[2][2] * s2 + a[2][3] * s1) * inv_det;

        r[2][0] = (a[1][0] * c4 - a[1][1] * c2 + a[1][3] * c0) * inv_det;
        r[2][1] = (-a[0][0] * c4 + a[0][1] * c2 - a[0][3] * c0) * inv_det;
        r[2][2] = (a[3][0] * s4 - a[3][1] * s2 + a[3][3] * s0) * inv_det;
        r[2][3] = (-a[2][0] * s4 + a[2][1] * s2 - a[2][3] * s0) * inv_det;

        r[3][0] = (-a[1][0] * c3 + a[1][1] * c1 - a[1][2] * c0) * inv_det;
        r[3][1] = (a[0][0] * c3 - a[0][1] * c1 + a[0][2] * c0) * inv_det;
        r[3][2] = (-a[3][0] * s3 + a[3][1] * s1 - a[3][2] * s0) * inv_det;
        r[3][3] = (a[2][0] * s3 - a[2][1] * s1 + a[2][2] * s0) * inv_det;

        return Mat4{{Vec4{r[0][0], r[1][0], r[2][0], r[3][0]}, Vec4{r[0][1], r[1][1], r[2][1], r[3][1]},
                     Vec4{r[0][2], r[1][2], r[2][2], r[3][2]}, Vec4{r[0][3], r[1][3], r[2][3], r[3][3]}}};
    }

    Mat4 look_at(const Vec3& eye, const Vec3& target, const Vec3& up) {
        const Vec3 f = normalize(target - eye);
        const Vec3 s = normalize(cross(f, up));
        const Vec3 u = cross(s, f);
        // Rotation rows are s, u, -f.
        return Mat4{{Vec4{s.x, u.x, -f.x, 0.0f}, Vec4{s.y, u.y, -f.y, 0.0f}, Vec4{s.z, u.z, -f.z, 0.0f},
                     Vec4{-dot(s, eye), -dot(u, eye), dot(f, eye), 1.0f}}};
    }

    Mat4 perspective(f32 fov_y_radians, f32 aspect, f32 z_near, f32 z_far) {
        const f32 f = 1.0f / std::tan(fov_y_radians * 0.5f);
        Mat4 m;
        m[0].x = f / aspect;
        m[1].y = -f;
        m[2].z = z_far / (z_near - z_far);
        m[2].w = -1.0f;
        m[3].z = (z_near * z_far) / (z_near - z_far);
        return m;
    }

    Mat4 perspective_reverse_z(f32 fov_y_radians, f32 aspect, f32 z_near, f32 z_far) {
        const f32 f = 1.0f / std::tan(fov_y_radians * 0.5f);
        Mat4 m;
        m[0].x = f / aspect;
        m[1].y = -f;
        m[2].z = z_near / (z_far - z_near);
        m[2].w = -1.0f;
        m[3].z = (z_near * z_far) / (z_far - z_near);
        return m;
    }

    Mat4 orthographic(f32 left, f32 right, f32 bottom, f32 top, f32 z_near, f32 z_far) {
        Mat4 m = Mat4::identity();
        m[0].x = 2.0f / (right - left);
        m[1].y = -2.0f / (top - bottom);
        m[2].z = 1.0f / (z_near - z_far);
        m[3] = Vec4{-(right + left) / (right - left), (top + bottom) / (top - bottom), z_near / (z_near - z_far), 1.0f};
        return m;
    }

}  // namespace ge
