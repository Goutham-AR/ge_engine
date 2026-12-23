#pragma once

#include <array>
#include <cstdint>

#include "gengine/core/math/mat4.hh"
#include "gengine/core/math/vec.hh"
#include "gengine/core/types.hh"

namespace ge {

    // Axis-aligned bounding box. Default is the zero box at the origin.
    struct Aabb {
        Vec3 min{};
        Vec3 max{};
    };

    Aabb merge(const Aabb& a, const Aabb& b);

    // Inclusive on all axes.
    bool contains(const Aabb& box, const Vec3& p);

    // Bounds of the 8 transformed corners.
    Aabb transform(const Aabb& box, const Mat4& m);

    // A point p is inside when dot(normal, p) + distance >= 0.
    struct Plane {
        Vec3 normal{};
        f32 distance = 0.0f;
    };

    // Plane order in Frustum::planes.
    enum FrustumPlane : std::uint8_t { plane_left, plane_right, plane_bottom, plane_top, plane_near, plane_far };

    struct Frustum {
        // Order: left, right, bottom, top, near, far (see FrustumPlane). Normalized, pointing inward.
        // Because projections flip Y, "bottom"/"top" may be swapped relative to world up.
        std::array<Plane, 6> planes{};

        // With perspective_reverse_z the near/far plane slots swap roles; culling is unaffected.
        // Gribb-Hartmann extraction for depth 0..1 clip space (near plane is row 2, not row 3 + row 2).
        static Frustum from_view_projection(const Mat4& view_projection);
    };

    // Positive-vertex test. Conservative: may report boxes near frustum corners as visible, never culls a visible box.
    bool intersects(const Frustum& frustum, const Aabb& box);

}  // namespace ge
