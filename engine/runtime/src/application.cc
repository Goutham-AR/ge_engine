#include "gengine/runtime/application.hh"

#include <utility>

#include "gengine/core/assert.hh"
#include "gengine/core/log.hh"
#include "gengine/core/profile.hh"
#include "gengine/core/timer.hh"

namespace ge {
    Application::Application(ApplicationConfig config) : config_(std::move(config)), stepper_(config_.fixed_step) {}

    Application::~Application() = default;

    Window& Application::window() {
        GE_ASSERT(window_ != nullptr, "Application::window() is only valid during run()");
        return *window_;
    }

    int Application::run() {
        auto created = Window::create(config_.window);
        if (!created) {
            Log::error("Window creation failed ({}): {}", to_string(created.error().code), created.error().message);
            return 1;
        }
        window_ = std::move(*created);

        if (auto init = on_init(); !init) {
            Log::error("Initialisation failed ({}): {}", to_string(init.error().code), init.error().message);
            window_.reset();
            return 1;
        }

        // Started after on_init() so loading time is not counted as the first frame's dt.
        Timer frame_timer;
        while (true) {
            if (window_->should_close()) {
                if (on_close_requested()) {
                    break;
                }
                window_->cancel_close();
            }

            const double dt = frame_timer.lap();

            GE_PROFILE_FRAME();

            {
                GE_PROFILE_ZONE("poll_events");
                window_->poll_events();
            }

            {
                GE_PROFILE_ZONE("fixed_update");
                const int steps = stepper_.advance(dt);
                for (int i = 0; i < steps; ++i) {
                    on_fixed_update(stepper_.step());
                }
            }

            {
                GE_PROFILE_ZONE("update");
                on_update(dt);
            }

            {
                GE_PROFILE_ZONE("render");
                on_render();
            }
        }

        on_shutdown();
        window_.reset();
        return 0;
    }

    void Application::quit() {
        if (window_ != nullptr) {
            window_->request_close();
        }
    }
}  // namespace ge
