#include <doctest/doctest.h>

#include "gengine/core/math/common.hh"
#include "gengine/core/math/vec.hh"

using namespace ge;

TEST_CASE("cross follows the right-hand rule") {
    CHECK(cross(Vec3{1, 0, 0}, Vec3{0, 1, 0}) == Vec3{0, 0, 1});
    CHECK(cross(Vec3{0, 1, 0}, Vec3{1, 0, 0}) == Vec3{0, 0, -1});
}

TEST_CASE("dot, length and distance") {
    CHECK(dot(Vec3{1, 2, 3}, Vec3{4, 5, 6}) == 32.0f);
    CHECK(length(Vec3{3, 4, 0}) == 5.0f);
    CHECK(length_squared(Vec3{3, 4, 0}) == 25.0f);
    CHECK(distance(Vec2{0, 0}, Vec2{3, 4}) == 5.0f);
    CHECK(dot(Vec4{1, 2, 3, 4}, Vec4{1, 1, 1, 1}) == 10.0f);
}

TEST_CASE("normalize returns unit length") {
    CHECK(approx_equal(length(normalize(Vec3{3, 4, 12})), 1.0f));
    CHECK(approx_equal(length(normalize(Vec2{3, 4})), 1.0f));
    CHECK(approx_equal(length(normalize(Vec4{1, 2, 3, 4})), 1.0f));
}

TEST_CASE("normalize of zero vector is zero, not NaN") {
    CHECK(normalize(Vec3{0, 0, 0}) == Vec3{0, 0, 0});
    CHECK(normalize(Vec2{0, 0}) == Vec2{0, 0});
    CHECK(normalize(Vec4{0, 0, 0, 0}) == Vec4{0, 0, 0, 0});
}

TEST_CASE("lerp endpoints and midpoint") {
    Vec3 a{1, 2, 3};
    Vec3 b{5, 6, 7};
    CHECK(lerp(a, b, 0.0f) == a);
    CHECK(lerp(a, b, 1.0f) == b);
    CHECK(lerp(Vec3{0, 0, 0}, Vec3{2, 4, 6}, 0.5f) == Vec3{1, 2, 3});
    CHECK(lerp(Vec2{0, 0}, Vec2{2, 4}, 0.5f) == Vec2{1, 2});
    CHECK(lerp(Vec4{0, 0, 0, 0}, Vec4{2, 4, 6, 8}, 0.5f) == Vec4{1, 2, 3, 4});
}

TEST_CASE("Vec4 is 16-byte aligned, Vec3 is 12 bytes") {
    static_assert(alignof(Vec4) == 16 && sizeof(Vec3) == 12);
    static_assert(sizeof(Vec2) == 8 && sizeof(Vec4) == 16);
    CHECK(true);
}

TEST_CASE("arithmetic operators") {
    CHECK(Vec3{1, 2, 3} + Vec3{4, 5, 6} == Vec3{5, 7, 9});
    CHECK(Vec3{4, 5, 6} - Vec3{1, 2, 3} == Vec3{3, 3, 3});
    CHECK(-Vec3{1, -2, 3} == Vec3{-1, 2, -3});
    CHECK(Vec3{1, 2, 3} * 2.0f == Vec3{2, 4, 6});
    CHECK(2.0f * Vec3{1, 2, 3} == Vec3{2, 4, 6});
    CHECK(Vec3{1, 2, 3} * Vec3{2, 3, 4} == Vec3{2, 6, 12});
    CHECK(Vec3{2, 4, 6} / 2.0f == Vec3{1, 2, 3});
    CHECK(Vec3{2, 6, 12} / Vec3{2, 3, 4} == Vec3{1, 2, 3});
    CHECK(Vec2{1, 2} + Vec2{3, 4} == Vec2{4, 6});
    CHECK(Vec4{1, 2, 3, 4} * 2.0f == Vec4{2, 4, 6, 8});
}

TEST_CASE("compound assignment operators") {
    Vec3 v{1, 2, 3};
    v += Vec3{1, 1, 1};
    CHECK(v == Vec3{2, 3, 4});
    v -= Vec3{1, 1, 1};
    CHECK(v == Vec3{1, 2, 3});
    v *= 2.0f;
    CHECK(v == Vec3{2, 4, 6});
    v /= 2.0f;
    CHECK(v == Vec3{1, 2, 3});
    v *= Vec3{2, 2, 2};
    CHECK(v == Vec3{2, 4, 6});
    v /= Vec3{2, 2, 2};
    CHECK(v == Vec3{1, 2, 3});
}

TEST_CASE("min, max and approx_equal on vectors") {
    CHECK(min(Vec3{1, 5, 3}, Vec3{4, 2, 6}) == Vec3{1, 2, 3});
    CHECK(max(Vec3{1, 5, 3}, Vec3{4, 2, 6}) == Vec3{4, 5, 6});
    CHECK(approx_equal(Vec3{1, 2, 3}, Vec3{1.000001f, 2, 3}));
    CHECK_FALSE(approx_equal(Vec3{1, 2, 3}, Vec3{1.1f, 2, 3}));
}

TEST_CASE("Vec4 and Vec3 conversions") {
    CHECK(xyz(Vec4{1, 2, 3, 4}) == Vec3{1, 2, 3});
    CHECK(vec4(Vec3{1, 2, 3}, 1.0f) == Vec4{1, 2, 3, 1});
}

TEST_CASE("default-initialised vectors are zero") {
    CHECK(Vec3{} == Vec3{0, 0, 0});
    CHECK(Vec4{} == Vec4{0, 0, 0, 0});
}

TEST_CASE("scalar helpers") {
    CHECK(approx_equal(radians(180.0f), kPi));
    CHECK(approx_equal(1000000.0f, 1000001.0f));  // relative tolerance
    CHECK_FALSE(approx_equal(1.0f, 1.001f));
    CHECK(approx_equal(0.0f, 1e-7f));  // absolute tolerance
}
