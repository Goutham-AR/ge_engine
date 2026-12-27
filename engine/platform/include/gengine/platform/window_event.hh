#pragma once

#include <variant>

#include "gengine/core/types.hh"
#include "gengine/platform/key.hh"

namespace ge {
    // One thing that happened to a window. Key repeats are not reported.
    struct KeyEvent {
        Key key = Key::Unknown;
        bool down = false;
    };
    // A typed character after keyboard layout and dead keys: use this for text, KeyEvent for shortcuts.
    struct TextEvent {
        u32 codepoint = 0;
    };
    struct MouseButtonEvent {
        MouseButton button = MouseButton::Left;
        bool down = false;
    };
    // In points from the top-left corner of the window. Unbounded while the cursor is captured.
    struct MouseMoveEvent {
        double x = 0.0;
        double y = 0.0;
    };
    struct ScrollEvent {
        double x = 0.0;
        double y = 0.0;
    };
    struct FocusEvent {
        bool focused = false;
    };

    using WindowEvent = std::variant<KeyEvent, TextEvent, MouseButtonEvent, MouseMoveEvent, ScrollEvent, FocusEvent>;
}  // namespace ge
