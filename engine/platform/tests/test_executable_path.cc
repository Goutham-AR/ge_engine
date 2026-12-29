#include <doctest/doctest.h>

#include "gengine/platform/executable_path.hh"

TEST_CASE("the executable path is this test program") {
    const auto path = ge::executable_path();
    REQUIRE(path.has_value());
    CHECK(path->is_absolute());
    CHECK(path->filename() == "gengine_platform_tests");
    CHECK(std::filesystem::is_regular_file(*path));
}
