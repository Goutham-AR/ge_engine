#include "gengine/platform/window.hh"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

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
    namespace detail {
        void release_metal_layer(void* layer);  // window_metal.mm
    }  // namespace detail

    namespace {
        // GLFW must be initialised once and terminated after the last window is gone.
        int g_window_count = 0;

        void glfw_error_callback(int code, const char* description) {
            Log::error("GLFW error {}: {}", code, description);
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

        // Callbacks are plain C function pointers, so we reach the Window through GLFW's user pointer.
        // Captureless lambdas inside a member function may touch private members.
        glfwSetWindowUserPointer(handle, window.get());

        glfwSetKeyCallback(handle, [](GLFWwindow* w, int key, int, int action, int) {
            auto* self = static_cast<Window*>(glfwGetWindowUserPointer(w));
            if (action == GLFW_REPEAT) return;  // we track held state ourselves
            self->input_.set_key(static_cast<Key>(key), action == GLFW_PRESS);
        });

        glfwSetMouseButtonCallback(handle, [](GLFWwindow* w, int button, int action, int) {
            auto* self = static_cast<Window*>(glfwGetWindowUserPointer(w));
            self->input_.set_mouse_button(static_cast<MouseButton>(button), action == GLFW_PRESS);
        });

        glfwSetCursorPosCallback(handle, [](GLFWwindow* w, double x, double y) {
            auto* self = static_cast<Window*>(glfwGetWindowUserPointer(w));
            self->input_.set_mouse_position(x, y);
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

    void Window::set_title(const std::string& title) { glfwSetWindowTitle(handle_, title.c_str()); }

    FramebufferSize Window::framebuffer_size() const {
        int width = 0;
        int height = 0;
        glfwGetFramebufferSize(handle_, &width, &height);
        return {width, height};
    }
}  // namespace ge
