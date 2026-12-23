#include "gengine/platform/input.hh"

namespace ge {
    void InputState::begin_frame() {
        keys_.begin_frame();
        mouse_buttons_.begin_frame();
    }

    void InputState::set_key(Key key, bool down) { keys_.set(static_cast<int>(key), down); }

    void InputState::set_mouse_button(MouseButton button, bool down) {
        mouse_buttons_.set(static_cast<int>(button), down);
    }

    void InputState::set_mouse_position(double x, double y) {
        mouse_x_ = x;
        mouse_y_ = y;
    }

    bool InputState::is_down(Key key) const { return keys_.is_down(static_cast<int>(key)); }
    bool InputState::was_pressed(Key key) const { return keys_.was_pressed(static_cast<int>(key)); }
    bool InputState::was_released(Key key) const { return keys_.was_released(static_cast<int>(key)); }

    bool InputState::is_down(MouseButton button) const { return mouse_buttons_.is_down(static_cast<int>(button)); }
    bool InputState::was_pressed(MouseButton button) const {
        return mouse_buttons_.was_pressed(static_cast<int>(button));
    }
    bool InputState::was_released(MouseButton button) const {
        return mouse_buttons_.was_released(static_cast<int>(button));
    }
}  // namespace ge
