#pragma once

#include <imgui.h>

#include <array>
#include <string>

#include "gengine/platform/window.hh"
#include "gengine/platform/window_event.hh"

namespace ge::editor {
    ImGuiKey to_imgui_key(Key key);  // ImGuiKey_None if ImGui has no such key

    // The scale is {1, 1} while either size is zero (a minimised window).
    void set_display(ImGuiIO& io, WindowSize points, FramebufferSize pixels);

    // Translates window events. It remembers which modifier keys are held, because ImGui wants one state per modifier
    // while a keyboard has two keys for each.
    class ImGuiInput {
    public:
        void feed(ImGuiIO& io, const WindowEvent& event);

    private:
        std::array<bool, 8> held_modifiers_{};  // LeftShift .. RightSuper
    };

    // Connects the current ImGui context to a window: input, clipboard, cursor and display size.
    class ImGuiPlatform {
    public:
        explicit ImGuiPlatform(Window& window);
        ~ImGuiPlatform();
        ImGuiPlatform(const ImGuiPlatform&) = delete;
        ImGuiPlatform& operator=(const ImGuiPlatform&) = delete;
        ImGuiPlatform(ImGuiPlatform&&) = delete;
        ImGuiPlatform& operator=(ImGuiPlatform&&) = delete;

        // Call once per frame after Window::poll_events() and before ImGui::NewFrame().
        void new_frame(double dt);

        // Hides the cursor and lets it move without bounds, for camera look. Meanwhile ImGui sees the mouse stay where
        // it was, so other panels do not react to it.
        void set_mouse_captured(bool captured);

    private:
        Window& window_;
        ImGuiInput input_;
        bool mouse_captured_ = false;
        std::string clipboard_;  // keeps the text alive that ImGui reads after the callback returns
    };
}  // namespace ge::editor
