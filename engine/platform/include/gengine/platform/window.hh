#pragma once

#include <array>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "gengine/core/error.hh"
#include "gengine/core/types.hh"
#include "gengine/platform/input.hh"
#include "gengine/platform/native_surface.hh"
#include "gengine/platform/window_event.hh"

// Forward declaration: the GLFW header is only included inside engine/platform/src/.
struct GLFWwindow;
struct GLFWcursor;

namespace ge {
    struct WindowConfig {
        std::string title = "g_engine";
        i32 width = 1280;
        i32 height = 720;
        bool vsync = true;  // Unused until the Vulkan swapchain lands in M3.
        bool visible = true;
    };

    struct FramebufferSize {
        i32 width;
        i32 height;
    };

    struct WindowSize {
        i32 width;
        i32 height;
    };

    enum class CursorShape : u8 {
        Arrow,
        TextInput,
        ResizeAll,
        ResizeNS,
        ResizeEW,
        ResizeNESW,
        ResizeNWSE,
        Hand,
        NotAllowed
    };

    // Owns an OS window with no graphics context attached (graphics APIs create their own surface).
    class Window {
    public:
        using ResizeCallback = std::function<void(i32 width, i32 height)>;

        // Validates the config before touching GLFW. InvalidArgument for a bad size, PlatformError if
        // GLFW or the window cannot be created.
        static Result<std::unique_ptr<Window>> create(const WindowConfig& config);
        ~Window();

        Window(const Window&) = delete;
        Window& operator=(const Window&) = delete;
        Window(Window&&) = delete;
        Window& operator=(Window&&) = delete;

        [[nodiscard]] bool should_close() const;
        void request_close();
        void cancel_close();  // withdraws a close request made by the user or by request_close()

        // Pumps OS events (firing callbacks), then updates events() and input() for this frame.
        void poll_events();

        // Everything that happened since the previous poll_events(), oldest first. Valid until the next one.
        [[nodiscard]] std::span<const WindowEvent> events() const { return events_; }

        void set_title(const std::string& title);

        // In pixels (differs from the window size on Retina displays).
        [[nodiscard]] FramebufferSize framebuffer_size() const;
        // In points, the unit of mouse positions.
        [[nodiscard]] WindowSize window_size() const;

        void set_cursor(CursorShape shape);
        // Hides the cursor and lets it move without bounds, for camera look. Releasing it restores its position.
        void set_cursor_captured(bool captured);

        // Empty if the clipboard holds no text.
        [[nodiscard]] std::string clipboard_text() const;
        void set_clipboard_text(const std::string& text);

        [[nodiscard]] const InputState& input() const { return input_; }

        // Attaches a CAMetalLayer to the window's content view on first call and returns it (same layer on later
        // calls). Graphics backends build their swapchain surface on it. PlatformError if the OS refuses.
        Result<NativeSurface> native_surface();

        // Only ONE callback can be registered. This limitation is on purpose; see Milestone 5 (events).
        void set_resize_callback(ResizeCallback callback) { resize_callback_ = std::move(callback); }

    private:
        Window() = default;

        GLFWwindow* handle_ = nullptr;
        void* metal_layer_ = nullptr;              // Retained CAMetalLayer*, released in the destructor.
        std::vector<WindowEvent> pending_events_;  // Filled by GLFW callbacks, which can also fire between polls.
        std::vector<WindowEvent> events_;
        InputState input_;
        std::array<GLFWcursor*, 9> cursors_{};  // Indexed by CursorShape, created on first use.
        CursorShape cursor_shape_ = CursorShape::Arrow;
        ResizeCallback resize_callback_;
    };
}  // namespace ge
