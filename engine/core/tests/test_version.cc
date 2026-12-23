#include <doctest/doctest.h>

#include "gengine/core/version.hh"

TEST_CASE("engine_version returns a dotted version string") {
    const auto version = ge::engine_version();
    CHECK_FALSE(version.empty());
    CHECK(version.find('.') != std::string_view::npos);
}
