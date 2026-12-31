#include <doctest/doctest.h>

#include "gengine/platform/input.hh"
#include "gengine/platform/window_event.hh"

TEST_CASE("a key press is 'down' and 'pressed' for the frame it happened") {
    ge::InputState input;
    input.set_key(ge::Key::W, true);

    CHECK(input.is_down(ge::Key::W));
    CHECK(input.was_pressed(ge::Key::W));
    CHECK_FALSE(input.was_released(ge::Key::W));
}

TEST_CASE("the pressed edge clears on the next frame but the key stays down") {
    ge::InputState input;
    input.set_key(ge::Key::W, true);
    input.begin_frame();

    CHECK(input.is_down(ge::Key::W));
    CHECK_FALSE(input.was_pressed(ge::Key::W));
}

TEST_CASE("releasing a key produces a released edge for one frame") {
    ge::InputState input;
    input.set_key(ge::Key::Space, true);
    input.begin_frame();
    input.set_key(ge::Key::Space, false);

    CHECK_FALSE(input.is_down(ge::Key::Space));
    CHECK(input.was_released(ge::Key::Space));

    input.begin_frame();
    CHECK_FALSE(input.was_released(ge::Key::Space));
}

TEST_CASE("setting an already-down key down again does not create a new pressed edge") {
    ge::InputState input;
    input.set_key(ge::Key::A, true);
    input.begin_frame();
    input.set_key(ge::Key::A, true);

    CHECK_FALSE(input.was_pressed(ge::Key::A));
}

TEST_CASE("unknown and out-of-range keys are ignored safely") {
    ge::InputState input;
    input.set_key(ge::Key::Unknown, true);
    input.set_key(static_cast<ge::Key>(100000), true);

    CHECK_FALSE(input.is_down(ge::Key::Unknown));
    CHECK_FALSE(input.is_down(static_cast<ge::Key>(100000)));
}

TEST_CASE("mouse buttons and position are tracked") {
    ge::InputState input;
    input.set_mouse_button(ge::MouseButton::Left, true);
    input.set_mouse_position(12.5, 34.0);

    CHECK(input.is_down(ge::MouseButton::Left));
    CHECK(input.was_pressed(ge::MouseButton::Left));
    CHECK_FALSE(input.is_down(ge::MouseButton::Right));
    CHECK(input.mouse_x() == 12.5);
    CHECK(input.mouse_y() == 34.0);

    input.begin_frame();
    CHECK(input.is_down(ge::MouseButton::Left));
    CHECK_FALSE(input.was_pressed(ge::MouseButton::Left));
}

TEST_CASE("events update the input state") {
    ge::InputState input;
    input.apply(ge::KeyEvent{.key = ge::Key::W, .down = true});
    input.apply(ge::MouseMoveEvent{.x = 12.5, .y = 34.0});
    input.apply(ge::MouseButtonEvent{.button = ge::MouseButton::Right, .down = true});

    CHECK(input.was_pressed(ge::Key::W));
    CHECK(input.mouse_x() == 12.5);
    CHECK(input.mouse_y() == 34.0);
    CHECK(input.is_down(ge::MouseButton::Right));

    input.apply(ge::KeyEvent{.key = ge::Key::W, .down = false});
    CHECK(input.was_released(ge::Key::W));
}

TEST_CASE("text, scroll and focus events leave keys and buttons alone") {
    ge::InputState input;
    input.apply(ge::KeyEvent{.key = ge::Key::W, .down = true});
    input.apply(ge::TextEvent{.codepoint = U'w'});
    input.apply(ge::ScrollEvent{.x = 0.0, .y = 3.0});
    input.apply(ge::FocusEvent{.focused = false});

    CHECK(input.is_down(ge::Key::W));
    CHECK_FALSE(input.is_down(ge::MouseButton::Left));
    CHECK(input.mouse_y() == 0.0);
}

TEST_CASE("mouse motion and scrolling accumulate for one frame, even outside the window") {
    ge::InputState input;
    input.apply(ge::MouseMoveEvent{10, 20});
    CHECK(input.mouse_delta_x() == 0);
    CHECK(input.mouse_delta_y() == 0);
    input.apply(ge::MouseMoveEvent{12, 17});
    input.apply(ge::ScrollEvent{0.5, -1});
    input.apply(ge::MouseMoveEvent{-1.5, 25});
    input.apply(ge::ScrollEvent{-2, 3});
    CHECK(input.mouse_delta_x() == -11.5);
    CHECK(input.mouse_delta_y() == 5);
    CHECK(input.scroll_delta_x() == -1.5);
    CHECK(input.scroll_delta_y() == 2);

    input.begin_frame();
    CHECK(input.mouse_delta_x() == 0);
    CHECK(input.mouse_delta_y() == 0);
    CHECK(input.scroll_delta_x() == 0);
    CHECK(input.scroll_delta_y() == 0);
    input.apply(ge::MouseMoveEvent{-3, 26});
    CHECK(input.mouse_delta_x() == -1.5);
    CHECK(input.mouse_delta_y() == 1);

    input.set_mouse_position(100, 200);
    input.apply(ge::MouseMoveEvent{101, 198});
    CHECK(input.mouse_delta_x() == -0.5);
    CHECK(input.mouse_delta_y() == -1);
}
