#include <format>

#include "gengine/core/error.hh"
#include "gengine/core/frame_stats.hh"
#include "gengine/core/log.hh"
#include "gengine/platform/input.hh"
#include "gengine/runtime/application.hh"

namespace {
    class HelloRuntime : public ge::Application {
    public:
        HelloRuntime() : ge::Application(make_config()) {}

    protected:
        ge::Result<void> on_init() override {
            ge::Log::info("Press Esc to quit");
            return {};
        }

        void on_fixed_update(double /*dt*/) override { ++fixed_ticks_; }

        void on_update(double dt) override {
            if (window().input().was_pressed(ge::Key::Escape)) {
                quit();
            }

            if (stats_.tick(dt)) {
                window().set_title(std::format("hello_runtime | {:.0f} FPS | {:.2f} ms | {} fixed ticks", stats_.fps(),
                                               stats_.frame_ms(), fixed_ticks_));
            }
        }

    private:
        static ge::ApplicationConfig make_config() {
            ge::ApplicationConfig config;
            config.window.title = "hello_runtime";
            return config;
        }

        ge::FrameStats stats_;
        long fixed_ticks_ = 0;
    };
}  // namespace

int main() {
    HelloRuntime app;
    return app.run();
}
