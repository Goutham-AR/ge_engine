#pragma once

#include <cstdint>

namespace ge {
    // Values intentionally match GLFW's key codes so the platform layer can cast directly,
    // without GLFW's headers ever appearing in engine-facing code (see key_codes.cc static_asserts).
    enum class Key : std::int16_t {
        Unknown = -1,
#define GE_KEY(name, code) name = (code),
#include "gengine/platform/keys.inc"
#undef GE_KEY
    };

    enum class MouseButton : std::uint8_t { Left = 0, Right = 1, Middle = 2 };
}  // namespace ge
