#pragma once

#include <chrono>

namespace ge {
    // Wall-clock stopwatch built on a monotonic clock (never goes backwards).
    class Timer {
    public:
        Timer() noexcept : start_(Clock::now()) {}

        void restart() noexcept { start_ = Clock::now(); }

        [[nodiscard]] double elapsed_seconds() const noexcept {
            return std::chrono::duration<double>(Clock::now() - start_).count();
        }

        // Seconds since construction / the previous lap(); restarts the timer.
        // Calling this once per frame yields the frame's delta time.
        double lap() noexcept {
            const auto now = Clock::now();
            const double seconds = std::chrono::duration<double>(now - start_).count();
            start_ = now;
            return seconds;
        }

    private:
        using Clock = std::chrono::steady_clock;
        Clock::time_point start_;
    };
}  // namespace ge
