#include "gengine/platform/window.hh"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include "gengine/core/log.hh"

namespace ge {
    namespace detail {
        void release_metal_layer(void* layer);  // window_metal.mm
    }  // namespace detail

    namespace {
        // GLFW must be initialised once and terminated after the last window is gone.
        int g_window_count = 0;

        void glfw_error_callback(int code, const char* description) {
            if (code == GLFW_FORMAT_UNAVAILABLE) {
                return;  // pasting while the clipboard holds no text is not an error
            }
            Log::error("GLFW error {}: {}", code, description);
        }

        int glfw_cursor_shape(CursorShape shape) {
            switch (shape) {
                case CursorShape::Arrow:
                    return GLFW_ARROW_CURSOR;
                case CursorShape::TextInput:
                    return GLFW_IBEAM_CURSOR;
                case CursorShape::ResizeAll:
                    return GLFW_RESIZE_ALL_CURSOR;
                case CursorShape::ResizeNS:
                    return GLFW_RESIZE_NS_CURSOR;
                case CursorShape::ResizeEW:
                    return GLFW_RESIZE_EW_CURSOR;
                case CursorShape::ResizeNESW:
                    return GLFW_RESIZE_NESW_CURSOR;
                case CursorShape::ResizeNWSE:
                    return GLFW_RESIZE_NWSE_CURSOR;
                case CursorShape::Hand:
                    return GLFW_POINTING_HAND_CURSOR;
                case CursorShape::NotAllowed:
                    return GLFW_NOT_ALLOWED_CURSOR;
            }
            return GLFW_ARROW_CURSOR;
        }
    }  // namespace

    Result<std::unique_ptr<Window>> Window::create(const WindowConfig& config) {
        if (config.width <= 0 || config.height <= 0) {
            return make_error(ErrorCode::InvalidArgument, "Window size must be positive, got {}x{}", config.width,
                              config.height);
        }

        if (g_window_count == 0) {
            glfwSetErrorCallback(glfw_error_callback);
            if (glfwInit() != GLFW_TRUE) {
                return make_error(ErrorCode::PlatformError, "Failed to initialise GLFW");
            }
        }

        // No client API: the window owns no graphics context. Vulkan attaches its own surface (M3).
        glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
        glfwWindowHint(GLFW_VISIBLE, config.visible ? GLFW_TRUE : GLFW_FALSE);

        GLFWwindow* handle = glfwCreateWindow(config.width, config.height, config.title.c_str(), nullptr, nullptr);
        if (handle == nullptr) {
            const char* description = nullptr;
            glfwGetError(&description);
            if (g_window_count == 0) {
                glfwTerminate();
            }
            return make_error(ErrorCode::PlatformError, "Failed to create window: {}",
                              description != nullptr ? description : "unknown GLFW error");
        }
        ++g_window_count;

        // The constructor is private, so make_unique cannot be used.
        std::unique_ptr<Window> window(new Window());
        window->handle_ = handle;
        double initial_x = 0.0;
        double initial_y = 0.0;
        glfwGetCursorPos(handle, &initial_x, &initial_y);
        window->input_.set_mouse_position(initial_x, initial_y);

        // Callbacks are plain C function pointers, so we reach the Window through GLFW's user pointer.
        // Captureless lambdas inside a member function may touch private members.
        glfwSetWindowUserPointer(handle, window.get());

        glfwSetKeyCallback(handle, [](GLFWwindow* w, int key, int, int action, int) {
            auto* self = static_cast<Window*>(glfwGetWindowUserPointer(w));
            if (action == GLFW_REPEAT) return;  // we track held state ourselves
            self->pending_events_.emplace_back(KeyEvent{.key = static_cast<Key>(key), .down = action == GLFW_PRESS});
        });

        glfwSetCharCallback(handle, [](GLFWwindow* w, unsigned int codepoint) {
            auto* self = static_cast<Window*>(glfwGetWindowUserPointer(w));
            self->pending_events_.emplace_back(TextEvent{.codepoint = codepoint});
        });

        glfwSetMouseButtonCallback(handle, [](GLFWwindow* w, int button, int action, int) {
            auto* self = static_cast<Window*>(glfwGetWindowUserPointer(w));
            self->pending_events_.emplace_back(
                MouseButtonEvent{.button = static_cast<MouseButton>(button), .down = action == GLFW_PRESS});
        });

        glfwSetCursorPosCallback(handle, [](GLFWwindow* w, double x, double y) {
            auto* self = static_cast<Window*>(glfwGetWindowUserPointer(w));
            self->pending_events_.emplace_back(MouseMoveEvent{.x = x, .y = y});
        });

        glfwSetScrollCallback(handle, [](GLFWwindow* w, double x, double y) {
            auto* self = static_cast<Window*>(glfwGetWindowUserPointer(w));
            self->pending_events_.emplace_back(ScrollEvent{.x = x, .y = y});
        });

        glfwSetWindowFocusCallback(handle, [](GLFWwindow* w, int focused) {
            auto* self = static_cast<Window*>(glfwGetWindowUserPointer(w));
            self->pending_events_.emplace_back(FocusEvent{.focused = focused == GLFW_TRUE});
        });

        glfwSetFramebufferSizeCallback(handle, [](GLFWwindow* w, int width, int height) {
            auto* self = static_cast<Window*>(glfwGetWindowUserPointer(w));
            if (self->resize_callback_) {
                self->resize_callback_(width, height);
            }
        });

        return window;
    }

