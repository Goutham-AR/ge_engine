#include <doctest/doctest.h>

#include "gengine/core/math/bounds.hh"
#include "gengine/core/math/common.hh"
#include "gengine/core/math/mat4.hh"
#include "gengine/core/math/quat.hh"
#include "gengine/core/math/vec.hh"

using namespace ge;

namespace {

    Frustum make_frustum() {
        const Mat4 view = look_at({0, 0, 5}, {0, 0, 0}, {0, 1, 0});
        const Mat4 proj = perspective(radians(60.0f), 16.0f / 9, 0.1f, 100.0f);
        return Frustum::from_view_projection(proj * view);
    }

    Aabb box_at(const Vec3& centre, f32 half) {
        return Aabb{centre - Vec3{half, half, half}, centre + Vec3{half, half, half}};
    }

}  // namespace

TEST_CASE("box at the origin is visible") { CHECK(intersects(make_frustum(), box_at({0, 0, 0}, 0.5f))); }

TEST_CASE("box behind the camera is culled") { CHECK_FALSE(intersects(make_frustum(), box_at({0, 0, 10}, 0.5f))); }

TEST_CASE("box beyond the far plane is culled") { CHECK_FALSE(intersects(make_frustum(), box_at({0, 0, -200}, 0.5f))); }

TEST_CASE("box far to the side is culled") { CHECK_FALSE(intersects(make_frustum(), box_at({100, 0, 0}, 0.5f))); }

TEST_CASE("box straddling the near plane is visible") {
    // Camera at z = 5, near = 0.1 -> near plane at world z = 4.9. This box spans z 4.8 .. 5.0.
    CHECK(intersects(make_frustum(), Aabb{{-0.1f, -0.1f, 4.8f}, {0.1f, 0.1f, 5.0f}}));
}

TEST_CASE("zero-size box at a visible point is visible") {
    CHECK(intersects(make_frustum(), Aabb{{0, 0, 0}, {0, 0, 0}}));
}

TEST_CASE("frustum planes are normalized") {
    for (const Plane& p : make_frustum().planes) {
        CHECK(approx_equal(length(p.normal), 1.0f, 1e-4f));
    }
}

TEST_CASE("transform of a rotated box encloses all corners") {
    const Aabb b = transform(Aabb{{-1, -1, -1}, {1, 1, 1}}, to_mat4(from_axis_angle({0, 1, 0}, radians(45.0f))));
    CHECK(approx_equal(b.max.x, 1.41421f, 1e-4f));
    CHECK(approx_equal(b.max.y, 1.0f, 1e-4f));
    CHECK(approx_equal(b.min.x, -1.41421f, 1e-4f));
}

TEST_CASE("merge and contains") {
    const Aabb m = merge(Aabb{{0, 0, 0}, {1, 1, 1}}, Aabb{{-1, 2, 0.5f}, {0.5f, 3, 4}});
    CHECK(approx_equal(m.min, Vec3{-1, 0, 0}));
    CHECK(approx_equal(m.max, Vec3{1, 3, 4}));
    CHECK(contains(m, {0, 1, 1}));
    CHECK(contains(m, {1, 3, 4}));
    CHECK_FALSE(contains(m, {1.01f, 1, 1}));
}

TEST_CASE("box between camera and near plane is culled") {
    // Camera at z = 5, near plane at z = 4.9. A GL-style near plane (row3 + row2) would wrongly keep this box.
    CHECK_FALSE(intersects(make_frustum(), Aabb{{-0.01f, -0.01f, 4.92f}, {0.01f, 0.01f, 4.98f}}));
}

TEST_CASE("boxes far above and below are culled") {
    CHECK_FALSE(intersects(make_frustum(), box_at({0, 100, 0}, 0.5f)));
    CHECK_FALSE(intersects(make_frustum(), box_at({0, -100, 0}, 0.5f)));
}
