#pragma once

#include <memory>

#include "gengine/core/error.hh"
#include "gengine/core/fixed_stepper.hh"
#include "gengine/platform/window.hh"

namespace ge {
    struct ApplicationConfig {
        WindowConfig window;
        double fixed_step = 1.0 / 60.0;
    };

    // Owns the window and the main loop. A game subclasses it and overrides hooks.
    class Application {
    public:
        // Stores the config only; the window is created by run().
        explicit Application(ApplicationConfig config = {});
        virtual ~Application();

        Application(const Application&) = delete;
        Application& operator=(const Application&) = delete;
        Application(Application&&) = delete;
        Application& operator=(Application&&) = delete;

        // Creates the window, calls on_init(), then loops until quit() or the window is closed
        // (on_close_requested() can refuse either).
        // Returns the process exit code (1 if the window or on_init() fails, without calling on_shutdown()).
        int run();
        void quit();

    protected:
        virtual Result<void> on_init() { return {}; }
        virtual void on_fixed_update(double /*dt*/) {}  // constant dt: simulation, physics
        virtual void on_update(double /*dt*/) {}        // variable dt: input, UI, camera
        virtual void on_render() {}
        // The user closed the window or quit() was called. Return false to keep running.
        virtual bool on_close_requested() { return true; }
        virtual void on_shutdown() {}

        // Only valid during run().
        Window& window();

    private:
        ApplicationConfig config_;
        std::unique_ptr<Window> window_;
        FixedStepper stepper_;
    };
}  // namespace ge
