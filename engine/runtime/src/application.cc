#include "gengine/runtime/application.hh"

#include "gengine/core/timer.hh"

namespace ge {
    Application::Application(const ApplicationConfig& config) : window_(config.window), stepper_(config.fixed_step) {}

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
        }

        on_shutdown();
        return 0;
    }

    void Application::quit() { window_.request_close(); }
}  // namespace ge
