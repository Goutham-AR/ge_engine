#include <doctest/doctest.h>

#include "gengine/platform/window.hh"

TEST_CASE("Window::create rejects a non-positive width before touching GLFW") {
    auto result = ge::Window::create({.width = 0});
    REQUIRE(!result);
    CHECK(result.error().code == ge::ErrorCode::InvalidArgument);
}

TEST_CASE("Window::create rejects a non-positive height before touching GLFW") {
    auto result = ge::Window::create({.height = -5});
    REQUIRE(!result);
    CHECK(result.error().code == ge::ErrorCode::InvalidArgument);
}
