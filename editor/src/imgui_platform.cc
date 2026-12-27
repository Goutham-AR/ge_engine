#include "imgui_platform.hh"

#include <utility>
#include <variant>

namespace ge::editor {
    namespace {
        CursorShape to_cursor_shape(ImGuiMouseCursor cursor) {
            switch (cursor) {
                case ImGuiMouseCursor_TextInput:
                    return CursorShape::TextInput;
                case ImGuiMouseCursor_ResizeAll:
                    return CursorShape::ResizeAll;
                case ImGuiMouseCursor_ResizeNS:
                    return CursorShape::ResizeNS;
                case ImGuiMouseCursor_ResizeEW:
                    return CursorShape::ResizeEW;
                case ImGuiMouseCursor_ResizeNESW:
                    return CursorShape::ResizeNESW;
                case ImGuiMouseCursor_ResizeNWSE:
                    return CursorShape::ResizeNWSE;
                case ImGuiMouseCursor_Hand:
                    return CursorShape::Hand;
                case ImGuiMouseCursor_NotAllowed:
                    return CursorShape::NotAllowed;
                default:
                    return CursorShape::Arrow;
            }
        }
    }  // namespace

    ImGuiKey to_imgui_key(Key key) {
        switch (key) {
            case Key::Space:
                return ImGuiKey_Space;
            case Key::Apostrophe:
                return ImGuiKey_Apostrophe;
            case Key::Comma:
                return ImGuiKey_Comma;
            case Key::Minus:
                return ImGuiKey_Minus;
            case Key::Period:
                return ImGuiKey_Period;
            case Key::Slash:
                return ImGuiKey_Slash;
            case Key::Digit0:
                return ImGuiKey_0;
            case Key::Digit1:
                return ImGuiKey_1;
            case Key::Digit2:
                return ImGuiKey_2;
            case Key::Digit3:
                return ImGuiKey_3;
            case Key::Digit4:
                return ImGuiKey_4;
            case Key::Digit5:
                return ImGuiKey_5;
            case Key::Digit6:
                return ImGuiKey_6;
            case Key::Digit7:
                return ImGuiKey_7;
            case Key::Digit8:
                return ImGuiKey_8;
            case Key::Digit9:
                return ImGuiKey_9;
            case Key::Semicolon:
                return ImGuiKey_Semicolon;
            case Key::Equal:
                return ImGuiKey_Equal;
            case Key::A:
                return ImGuiKey_A;
            case Key::B:
                return ImGuiKey_B;
            case Key::C:
                return ImGuiKey_C;
            case Key::D:
                return ImGuiKey_D;
            case Key::E:
                return ImGuiKey_E;
            case Key::F:
                return ImGuiKey_F;
            case Key::G:
                return ImGuiKey_G;
            case Key::H:
                return ImGuiKey_H;
            case Key::I:
                return ImGuiKey_I;
            case Key::J:
                return ImGuiKey_J;
            case Key::K:
                return ImGuiKey_K;
            case Key::L:
                return ImGuiKey_L;
            case Key::M:
                return ImGuiKey_M;
            case Key::N:
                return ImGuiKey_N;
            case Key::O:
                return ImGuiKey_O;
            case Key::P:
                return ImGuiKey_P;
            case Key::Q:
                return ImGuiKey_Q;
            case Key::R:
                return ImGuiKey_R;
            case Key::S:
                return ImGuiKey_S;
            case Key::T:
                return ImGuiKey_T;
            case Key::U:
                return ImGuiKey_U;
            case Key::V:
                return ImGuiKey_V;
            case Key::W:
                return ImGuiKey_W;
            case Key::X:
                return ImGuiKey_X;
            case Key::Y:
                return ImGuiKey_Y;
            case Key::Z:
                return ImGuiKey_Z;
            case Key::LeftBracket:
                return ImGuiKey_LeftBracket;
            case Key::Backslash:
                return ImGuiKey_Backslash;
            case Key::RightBracket:
                return ImGuiKey_RightBracket;
            case Key::GraveAccent:
                return ImGuiKey_GraveAccent;
            case Key::World1:
                return ImGuiKey_Oem102;
            case Key::Escape:
                return ImGuiKey_Escape;
            case Key::Enter:
                return ImGuiKey_Enter;
            case Key::Tab:
                return ImGuiKey_Tab;
            case Key::Backspace:
                return ImGuiKey_Backspace;
            case Key::Insert:
                return ImGuiKey_Insert;
            case Key::Delete:
                return ImGuiKey_Delete;
            case Key::Right:
                return ImGuiKey_RightArrow;
            case Key::Left:
                return ImGuiKey_LeftArrow;
            case Key::Down:
                return ImGuiKey_DownArrow;
            case Key::Up:
                return ImGuiKey_UpArrow;
            case Key::PageUp:
                return ImGuiKey_PageUp;
            case Key::PageDown:
                return ImGuiKey_PageDown;
            case Key::Home:
                return ImGuiKey_Home;
            case Key::End:
                return ImGuiKey_End;
            case Key::CapsLock:
                return ImGuiKey_CapsLock;
            case Key::ScrollLock:
                return ImGuiKey_ScrollLock;
            case Key::NumLock:
                return ImGuiKey_NumLock;
            case Key::PrintScreen:
                return ImGuiKey_PrintScreen;
            case Key::Pause:
                return ImGuiKey_Pause;
            case Key::F1:
                return ImGuiKey_F1;
            case Key::F2:
                return ImGuiKey_F2;
            case Key::F3:
                return ImGuiKey_F3;
            case Key::F4:
                return ImGuiKey_F4;
            case Key::F5:
                return ImGuiKey_F5;
            case Key::F6:
                return ImGuiKey_F6;
            case Key::F7:
                return ImGuiKey_F7;
            case Key::F8:
                return ImGuiKey_F8;
            case Key::F9:
                return ImGuiKey_F9;
            case Key::F10:
                return ImGuiKey_F10;
            case Key::F11:
                return ImGuiKey_F11;
            case Key::F12:
                return ImGuiKey_F12;
            case Key::F13:
                return ImGuiKey_F13;
            case Key::F14:
                return ImGuiKey_F14;
            case Key::F15:
                return ImGuiKey_F15;
            case Key::F16:
                return ImGuiKey_F16;
            case Key::F17:
                return ImGuiKey_F17;
            case Key::F18:
                return ImGuiKey_F18;
            case Key::F19:
                return ImGuiKey_F19;
            case Key::F20:
                return ImGuiKey_F20;
            case Key::F21:
                return ImGuiKey_F21;
            case Key::F22:
                return ImGuiKey_F22;
            case Key::F23:
                return ImGuiKey_F23;
            case Key::F24:
                return ImGuiKey_F24;
            case Key::Kp0:
                return ImGuiKey_Keypad0;
            case Key::Kp1:
                return ImGuiKey_Keypad1;
            case Key::Kp2:
                return ImGuiKey_Keypad2;
            case Key::Kp3:
                return ImGuiKey_Keypad3;
            case Key::Kp4:
                return ImGuiKey_Keypad4;
            case Key::Kp5:
                return ImGuiKey_Keypad5;
            case Key::Kp6:
                return ImGuiKey_Keypad6;
            case Key::Kp7:
                return ImGuiKey_Keypad7;
            case Key::Kp8:
                return ImGuiKey_Keypad8;
            case Key::Kp9:
                return ImGuiKey_Keypad9;
            case Key::KpDecimal:
                return ImGuiKey_KeypadDecimal;
            case Key::KpDivide:
                return ImGuiKey_KeypadDivide;
            case Key::KpMultiply:
                return ImGuiKey_KeypadMultiply;
            case Key::KpSubtract:
                return ImGuiKey_KeypadSubtract;
            case Key::KpAdd:
                return ImGuiKey_KeypadAdd;
            case Key::KpEnter:
                return ImGuiKey_KeypadEnter;
            case Key::KpEqual:
                return ImGuiKey_KeypadEqual;
            case Key::LeftShift:
                return ImGuiKey_LeftShift;
            case Key::LeftControl:
                return ImGuiKey_LeftCtrl;
            case Key::LeftAlt:
                return ImGuiKey_LeftAlt;
            case Key::LeftSuper:
                return ImGuiKey_LeftSuper;
            case Key::RightShift:
                return ImGuiKey_RightShift;
            case Key::RightControl:
                return ImGuiKey_RightCtrl;
            case Key::RightAlt:
                return ImGuiKey_RightAlt;
            case Key::RightSuper:
                return ImGuiKey_RightSuper;
            case Key::Menu:
                return ImGuiKey_Menu;
            default:
                return ImGuiKey_None;
        }
    }

