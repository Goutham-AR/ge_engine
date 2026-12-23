#include <doctest/doctest.h>

#include <chrono>
#include <thread>

#include "gengine/core/timer.hh"

TEST_CASE("Timer measures at least the time slept") {
    ge::Timer timer;
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    CHECK(timer.elapsed_seconds() >= 0.009);
}

TEST_CASE("Timer::lap returns elapsed time and restarts") {
    ge::Timer timer;
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    const double first = timer.lap();
    CHECK(first >= 0.009);
    CHECK(timer.elapsed_seconds() < first);
}

TEST_CASE("Timer::restart resets elapsed time") {
    ge::Timer timer;
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    timer.restart();
    CHECK(timer.elapsed_seconds() < 0.009);
}
