#pragma once

#include "gengine/core/fixed_stepper.hh"
#include "gengine/platform/window.hh"

namespace ge {
    struct ApplicationConfig {
        WindowConfig window;
        double fixed_step = 1.0 / 60.0;
    };

    // Owns the window, the OpenGL context and the main loop. A game subclasses it and overrides hooks.
    class Application {
    public:
        // Throws std::runtime_error if the window or OpenGL cannot be initialised.
        explicit Application(const ApplicationConfig& config = {});
        virtual ~Application();

        Application(const Application&) = delete;
        Application& operator=(const Application&) = delete;
        Application(Application&&) = delete;
        Application& operator=(Application&&) = delete;

        // Runs until quit() or the window is closed. Returns the process exit code.
        int run();
        void quit();

    protected:
        virtual void on_init() {}
        virtual void on_fixed_update(double /*dt*/) {}  // constant dt: simulation, physics
        virtual void on_update(double /*dt*/) {}        // variable dt: input, UI, camera
        virtual void on_render() {}
        virtual void on_shutdown() {}

        Window& window() { return window_; }

    private:
        Window window_;
        FixedStepper stepper_;
    };
}  // namespace ge
