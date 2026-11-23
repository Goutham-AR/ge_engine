#include <doctest/doctest.h>

#include <string>
#include <utility>
#include <vector>

#include "gengine/core/log.hh"

TEST_CASE("Log forwards formatted messages to the sink") {
    std::vector<std::pair<ge::LogLevel, std::string>> captured;
    ge::Log::set_sink([&](ge::LogLevel level, std::string_view message) {
        captured.emplace_back(level, std::string(message));
    });

    ge::Log::info("hello {} #{}", "world", 42);
    ge::Log::error("bad");
    ge::Log::reset_sink();

    REQUIRE(captured.size() == 2);
    CHECK(captured[0].first == ge::LogLevel::Info);
    CHECK(captured[0].second == "hello world #42");
    CHECK(captured[1].first == ge::LogLevel::Error);
    CHECK(captured[1].second == "bad");
}

TEST_CASE("Log levels map to the matching helper") {
    std::vector<ge::LogLevel> levels;
    ge::Log::set_sink([&](ge::LogLevel level, std::string_view) { levels.push_back(level); });

    ge::Log::trace("t");
    ge::Log::info("i");
    ge::Log::warn("w");
    ge::Log::error("e");
    ge::Log::reset_sink();

    REQUIRE(levels.size() == 4);
    CHECK(levels[0] == ge::LogLevel::Trace);
    CHECK(levels[1] == ge::LogLevel::Info);
    CHECK(levels[2] == ge::LogLevel::Warn);
    CHECK(levels[3] == ge::LogLevel::Error);
}
