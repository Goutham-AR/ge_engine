#include <doctest/doctest.h>

#include <array>
#include <string>

#include "options.hh"

using ge::player::parse_options;

TEST_CASE("no arguments run the packaged game until its window closes") {
    const auto options = parse_options({});
    REQUIRE(options.has_value());
    CHECK(options->game_folder.empty());
    CHECK(options->frames == 0);
    CHECK_FALSE(options->validate);
}

TEST_CASE("a game folder, a frame count and validation") {
    const auto options = parse_options(std::array{"--frames", "60", "games/x", "--validate"});
    REQUIRE(options.has_value());
    CHECK(options->game_folder == "games/x");
    CHECK(options->frames == 60);
    CHECK(options->validate);
    CHECK(parse_options(std::array{"--help"})->help);
}

TEST_CASE("bad usage names the problem") {
    CHECK(parse_options(std::array{"--frames"}).error().message.contains("--frames"));
    CHECK(parse_options(std::array{"--frames", "0"}).error().message.contains("--frames"));
    CHECK(parse_options(std::array{"--frames", "-1"}).error().message.contains("--frames"));
    CHECK(parse_options(std::array{"--frames", "6x"}).error().message.contains("--frames"));
    CHECK(parse_options(std::array{"--nope"}).error().message.contains("--nope"));
    CHECK(parse_options(std::array{""}).error().message.contains("unknown option"));
    CHECK(parse_options(std::array{"a", "b"}).error().message.contains("b was given too"));
}
