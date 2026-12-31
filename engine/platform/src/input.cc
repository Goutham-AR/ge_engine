#include "gengine/platform/input.hh"

#include <variant>

namespace ge {
    void InputState::begin_frame() {
        keys_.begin_frame();
        mouse_buttons_.begin_frame();
        mouse_delta_x_ = 0.0;
        mouse_delta_y_ = 0.0;
        scroll_delta_x_ = 0.0;
        scroll_delta_y_ = 0.0;
    }

    void InputState::apply(const WindowEvent& event) {
        if (const auto* key = std::get_if<KeyEvent>(&event)) {
            set_key(key->key, key->down);
        } else if (const auto* button = std::get_if<MouseButtonEvent>(&event)) {
            set_mouse_button(button->button, button->down);
        } else if (const auto* move = std::get_if<MouseMoveEvent>(&event)) {
            if (has_position_) {
                mouse_delta_x_ += move->x - mouse_x_;
                mouse_delta_y_ += move->y - mouse_y_;
            }
            set_mouse_position(move->x, move->y);
        } else if (const auto* scroll = std::get_if<ScrollEvent>(&event)) {
            scroll_delta_x_ += scroll->x;
            scroll_delta_y_ += scroll->y;
        }
    }

    void InputState::set_key(Key key, bool down) { keys_.set(static_cast<int>(key), down); }

    void InputState::set_mouse_button(MouseButton button, bool down) {
        mouse_buttons_.set(static_cast<int>(button), down);
    }

    void InputState::set_mouse_position(double x, double y) {
        has_position_ = true;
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
