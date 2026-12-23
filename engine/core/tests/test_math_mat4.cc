#include <doctest/doctest.h>

#include "gengine/core/math/common.hh"
#include "gengine/core/math/mat4.hh"
#include "gengine/core/math/vec.hh"

using namespace ge;

TEST_CASE("identity is neutral") {
    const Mat4 m = translation({1, 2, 3}) * scaling({2, 3, 4});
    CHECK(approx_equal(Mat4::identity() * m, m));
    CHECK(approx_equal(m * Mat4::identity(), m));
    CHECK(Mat4::identity() * Vec4{1, 2, 3, 4} == Vec4{1, 2, 3, 4});
}

TEST_CASE("translation moves points, not directions") {
    const Mat4 t = translation({1, 2, 3});
    CHECK(transform_point(t, {0, 0, 0}) == Vec3{1, 2, 3});
    CHECK(transform_direction(t, {1, 0, 0}) == Vec3{1, 0, 0});
}

TEST_CASE("matrix multiply applies right-hand side first") {
    const Mat4 m = translation({1, 0, 0}) * scaling({2, 2, 2});
    CHECK(approx_equal(transform_point(m, {1, 0, 0}), Vec3{3, 0, 0}));
}

TEST_CASE("transpose swaps rows and columns") {
    const Mat4 t = translation({1, 2, 3});
    const Mat4 tt = transpose(t);
    CHECK(tt[0].w == 1.0f);
    CHECK(tt[1].w == 2.0f);
    CHECK(tt[2].w == 3.0f);
    CHECK(approx_equal(transpose(tt), t));
}

TEST_CASE("inverse times matrix is identity") {
    const Mat4 m = translation({1, 2, 3}) * scaling({2, 3, 4});
    const auto inv = inverse(m);
    REQUIRE(inv.has_value());
    const Mat4 inv_m =
        inv.value_or(Mat4::identity());  // REQUIRE above guarantees a value; tidy cannot see doctest asserts.
    CHECK(approx_equal(inv_m * m, Mat4::identity()));
    CHECK(approx_equal(m * inv_m, Mat4::identity()));
}

TEST_CASE("inverse of a general matrix") {
    const Mat4 m = perspective(radians(60.0f), 1.5f, 0.1f, 50.0f) * look_at({3, 4, 5}, {0, 1, 0}, {0, 1, 0});
    const auto inv = inverse(m);
    REQUIRE(inv.has_value());
    const Mat4 inv_m =
        inv.value_or(Mat4::identity());  // REQUIRE above guarantees a value; tidy cannot see doctest asserts.
    CHECK(approx_equal(inv_m * m, Mat4::identity(), 1e-3f));
}

TEST_CASE("inverse of singular matrix is nullopt") { CHECK_FALSE(inverse(scaling({1, 0, 1})).has_value()); }

TEST_CASE("look_at puts target in front on -Z") {
    const Mat4 view = look_at({0, 0, 5}, {0, 0, 0}, {0, 1, 0});
    CHECK(approx_equal(transform_point(view, {0, 0, 0}), Vec3{0, 0, -5}));
    CHECK(approx_equal(transform_point(view, {0, 0, 5}), Vec3{0, 0, 0}));
}

TEST_CASE("perspective maps near to 0 and far to 1, y down") {
    const Mat4 p = perspective(radians(90.0f), 1.0f, 0.1f, 100.0f);
    const Vec4 near_clip = p * Vec4{0, 0, -0.1f, 1};
    const Vec4 far_clip = p * Vec4{0, 0, -100.0f, 1};
    const Vec4 up_clip = p * Vec4{0, 1, -1, 1};
    CHECK(approx_equal(near_clip.z / near_clip.w, 0.0f));
    CHECK(approx_equal(far_clip.z / far_clip.w, 1.0f));
    CHECK(up_clip.y / up_clip.w < 0.0f);
}

TEST_CASE("reverse-z maps near to 1 and far to 0") {
    const Mat4 p = perspective_reverse_z(radians(90.0f), 1.0f, 0.1f, 100.0f);
    const Vec4 near_clip = p * Vec4{0, 0, -0.1f, 1};
    const Vec4 far_clip = p * Vec4{0, 0, -100.0f, 1};
    const Vec4 up_clip = p * Vec4{0, 1, -1, 1};
    CHECK(approx_equal(near_clip.z / near_clip.w, 1.0f));
    CHECK(approx_equal(far_clip.z / far_clip.w, 0.0f));
    CHECK(up_clip.y / up_clip.w < 0.0f);
}

TEST_CASE("orthographic maps box to clip volume") {
    const Mat4 o = orthographic(-1, 1, -1, 1, 0, 10);
    CHECK(approx_equal(o * Vec4{1, 1, 0, 1}, Vec4{1, -1, 0, 1}));
    CHECK(approx_equal((o * Vec4{0, 0, -10, 1}).z, 1.0f));
}
