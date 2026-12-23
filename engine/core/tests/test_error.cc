#include <doctest/doctest.h>

#include "gengine/core/error.hh"

TEST_CASE("make_error formats the message and keeps the code") {
    ge::Result<int> r = ge::make_error(ge::ErrorCode::NotFound, "asset {} missing", 42);
    REQUIRE(!r);
    CHECK(r.error().code == ge::ErrorCode::NotFound);
    CHECK(r.error().message == "asset 42 missing");
}

TEST_CASE("Result<void> default-constructs to success") {
    ge::Result<void> r;
    CHECK(r.has_value());
}

TEST_CASE("to_string names every code") {
    CHECK(ge::to_string(ge::ErrorCode::Unknown) == "Unknown");
    CHECK(ge::to_string(ge::ErrorCode::InvalidArgument) == "InvalidArgument");
    CHECK(ge::to_string(ge::ErrorCode::NotFound) == "NotFound");
    CHECK(ge::to_string(ge::ErrorCode::IoError) == "IoError");
    CHECK(ge::to_string(ge::ErrorCode::PlatformError) == "PlatformError");
    CHECK(ge::to_string(ge::ErrorCode::Unsupported) == "Unsupported");
}
