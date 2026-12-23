#include <doctest/doctest.h>

#include "gengine/core/frame_stats.hh"

// Powers of two (0.25, 1/64) are exactly representable as doubles, so these
// tests can use exact comparisons without floating-point surprises.

TEST_CASE("FrameStats refreshes once the sample interval has elapsed") {
    ge::FrameStats stats(0.5);
    CHECK_FALSE(stats.tick(0.25));
    CHECK(stats.tick(0.25));
    CHECK(stats.fps() == 4.0);
    CHECK(stats.frame_ms() == 250.0);
}

TEST_CASE("FrameStats reports 64 fps for 64 frames per second") {
    ge::FrameStats stats(0.5);
    bool refreshed = false;
    for (int i = 0; i < 32; ++i) {
        refreshed = stats.tick(1.0 / 64.0);
    }
    CHECK(refreshed);
    CHECK(stats.fps() == 64.0);
    CHECK(stats.frame_ms() == 15.625);
}

TEST_CASE("FrameStats starts at zero before the first sample") {
    ge::FrameStats stats;
    CHECK(stats.fps() == 0.0);
    CHECK(stats.frame_ms() == 0.0);
}
