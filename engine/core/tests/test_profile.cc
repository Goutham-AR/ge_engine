#include <doctest/doctest.h>

#include "gengine/core/profile.hh"

namespace {
    int profiled_work() {
        GE_PROFILE_FRAME();
        int total = 0;
        {
            GE_PROFILE_ZONE("inner");
            for (int i = 1; i <= 4; ++i) {
                total += i;
            }
        }
        return total;
    }
}  // namespace

TEST_CASE("profile macros compile and do not change behaviour") { CHECK(profiled_work() == 10); }

TEST_CASE("profile macros are usable repeatedly") {
    GE_PROFILE_ZONE("outer");
    CHECK(profiled_work() + profiled_work() == 20);
}
