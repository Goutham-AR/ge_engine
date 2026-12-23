#pragma once

namespace ge {
    // Averages frame time over a sampling window so the displayed numbers are readable.
    class FrameStats {
    public:
        explicit FrameStats(double sample_interval_seconds = 0.5);

        // Feed one frame's delta time. Returns true when fps()/frame_ms() were just refreshed.
        bool tick(double dt);

        [[nodiscard]] double fps() const { return fps_; }
        [[nodiscard]] double frame_ms() const { return frame_ms_; }

    private:
        double interval_;
        double accumulated_ = 0.0;
        int frames_ = 0;
        double fps_ = 0.0;
        double frame_ms_ = 0.0;
    };
}  // namespace ge
