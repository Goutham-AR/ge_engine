#pragma once

#include <array>
#include <string_view>

#include "gengine/platform/key.hh"

namespace ge::scripting {
    template <typename Button>
    struct InputName {
        std::string_view name;
        Button button;
    };

    inline constexpr std::array kKeys{
#define GE_KEY(name, code) InputName<Key>{#name, Key::name},
#include "gengine/platform/keys.inc"
#undef GE_KEY
    };

    inline constexpr std::array kMouseButtons{
        InputName<MouseButton>{"Left", MouseButton::Left},
        InputName<MouseButton>{"Right", MouseButton::Right},
        InputName<MouseButton>{"Middle", MouseButton::Middle},
    };
}  // namespace ge::scripting
