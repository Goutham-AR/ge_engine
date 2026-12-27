#include <doctest/doctest.h>

#include <cmath>

#include "gengine/core/math/common.hh"
#include "gengine/core/math/mat4.hh"
#include "gengine/core/math/quat.hh"
#include "gengine/core/math/vec.hh"

using namespace ge;

TEST_CASE("90 degrees about +Z turns +X into +Y") {
    const Quat q = from_axis_angle({0, 0, 1}, radians(90.0f));
    CHECK(approx_equal(rotate(q, {1, 0, 0}), Vec3{0, 1, 0}));
}

TEST_CASE("composition applies right operand first") {
    const Quat qz90 = from_axis_angle({0, 0, 1}, radians(90.0f));
    const Quat qx90 = from_axis_angle({1, 0, 0}, radians(90.0f));
    const Vec3 v{0, 1, 0};
    CHECK(approx_equal(rotate(qz90 * qx90, v), rotate(qz90, rotate(qx90, v))));
}

TEST_CASE("to_mat4 matches rotate") {
    const Quat q = from_axis_angle(normalize(Vec3{1, 2, 3}), 1.1f);
    const Vec3 v{0.5f, -2.0f, 3.0f};
    CHECK(approx_equal(transform_direction(to_mat4(q), v), rotate(q, v), 1e-4f));
}

TEST_CASE("slerp halfway between 0 and 90 degrees is 45 degrees") {
    const Quat a = Quat::identity();
    const Quat b = from_axis_angle({0, 0, 1}, radians(90.0f));
    CHECK(approx_equal(slerp(a, b, 0.5f), from_axis_angle({0, 0, 1}, radians(45.0f))));
}

TEST_CASE("slerp of identical quaternions is stable") {
    const Quat q = from_axis_angle({0, 1, 0}, 0.7f);
    const Quat r = slerp(q, q, 0.5f);
    CHECK(std::isfinite(r.x));
    CHECK(std::isfinite(r.y));
    CHECK(std::isfinite(r.z));
    CHECK(std::isfinite(r.w));
    CHECK(approx_equal(r, q));
}

TEST_CASE("slerp takes the shortest path for negated input") {
    const Quat q = from_axis_angle({0, 1, 0}, 0.7f);
    CHECK(approx_equal(slerp(q, Quat{-q.x, -q.y, -q.z, -q.w}, 0.5f), q));
}

TEST_CASE("zero axis gives identity") { CHECK(approx_equal(from_axis_angle({0, 0, 0}, 1.0f), Quat::identity())); }

TEST_CASE("inverse undoes rotation and zero normalizes to identity") {
    const Quat q = from_axis_angle(normalize(Vec3{1, 2, 3}), 1.1f);
    CHECK(approx_equal(q * inverse(q), Quat::identity()));
    CHECK(approx_equal(normalize(Quat{0, 0, 0, 0}), Quat::identity()));
    CHECK(approx_equal(inverse(Quat{0, 0, 0, 0}), Quat::identity()));
}

TEST_CASE("degrees undoes radians") { CHECK(approx_equal(degrees(radians(37.5f)), 37.5f)); }

TEST_CASE("euler angles are pitch about X, yaw about Y and roll about Z, applied roll first") {
    CHECK(approx_equal(from_euler({0.5f, 0, 0}), from_axis_angle({1, 0, 0}, 0.5f)));
    CHECK(approx_equal(from_euler({0, 0.5f, 0}), from_axis_angle({0, 1, 0}, 0.5f)));
    CHECK(approx_equal(from_euler({0, 0, 0.5f}), from_axis_angle({0, 0, 1}, 0.5f)));
    const Quat expected =
        from_axis_angle({0, 1, 0}, 0.4f) * from_axis_angle({1, 0, 0}, 0.3f) * from_axis_angle({0, 0, 1}, 0.2f);
    CHECK(approx_equal(from_euler({0.3f, 0.4f, 0.2f}), expected));
}

TEST_CASE("euler angles round-trip") {
    for (const f32 pitch : {-89.0f, -30.0f, 0.0f, 45.0f, 89.0f}) {
        for (const f32 yaw : {-170.0f, 0.0f, 90.0f}) {
            for (const f32 roll : {-60.0f, 0.0f, 30.0f}) {
                CAPTURE(pitch);
                CAPTURE(yaw);
                CAPTURE(roll);
                const Quat q = from_euler({radians(pitch), radians(yaw), radians(roll)});
                const Vec3 angles = to_euler(q);
                CHECK(approx_equal(from_euler(angles), q, 1e-4f));
                CHECK(approx_equal(angles, Vec3{radians(pitch), radians(yaw), radians(roll)}, 1e-3f));
            }
        }
    }
}

TEST_CASE("looking straight up and down still gives the same rotation") {
    for (const f32 pitch : {-90.0f, -89.99f, 89.99f, 90.0f}) {
        CAPTURE(pitch);
        const Quat q = from_euler({radians(pitch), radians(30.0f), radians(20.0f)});
        const Vec3 angles = to_euler(q);
        CHECK(approx_equal(from_euler(angles), q, 1e-4f));
        CHECK(approx_equal(angles.x, radians(pitch), 1e-3f));
    }
    CHECK(to_euler(from_euler({radians(90.0f), radians(30.0f), radians(20.0f)})).z == 0.0f);
}

TEST_CASE("euler angles ignore the quaternion's length") {
    const Quat q = from_euler({0.3f, 0.4f, 0.2f});
    CHECK(approx_equal(to_euler(Quat{q.x * 3, q.y * 3, q.z * 3, q.w * 3}), Vec3{0.3f, 0.4f, 0.2f}, 1e-4f));
    CHECK(approx_equal(to_euler(Quat{0, 0, 0, 0}), Vec3{0, 0, 0}));
}
