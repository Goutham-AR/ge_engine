#include "gengine/runtime/application.hh"

#include <stdexcept>

#include "gengine/core/timer.hh"
#include "gengine/renderer/opengl/gl_api.hh"

namespace ge {
    Application::Application(const ApplicationConfig& config) : window_(config.window), stepper_(config.fixed_step) {
        if (!gl::init(Window::gl_proc_loader())) {
            throw std::runtime_error("Failed to initialise OpenGL");
        }

        const auto size = window_.framebuffer_size();
        gl::set_viewport(0, 0, size.width, size.height);
        window_.set_resize_callback([](i32 width, i32 height) { gl::set_viewport(0, 0, width, height); });
    }

    Application::~Application() = default;

    int Application::run() {
        on_init();

        // Started after on_init() so loading time is not counted as the first frame's dt.
        Timer frame_timer;
        while (!window_.should_close()) {
            const double dt = frame_timer.lap();

            window_.poll_events();

            const int steps = stepper_.advance(dt);
            for (int i = 0; i < steps; ++i) {
                on_fixed_update(stepper_.step());
            }

            on_update(dt);
            on_render();
            window_.swap_buffers();
        }

        on_shutdown();
        return 0;
    }

    void Application::quit() { window_.request_close(); }
}  // namespace ge
