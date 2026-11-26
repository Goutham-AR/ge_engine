#include <doctest/doctest.h>

#include "gengine/core/fixed_stepper.hh"

// 0.25 and 0.125 are exactly representable, so exact comparisons are safe.

TEST_CASE("a frame shorter than the step runs no fixed update") {
    ge::FixedStepper stepper(0.25);
    CHECK(stepper.advance(0.125) == 0);
    CHECK(stepper.alpha() == 0.5);
}

TEST_CASE("leftover time accumulates across frames") {
    ge::FixedStepper stepper(0.25);
    CHECK(stepper.advance(0.125) == 0);
    CHECK(stepper.advance(0.125) == 1);
    CHECK(stepper.alpha() == 0.0);
}

TEST_CASE("a long frame runs several fixed updates") {
    ge::FixedStepper stepper(0.25, 1.0);
    CHECK(stepper.advance(0.75) == 3);
    CHECK(stepper.alpha() == 0.0);
}

TEST_CASE("frame time is clamped to avoid the spiral of death") {
    ge::FixedStepper stepper(0.25, 0.5);
    CHECK(stepper.advance(10.0) == 2);
}

TEST_CASE("step() returns the configured step") {
    ge::FixedStepper stepper(0.125);
    CHECK(stepper.step() == 0.125);
}
