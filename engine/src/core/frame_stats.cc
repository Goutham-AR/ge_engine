#include "gengine/core/frame_stats.hh"

namespace ge {
    FrameStats::FrameStats(double sample_interval_seconds) : interval_(sample_interval_seconds) {}

    bool FrameStats::tick(double dt) {
        accumulated_ += dt;
        ++frames_;

        if (accumulated_ < interval_) {
            return false;
        }

        const double frames = static_cast<double>(frames_);
        fps_ = frames / accumulated_;
        frame_ms_ = 1000.0 * accumulated_ / frames;

        accumulated_ = 0.0;
        frames_ = 0;
        return true;
    }
}  // namespace ge
