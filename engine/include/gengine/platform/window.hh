#pragma once

#include <functional>
#include <string>
#include <utility>

#include "gengine/core/types.hh"
#include "gengine/platform/input.hh"

// Forward declaration: the GLFW header is only included inside src/platform/.
struct GLFWwindow;

namespace ge {
    // Function used to look up OpenGL entry points by name (matches glfwGetProcAddress / glad's loader).
    using ProcAddress = void (*)();
    using ProcLoader = ProcAddress (*)(const char* name);

    struct WindowConfig {
        std::string title = "g_engine";
        i32 width = 1280;
        i32 height = 720;
        bool vsync = true;
    };

    struct FramebufferSize {
        i32 width;
        i32 height;
    };

    // Owns an OS window with an OpenGL 4.1 core context made current on the calling thread.
    class Window {
    public:
        using ResizeCallback = std::function<void(i32 width, i32 height)>;

        // Throws std::runtime_error if GLFW or the window cannot be created.
        explicit Window(const WindowConfig& config);
        ~Window();

        Window(const Window&) = delete;
        Window& operator=(const Window&) = delete;
        Window(Window&&) = delete;
        Window& operator=(Window&&) = delete;

        bool should_close() const;
        void request_close();

        // Clears last frame's input edges, then pumps OS events (updating input() and firing callbacks).
        void poll_events();
        void swap_buffers();

        void set_title(const std::string& title);

        // In pixels (differs from the window size on Retina displays).
        FramebufferSize framebuffer_size() const;

        const InputState& input() const { return input_; }

        // Only ONE callback can be registered. This limitation is on purpose; see Milestone 5 (events).
        void set_resize_callback(ResizeCallback callback) { resize_callback_ = std::move(callback); }

        static ProcLoader gl_proc_loader();

    private:
        GLFWwindow* handle_ = nullptr;
        InputState input_;
        ResizeCallback resize_callback_;
    };
}  // namespace ge
