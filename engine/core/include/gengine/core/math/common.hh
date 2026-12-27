#pragma once

#include <numbers>

#include "gengine/core/types.hh"

namespace ge {

    inline constexpr f32 kPi = std::numbers::pi_v<f32>;

    constexpr f32 radians(f32 degrees) { return degrees * (kPi / 180.0f); }
    constexpr f32 degrees(f32 radians) { return radians * (180.0f / kPi); }

    // True when the difference is within an absolute OR relative tolerance.
    constexpr bool approx_equal(f32 a, f32 b, f32 epsilon = 1e-5f) {
        const f32 diff = a < b ? b - a : a - b;
        const f32 abs_a = a < 0.0f ? -a : a;
        const f32 abs_b = b < 0.0f ? -b : b;
        return diff <= epsilon || diff <= epsilon * (abs_a > abs_b ? abs_a : abs_b);
    }

}  // namespace ge
