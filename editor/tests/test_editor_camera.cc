#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>

#include "editor_camera.hh"
#include "gengine/core/math/common.hh"
#include "gengine/core/math/mat4.hh"

using namespace ge;
using namespace ge::editor;

namespace {
    // The world direction the camera looks in.
    Vec3 forward(const EditorCamera& camera) {
        const auto to_world = inverse(camera.view());
        if (!to_world) {
            FAIL("the view matrix has no inverse");
            return {};
        }
        return transform_point(*to_world, Vec3{0, 0, -1}) - camera.position();
    }

    f32 yaw(const EditorCamera& camera) {
        const Vec3 f = forward(camera);
        return std::atan2(f.x, -f.z);  // 0 along -Z, 90 degrees along +X
    }

    // Turns right in small steps until the camera looks along world +X.
    void look_along_x(EditorCamera& camera) {
        camera.update({.active = true, .look_x = 1.0f}, 0.0f);
        const f32 per_point = yaw(camera);
        REQUIRE(per_point > 0.0f);
        camera.update({.active = true, .look_x = (radians(90.0f) - per_point) / per_point}, 0.0f);
        REQUIRE(approx_equal(forward(camera), Vec3{1, 0, 0}, 1e-3f));
    }
}  // namespace

TEST_CASE("the camera moves along its own axes") {
    EditorCamera camera;
    CHECK(approx_equal(forward(camera), Vec3{0, 0, -1}, 1e-4f));
    look_along_x(camera);
    const Vec3 start = camera.position();

    Vec3 expected;
    CameraInput input{.active = true};
    SUBCASE("forward") {
        input.move = {0, 0, 1};
        expected = {1, 0, 0};
    }
    SUBCASE("right") {
        input.move = {1, 0, 0};
        expected = {0, 0, 1};
    }
    SUBCASE("up") {
        input.move = {0, 1, 0};
        expected = {0, 1, 0};
    }
    camera.update(input, 0.5f);
    const Vec3 moved = camera.position() - start;
    REQUIRE(length(moved) > 0.0f);
    CHECK(approx_equal(normalize(moved), expected, 1e-3f));

    input.fast = true;
    const Vec3 before_fast = camera.position();
    camera.update(input, 0.5f);
    CHECK(length(camera.position() - before_fast) > 1.5f * length(moved));
}

TEST_CASE("moving along two axes is not faster than along one") {
    EditorCamera straight;
    EditorCamera diagonal;
    const Vec3 start = straight.position();
    straight.update({.active = true, .move = {0, 0, 1}}, 1.0f);
    diagonal.update({.active = true, .move = {1, 0, 1}}, 1.0f);
    CHECK(approx_equal(length(diagonal.position() - start), length(straight.position() - start), 1e-4f));
}

TEST_CASE("movement does not depend on the frame rate") {
    EditorCamera slow;
    EditorCamera quick;
    const CameraInput input{.active = true, .move = {0.5f, 0, 1}};
    slow.update(input, 0.1f);
    for (int i = 0; i < 10; ++i) {
        quick.update(input, 0.01f);
    }
    CHECK(slow.position() != EditorCamera{}.position());
    CHECK(approx_equal(slow.position(), quick.position(), 1e-4f));
}

TEST_CASE("pitch stops short of straight up and down") {
    EditorCamera camera;
    f32 look = 0.0f;
    f32 sign = 0.0f;
    SUBCASE("mouse up looks up") {
        look = -1e6f;
        sign = 1.0f;
    }
    SUBCASE("mouse down looks down") {
        look = 1e6f;
        sign = -1.0f;
    }
    camera.update({.active = true, .look_y = look}, 0.016f);
    const f32 pitch = std::asin(std::clamp(forward(camera).y, -1.0f, 1.0f));
    CHECK(std::isfinite(pitch));
    CHECK(pitch * sign > radians(80.0f));
    CHECK(pitch * sign < radians(89.1f));
}

TEST_CASE("an inactive camera ignores move and look but still scrolls") {
    EditorCamera camera;
    const Vec3 start = camera.position();
    camera.update({.move = {1, 1, 1}, .look_x = 100, .look_y = 100}, 0.1f);
    CHECK(camera.position() == start);
    CHECK(approx_equal(forward(camera), Vec3{0, 0, -1}, 1e-4f));
    camera.update({.scroll = 1.0f}, 0.1f);
    CHECK(camera.position().z < start.z);
}

TEST_CASE("the projection follows the aspect ratio") {
    const EditorCamera camera;
    const Mat4 wide = camera.projection(2.0f);
    CHECK(approx_equal(std::abs(wide[1].y), 2.0f * wide[0].x, 1e-4f));  // y is flipped for Vulkan
}