    void set_display(ImGuiIO& io, WindowSize points, FramebufferSize pixels) {
        io.DisplaySize = {static_cast<float>(points.width), static_cast<float>(points.height)};
        const bool visible = points.width > 0 && points.height > 0 && pixels.width > 0 && pixels.height > 0;
        io.DisplayFramebufferScale = visible ? ImVec2{static_cast<float>(pixels.width) / io.DisplaySize.x,
                                                      static_cast<float>(pixels.height) / io.DisplaySize.y}
                                             : ImVec2{1.0f, 1.0f};
    }

    void ImGuiInput::feed(ImGuiIO& io, const WindowEvent& event) {
        if (const auto* key = std::get_if<KeyEvent>(&event)) {
            constexpr int kFirst =
                static_cast<int>(Key::LeftShift);  // left and right are 4 apart: Shift, Ctrl, Alt, Cmd
            const int modifier = static_cast<int>(key->key) - kFirst;
            if (modifier >= 0 && std::cmp_less(modifier, held_modifiers_.size())) {
                held_modifiers_.at(static_cast<std::size_t>(modifier)) = key->down;
                constexpr std::array kMods{ImGuiMod_Shift, ImGuiMod_Ctrl, ImGuiMod_Alt, ImGuiMod_Super};
                const auto pair = static_cast<std::size_t>(modifier) % kMods.size();
                io.AddKeyEvent(kMods.at(pair), held_modifiers_.at(pair) || held_modifiers_.at(pair + kMods.size()));
            }
            if (const ImGuiKey mapped = to_imgui_key(key->key); mapped != ImGuiKey_None) {
                io.AddKeyEvent(mapped, key->down);
            }
        } else if (const auto* text = std::get_if<TextEvent>(&event)) {
            io.AddInputCharacter(text->codepoint);
        } else if (const auto* button = std::get_if<MouseButtonEvent>(&event)) {
            const int index = static_cast<int>(button->button);
            if (index < ImGuiMouseButton_COUNT) {
                io.AddMouseButtonEvent(index, button->down);
            }
        } else if (const auto* move = std::get_if<MouseMoveEvent>(&event)) {
            io.AddMousePosEvent(static_cast<float>(move->x), static_cast<float>(move->y));
        } else if (const auto* scroll = std::get_if<ScrollEvent>(&event)) {
            io.AddMouseWheelEvent(static_cast<float>(scroll->x), static_cast<float>(scroll->y));
        } else if (const auto* focus = std::get_if<FocusEvent>(&event)) {
            io.AddFocusEvent(focus->focused);
        }
    }

