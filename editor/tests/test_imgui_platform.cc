#include <doctest/doctest.h>
#include <imgui.h>

#include "gengine/platform/window_event.hh"
#include "imgui_platform.hh"
#include "imgui_test_context.hh"

using namespace ge;
using namespace ge::editor;

TEST_CASE("typed text and keys reach ImGui") {
    ImGuiTestContext context;
    ImGuiInput input;
    input.feed(ImGui::GetIO(), KeyEvent{.key = Key::A, .down = true});
    input.feed(ImGui::GetIO(), TextEvent{.codepoint = U'a'});
    context.frame([] {
        CHECK(ImGui::IsKeyDown(ImGuiKey_A));
        REQUIRE(ImGui::GetIO().InputQueueCharacters.Size == 1);
        CHECK(ImGui::GetIO().InputQueueCharacters[0] == 'a');
    });
    input.feed(ImGui::GetIO(), KeyEvent{.key = Key::A, .down = false});
    context.frame([] { CHECK_FALSE(ImGui::IsKeyDown(ImGuiKey_A)); });
}

TEST_CASE("every named key maps to a different ImGui key") {
    CHECK(to_imgui_key(Key::Unknown) == ImGuiKey_None);
    CHECK(to_imgui_key(Key::Digit7) == ImGuiKey_7);
    CHECK(to_imgui_key(Key::Z) == ImGuiKey_Z);
    CHECK(to_imgui_key(Key::F24) == ImGuiKey_F24);
    CHECK(to_imgui_key(Key::F25) == ImGuiKey_None);
    CHECK(to_imgui_key(Key::Kp9) == ImGuiKey_Keypad9);
    CHECK(to_imgui_key(Key::Backspace) == ImGuiKey_Backspace);
    CHECK(to_imgui_key(Key::Delete) == ImGuiKey_Delete);
    CHECK(to_imgui_key(Key::RightSuper) == ImGuiKey_RightSuper);
}

// ImGui swaps Cmd and Ctrl on macOS, so shortcuts are written with ImGuiMod_Ctrl and answer to Cmd.
TEST_CASE("either Cmd key sets the shortcut modifier until both are released") {
    ImGuiTestContext context;
    ImGui::GetIO().ConfigMacOSXBehaviors = true;
    ImGuiInput input;
    const auto send = [&](Key key, bool down) {
        input.feed(ImGui::GetIO(), KeyEvent{.key = key, .down = down});
        context.frame();
        return ImGui::GetIO().KeyCtrl;
    };
    CHECK(send(Key::LeftSuper, true));
    CHECK(send(Key::RightSuper, true));
    CHECK(send(Key::LeftSuper, false));  // the right one is still held
    CHECK_FALSE(send(Key::RightSuper, false));
}

TEST_CASE("a shortcut pressed and released within one frame is seen") {
    ImGuiTestContext context;
    ImGui::GetIO().ConfigMacOSXBehaviors = true;
    ImGui::GetIO().ConfigInputTrickleEventQueue = true;  // the default, which the editor uses
    ImGuiInput input;
    for (const KeyEvent& event : {KeyEvent{Key::LeftSuper, true}, KeyEvent{Key::S, true}, KeyEvent{Key::S, false},
                                  KeyEvent{Key::LeftSuper, false}}) {
        input.feed(ImGui::GetIO(), event);
    }
    int pressed = 0;
    for (int i = 0; i < 5; ++i) {
        context.frame([&] { pressed += ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_S) ? 1 : 0; });
    }
    CHECK(pressed == 1);
}

TEST_CASE("mouse events reach ImGui and extra buttons are ignored") {
    ImGuiTestContext context;
    ImGuiInput input;
    input.feed(ImGui::GetIO(), MouseMoveEvent{.x = 40.0, .y = 50.0});
    input.feed(ImGui::GetIO(), MouseButtonEvent{.button = MouseButton::Right, .down = true});
    input.feed(ImGui::GetIO(), MouseButtonEvent{.button = static_cast<MouseButton>(7), .down = true});
    input.feed(ImGui::GetIO(), ScrollEvent{.x = 0.0, .y = -2.0});
    context.frame([] {
        CHECK(ImGui::GetIO().MousePos.x == 40.0f);
        CHECK(ImGui::GetIO().MousePos.y == 50.0f);
        CHECK(ImGui::IsMouseDown(ImGuiMouseButton_Right));
        CHECK(ImGui::GetIO().MouseWheel == -2.0f);
    });
}

TEST_CASE("a zero-size window gives a finite scale") {
    ImGuiTestContext context;
    ImGuiIO& io = ImGui::GetIO();
    set_display(io, {1280, 720}, {2560, 1440});
    CHECK(io.DisplaySize.x == 1280.0f);
    CHECK(io.DisplayFramebufferScale.x == 2.0f);
    CHECK(io.DisplayFramebufferScale.y == 2.0f);
    set_display(io, {0, 0}, {0, 0});
    CHECK(io.DisplayFramebufferScale.x == 1.0f);
    CHECK(io.DisplayFramebufferScale.y == 1.0f);
}
