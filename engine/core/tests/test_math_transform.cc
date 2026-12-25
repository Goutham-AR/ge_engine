#include <doctest/doctest.h>

#include "gengine/core/math/common.hh"
#include "gengine/core/math/transform.hh"

using namespace ge;

TEST_CASE("decompose inverts compose") {
    const Trs trs{
        .translation = {1, -2, 3}, .rotation = from_axis_angle({0, 1, 0}, radians(40.0f)), .scale = {2, 2, 2}};
    const Mat4 m = compose(trs);
    const Trs back = decompose(m);
    CHECK(approx_equal(compose(back), m));
    CHECK(back.scale.x == doctest::Approx(2.0f).epsilon(1e-5));
    CHECK(back.scale.y == doctest::Approx(2.0f).epsilon(1e-5));
    CHECK(back.scale.z == doctest::Approx(2.0f).epsilon(1e-5));
    CHECK(approx_equal(back.translation, Vec3{1, -2, 3}));
}

TEST_CASE("decompose handles non-uniform scale and a rotation past 180 degrees") {
    const Trs trs{.translation = {0, 0, 0},
                  .rotation = from_axis_angle(normalize(Vec3{1, 2, 3}), radians(250.0f)),
                  .scale = {1, 3, 0.5f}};
    const Mat4 m = compose(trs);
    CHECK(approx_equal(compose(decompose(m)), m, 1e-4f));
}

TEST_CASE("compose of the default Trs is identity") { CHECK(approx_equal(compose(Trs{}), Mat4::identity())); }

TEST_CASE("decompose covers every quaternion extraction branch") {
    // 180-degree turns make the trace -1, so the x-, y- or z-dominant branch runs, picked by the axis's largest
    // component. Skewed axes keep the off-diagonal terms each branch reads non-zero.
    for (const Vec3 axis :
         {normalize(Vec3{1, 0.5f, 0.2f}), normalize(Vec3{0.2f, 1, 0.5f}), normalize(Vec3{0.5f, 0.2f, 1})}) {
        const Trs trs{.translation = {4, 5, 6}, .rotation = from_axis_angle(axis, radians(180.0f)), .scale = {1, 2, 3}};
        const Mat4 m = compose(trs);
        CHECK(approx_equal(compose(decompose(m)), m, 1e-4f));
    }
}

TEST_CASE("decompose keeps a mirror") {
    // An odd number of negative scale axes is a reflection, which no rotation can express.
    for (const Vec3 scale : {Vec3{-1, 1, 1}, Vec3{2, -3, 0.5f}, Vec3{1, 2, -3}, Vec3{-1, -2, -3}}) {
        const Trs trs{.translation = {5, 0, -1},
                      .rotation = from_axis_angle(normalize(Vec3{1, 2, 3}), radians(70.0f)),
                      .scale = scale};
        const Mat4 m = compose(trs);
        CHECK(approx_equal(compose(decompose(m)), m, 1e-4f));
    }
}
