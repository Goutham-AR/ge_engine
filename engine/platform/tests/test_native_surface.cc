#include <doctest/doctest.h>

#include "gengine/platform/window.hh"

// Needs a display: labelled "gpu" so CI (no GPU/display) skips it.
TEST_CASE("native_surface returns a stable non-null layer") {
    auto window = ge::Window::create({.title = "native_surface test", .width = 64, .height = 64});
    REQUIRE(window.has_value());

    auto first = (*window)->native_surface();
    REQUIRE(first.has_value());
    CHECK(first->metal_layer != nullptr);

    auto second = (*window)->native_surface();
    REQUIRE(second.has_value());
    CHECK(second->metal_layer == first->metal_layer);
}
