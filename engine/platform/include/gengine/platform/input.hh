#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace ge {
    // Values intentionally match GLFW's key codes so the platform layer can cast directly,
    // without GLFW's headers ever appearing in engine-facing code (see window.cc static_asserts).
    enum class Key : std::int16_t {
        Unknown = -1,
        Space = 32,
        A = 65,
        B = 66,
        D = 68,
        E = 69,
        G = 71,
        Q = 81,
        R = 82,
        S = 83,
        W = 87,
        Escape = 256,
        Right = 262,
        Left = 263,
        Down = 264,
        Up = 265,
    };

    enum class MouseButton : std::uint8_t { Left = 0, Right = 1, Middle = 2 };

    namespace detail {
        // Down/pressed/released flags for N buttons. Out-of-range indices are ignored.
        template <std::size_t N>
        struct ButtonSet {
            std::array<bool, N> down{};
            std::array<bool, N> pressed{};
            std::array<bool, N> released{};

            static bool in_range(int index) { return index >= 0 && static_cast<std::size_t>(index) < N; }

            void begin_frame() {
                pressed.fill(false);
                released.fill(false);
            }

            void set(int index, bool is_down) {
                if (!in_range(index)) return;
                const auto i = static_cast<std::size_t>(index);
                if (is_down && !down[i]) pressed[i] = true;
                if (!is_down && down[i]) released[i] = true;
                down[i] = is_down;
            }

            [[nodiscard]] bool is_down(int index) const {
                return in_range(index) && down[static_cast<std::size_t>(index)];
            }
            [[nodiscard]] bool was_pressed(int index) const {
                return in_range(index) && pressed[static_cast<std::size_t>(index)];
            }
            [[nodiscard]] bool was_released(int index) const {
                return in_range(index) && released[static_cast<std::size_t>(index)];
            }
        };
    }  // namespace detail

    // Snapshot of input for the current frame. The platform layer feeds it; gameplay code reads it.
    class InputState {
    public:
        // Call once per frame BEFORE pumping window events: clears the pressed/released edges.
        void begin_frame();

        void set_key(Key key, bool down);
        void set_mouse_button(MouseButton button, bool down);
        void set_mouse_position(double x, double y);

        [[nodiscard]] bool is_down(Key key) const;
        [[nodiscard]] bool was_pressed(Key key) const;
        [[nodiscard]] bool was_released(Key key) const;

        [[nodiscard]] bool is_down(MouseButton button) const;
        [[nodiscard]] bool was_pressed(MouseButton button) const;
        [[nodiscard]] bool was_released(MouseButton button) const;

        [[nodiscard]] double mouse_x() const { return mouse_x_; }
        [[nodiscard]] double mouse_y() const { return mouse_y_; }

    private:
        static constexpr std::size_t kMaxKeys = 512;
        static constexpr std::size_t kMaxMouseButtons = 8;

        detail::ButtonSet<kMaxKeys> keys_;
        detail::ButtonSet<kMaxMouseButtons> mouse_buttons_;
        double mouse_x_ = 0.0;
        double mouse_y_ = 0.0;
    };
}  // namespace ge