    ImGuiPlatform::ImGuiPlatform(Window& window) : window_(window) {
        ImGuiIO& io = ImGui::GetIO();
        io.BackendPlatformName = "gengine_window";
        io.BackendFlags |= ImGuiBackendFlags_HasMouseCursors;
        ImGuiPlatformIO& platform = ImGui::GetPlatformIO();
        platform.Platform_ClipboardUserData = this;
        platform.Platform_GetClipboardTextFn = [](ImGuiContext*) -> const char* {
            auto* self = static_cast<ImGuiPlatform*>(ImGui::GetPlatformIO().Platform_ClipboardUserData);
            self->clipboard_ = self->window_.clipboard_text();
            return self->clipboard_.c_str();
        };
        platform.Platform_SetClipboardTextFn = [](ImGuiContext*, const char* text) {
            static_cast<ImGuiPlatform*>(ImGui::GetPlatformIO().Platform_ClipboardUserData)
                ->window_.set_clipboard_text(text);
        };
    }

    ImGuiPlatform::~ImGuiPlatform() {
        ImGuiPlatformIO& platform = ImGui::GetPlatformIO();
        platform.Platform_ClipboardUserData = nullptr;
        platform.Platform_GetClipboardTextFn = nullptr;
        platform.Platform_SetClipboardTextFn = nullptr;
    }

    void ImGuiPlatform::new_frame(double dt) {
        ImGuiIO& io = ImGui::GetIO();
        set_display(io, window_.window_size(), window_.framebuffer_size());
        io.DeltaTime = dt > 0.0 ? static_cast<float>(dt) : 1.0f / 60.0f;  // ImGui requires a positive step
        for (const WindowEvent& event : window_.events()) {
            if (mouse_captured_ && std::holds_alternative<MouseMoveEvent>(event)) {
                continue;
            }
            input_.feed(io, event);
        }
        window_.set_cursor(to_cursor_shape(ImGui::GetMouseCursor()));
    }

    void ImGuiPlatform::set_mouse_captured(bool captured) {
        mouse_captured_ = captured;
        window_.set_cursor_captured(captured);
    }
}  // namespace ge::editor
