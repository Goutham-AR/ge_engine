#pragma once

#include <functional>
#include <memory>
#include <string>
#include <utility>

#include "gengine/core/error.hh"
#include "gengine/core/types.hh"
#include "gengine/platform/input.hh"

// Forward declaration: the GLFW header is only included inside engine/platform/src/.
struct GLFWwindow;

namespace ge {
    struct WindowConfig {
        std::string title = "g_engine";
        i32 width = 1280;
        i32 height = 720;
        bool vsync = true;  // Unused until the Vulkan swapchain lands in M3.
    };

    // Opaque OS surface handle a graphics backend can build its swapchain on. On macOS this is a CAMetalLayer*.
    struct NativeSurface {
        void* metal_layer = nullptr;
    };

    struct FramebufferSize {
        i32 width;
        i32 height;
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

        // Clears last frame's input edges, then pumps OS events (updating input() and firing callbacks).
        void poll_events();

        void set_title(const std::string& title);

        // In pixels (differs from the window size on Retina displays).
        [[nodiscard]] FramebufferSize framebuffer_size() const;

        [[nodiscard]] const InputState& input() const { return input_; }

        // Attaches a CAMetalLayer to the window's content view on first call and returns it (same layer on later
        // calls). Graphics backends build their swapchain surface on it. PlatformError if the OS refuses.
        Result<NativeSurface> native_surface();

        // Only ONE callback can be registered. This limitation is on purpose; see Milestone 5 (events).
        void set_resize_callback(ResizeCallback callback) { resize_callback_ = std::move(callback); }

    private:
        Window() = default;

        GLFWwindow* handle_ = nullptr;
        void* metal_layer_ = nullptr;  // Retained CAMetalLayer*, released in the destructor.
        InputState input_;
        ResizeCallback resize_callback_;
    };
}  // namespace ge
