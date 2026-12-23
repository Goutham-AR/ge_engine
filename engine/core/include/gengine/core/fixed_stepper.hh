#pragma once

namespace ge {
    // Turns variable real frame times into a whole number of fixed simulation steps.
    class FixedStepper {
    public:
        explicit FixedStepper(double step_seconds = 1.0 / 60.0, double max_frame_seconds = 0.25);

        // Feed the real elapsed frame time; returns how many fixed updates to run this frame.
        int advance(double frame_dt);

        [[nodiscard]] double step() const { return step_; }

        // Fraction (0..1) of the next step already elapsed; used to interpolate rendering.
        [[nodiscard]] double alpha() const { return accumulator_ / step_; }

    private:
        double step_;
        double max_frame_;
        double accumulator_ = 0.0;
    };
}  // namespace ge
