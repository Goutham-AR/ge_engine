#include <cmath>
#include <exception>
#include <format>

#include "gengine/core/frame_stats.hh"
#include "gengine/core/log.hh"
#include "gengine/platform/input.hh"
#include "gengine/renderer/opengl/gl_api.hh"
#include "gengine/runtime/application.hh"

namespace {
    constexpr ge::gl::Color kInitialColor{0.1f, 0.1f, 0.15f, 1.0f};
    constexpr float kChannelSpeed = 0.5f;  // colour units per second while a key is held

    class Milestone1Demo : public ge::Application {
    public:
        Milestone1Demo() : ge::Application(make_config()) {}

    protected:
        void on_init() override {
            ge::Log::info("Hold R / G / B to raise a colour channel, Space to reset, Esc to quit");
        }

        void on_fixed_update(double /*dt*/) override { ++fixed_ticks_; }

        void on_update(double dt) override {
            const auto& input = window().input();

            if (input.was_pressed(ge::Key::Escape)) {
                quit();
            }
            if (input.was_pressed(ge::Key::Space)) {
                color_ = kInitialColor;
            }

            const auto step = kChannelSpeed * static_cast<float>(dt);
            if (input.is_down(ge::Key::R)) color_.r = std::fmod(color_.r + step, 1.0f);
            if (input.is_down(ge::Key::G)) color_.g = std::fmod(color_.g + step, 1.0f);
            if (input.is_down(ge::Key::B)) color_.b = std::fmod(color_.b + step, 1.0f);

            if (stats_.tick(dt)) {
                window().set_title(std::format("g_engine - Milestone 1 | {:.0f} FPS | {:.2f} ms | {} fixed ticks",
                                               stats_.fps(), stats_.frame_ms(), fixed_ticks_));
            }
        }

        void on_render() override { ge::gl::clear(color_); }

    private:
        static ge::ApplicationConfig make_config() {
            ge::ApplicationConfig config;
            config.window.title = "g_engine - Milestone 1";
            return config;
        }

        ge::gl::Color color_ = kInitialColor;
        ge::FrameStats stats_;
        long fixed_ticks_ = 0;
    };
}  // namespace

int main() {
    try {
        Milestone1Demo demo;
        return demo.run();
    } catch (const std::exception& error) {
        ge::Log::error("Fatal: {}", error.what());
        return 1;
    }
}
