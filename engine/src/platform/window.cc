#include "gengine/platform/window.hh"

#include <GLFW/glfw3.h>

#include <stdexcept>

#include "gengine/core/log.hh"

// Our Key enum copies GLFW's numbering. Prove it at compile time instead of trusting it.
static_assert(static_cast<int>(ge::Key::Space) == GLFW_KEY_SPACE);
static_assert(static_cast<int>(ge::Key::A) == GLFW_KEY_A);
static_assert(static_cast<int>(ge::Key::B) == GLFW_KEY_B);
static_assert(static_cast<int>(ge::Key::D) == GLFW_KEY_D);
static_assert(static_cast<int>(ge::Key::E) == GLFW_KEY_E);
static_assert(static_cast<int>(ge::Key::G) == GLFW_KEY_G);
static_assert(static_cast<int>(ge::Key::Q) == GLFW_KEY_Q);
static_assert(static_cast<int>(ge::Key::R) == GLFW_KEY_R);
static_assert(static_cast<int>(ge::Key::S) == GLFW_KEY_S);
static_assert(static_cast<int>(ge::Key::W) == GLFW_KEY_W);
static_assert(static_cast<int>(ge::Key::Escape) == GLFW_KEY_ESCAPE);
static_assert(static_cast<int>(ge::Key::Right) == GLFW_KEY_RIGHT);
static_assert(static_cast<int>(ge::Key::Left) == GLFW_KEY_LEFT);
static_assert(static_cast<int>(ge::Key::Down) == GLFW_KEY_DOWN);
static_assert(static_cast<int>(ge::Key::Up) == GLFW_KEY_UP);
static_assert(static_cast<int>(ge::MouseButton::Left) == GLFW_MOUSE_BUTTON_LEFT);
static_assert(static_cast<int>(ge::MouseButton::Right) == GLFW_MOUSE_BUTTON_RIGHT);
static_assert(static_cast<int>(ge::MouseButton::Middle) == GLFW_MOUSE_BUTTON_MIDDLE);

namespace ge {
    namespace {
        // GLFW must be initialised once and terminated after the last window is gone.
        int g_window_count = 0;

        void glfw_error_callback(int code, const char* description) {
            Log::error("GLFW error {}: {}", code, description);
        }
    }  // namespace

    Window::Window(const WindowConfig& config) {
        if (g_window_count == 0) {
            glfwSetErrorCallback(glfw_error_callback);
            if (glfwInit() != GLFW_TRUE) {
                throw std::runtime_error("Failed to initialise GLFW");
            }
        }

        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 1);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
        glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);  // mandatory on macOS

        handle_ = glfwCreateWindow(config.width, config.height, config.title.c_str(), nullptr, nullptr);
        if (handle_ == nullptr) {
            if (g_window_count == 0) {
                glfwTerminate();
            }
            throw std::runtime_error("Failed to create window / OpenGL 4.1 core context");
        }
        ++g_window_count;

        glfwMakeContextCurrent(handle_);
        glfwSwapInterval(config.vsync ? 1 : 0);

        // Callbacks are plain C function pointers, so we reach `this` through GLFW's user pointer.
        // Captureless lambdas inside a member function may touch private members.
        glfwSetWindowUserPointer(handle_, this);

        glfwSetKeyCallback(handle_, [](GLFWwindow* w, int key, int, int action, int) {
            auto* self = static_cast<Window*>(glfwGetWindowUserPointer(w));
            if (action == GLFW_REPEAT) return;  // we track held state ourselves
            self->input_.set_key(static_cast<Key>(key), action == GLFW_PRESS);
        });

        glfwSetMouseButtonCallback(handle_, [](GLFWwindow* w, int button, int action, int) {
            auto* self = static_cast<Window*>(glfwGetWindowUserPointer(w));
            self->input_.set_mouse_button(static_cast<MouseButton>(button), action == GLFW_PRESS);
        });

        glfwSetCursorPosCallback(handle_, [](GLFWwindow* w, double x, double y) {
            auto* self = static_cast<Window*>(glfwGetWindowUserPointer(w));
            self->input_.set_mouse_position(x, y);
        });

        glfwSetFramebufferSizeCallback(handle_, [](GLFWwindow* w, int width, int height) {
            auto* self = static_cast<Window*>(glfwGetWindowUserPointer(w));
            if (self->resize_callback_) {
                self->resize_callback_(width, height);
            }
        });
    }

    Window::~Window() {
        if (handle_ != nullptr) {
            glfwDestroyWindow(handle_);
            --g_window_count;
            if (g_window_count == 0) {
                glfwTerminate();
            }
        }
    }

    bool Window::should_close() const { return glfwWindowShouldClose(handle_) == GLFW_TRUE; }

    void Window::request_close() { glfwSetWindowShouldClose(handle_, GLFW_TRUE); }

    void Window::poll_events() {
        input_.begin_frame();
        glfwPollEvents();
    }

    void Window::swap_buffers() { glfwSwapBuffers(handle_); }

    void Window::set_title(const std::string& title) { glfwSetWindowTitle(handle_, title.c_str()); }

    FramebufferSize Window::framebuffer_size() const {
        int width = 0;
        int height = 0;
        glfwGetFramebufferSize(handle_, &width, &height);
        return {width, height};
    }

    ProcLoader Window::gl_proc_loader() { return glfwGetProcAddress; }
}  // namespace ge