    Window::~Window() {
        detail::release_metal_layer(metal_layer_);
        if (handle_ != nullptr) {
            for (GLFWcursor* cursor : cursors_) {
                glfwDestroyCursor(cursor);
            }
            glfwDestroyWindow(handle_);
            --g_window_count;
            if (g_window_count == 0) {
                glfwTerminate();
            }
        }
    }

    bool Window::should_close() const { return glfwWindowShouldClose(handle_) == GLFW_TRUE; }

    void Window::request_close() { glfwSetWindowShouldClose(handle_, GLFW_TRUE); }

    void Window::cancel_close() { glfwSetWindowShouldClose(handle_, GLFW_FALSE); }

    void Window::poll_events() {
        glfwPollEvents();
        events_.clear();
        std::swap(events_, pending_events_);
        input_.begin_frame();
        for (const WindowEvent& event : events_) {
            input_.apply(event);
        }
    }

    void Window::set_title(const std::string& title) { glfwSetWindowTitle(handle_, title.c_str()); }

    FramebufferSize Window::framebuffer_size() const {
        int width = 0;
        int height = 0;
        glfwGetFramebufferSize(handle_, &width, &height);
        return {width, height};
    }

    WindowSize Window::window_size() const {
        int width = 0;
        int height = 0;
        glfwGetWindowSize(handle_, &width, &height);
        return {width, height};
    }

    void Window::set_cursor(CursorShape shape) {
        if (shape == cursor_shape_) {
            return;
        }
        cursor_shape_ = shape;
        GLFWcursor*& cursor = cursors_.at(static_cast<std::size_t>(shape));
        if (cursor == nullptr) {
            cursor = glfwCreateStandardCursor(glfw_cursor_shape(shape));
        }
        glfwSetCursor(handle_, cursor);  // null (the OS lacks this shape) shows the arrow
    }

    void Window::set_cursor_captured(bool captured) {
        glfwSetInputMode(handle_, GLFW_CURSOR, captured ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
        // Switching between virtual and window coordinates can move the cursor without a motion event.
        double x = 0.0;
        double y = 0.0;
        glfwGetCursorPos(handle_, &x, &y);
        input_.set_mouse_position(x, y);
    }

    std::string Window::clipboard_text() const {
        const char* text = glfwGetClipboardString(handle_);
        return text != nullptr ? text : "";
    }

    void Window::set_clipboard_text(const std::string& text) { glfwSetClipboardString(handle_, text.c_str()); }
}  // namespace ge
