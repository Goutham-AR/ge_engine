#include "gengine/core/fixed_stepper.hh"

#include <algorithm>

namespace ge {
    FixedStepper::FixedStepper(double step_seconds, double max_frame_seconds)
        : step_(step_seconds), max_frame_(max_frame_seconds) {}

    int FixedStepper::advance(double frame_dt) {
        accumulator_ += std::min(frame_dt, max_frame_);

        int steps = 0;
        while (accumulator_ >= step_) {
            accumulator_ -= step_;
            ++steps;
        }
        return steps;
    }
}  // namespace ge
