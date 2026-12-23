// M3 sandbox: clears the swapchain to a colour that cycles with time. Exits 1 if Vulkan validation reported errors.

#include <cmath>
#include <memory>

#include "gengine/core/error.hh"
#include "gengine/core/log.hh"
#include "gengine/platform/input.hh"
#include "gengine/rhi/device.hh"
#include "gengine/rhi_vulkan/vulkan_device.hh"
#include "gengine/runtime/application.hh"

namespace {
    class HelloClear : public ge::Application {
    public:
        HelloClear() : ge::Application(make_config()) {}

        [[nodiscard]] ge::u32 validation_errors() const { return validation_errors_; }

    protected:
        ge::Result<void> on_init() override {
            auto surface = window().native_surface();
            if (!surface) {
                return std::unexpected(surface.error());
            }
            const auto size = window().framebuffer_size();
            auto device = ge::rhi::vulkan::create_device({.surface = *surface,
                                                          .width = static_cast<ge::u32>(size.width),
                                                          .height = static_cast<ge::u32>(size.height)});
            if (!device) {
                return std::unexpected(device.error());
            }
            device_ = std::move(*device);
            ge::Log::info("Resize, minimize and restore the window; press Esc to quit");
            return {};
        }

        void on_update(double dt) override {
            time_ += dt;
            if (window().input().was_pressed(ge::Key::Escape)) {
                quit();
            }
        }

        void on_render() override {
            const auto size = window().framebuffer_size();
            auto frame = device_->begin_frame(static_cast<ge::u32>(size.width), static_cast<ge::u32>(size.height));
            if (!frame) {
                ge::Log::error("begin_frame: {}", frame.error().message);
                quit();
                return;
            }
            if (!frame->has_value()) {
                return;  // minimized
            }
            const ge::rhi::Frame& f = **frame;
            const auto t = static_cast<float>(time_);
            const ge::Vec4 colour{0.5f + 0.5f * std::sin(t), 0.5f + 0.5f * std::sin(t + 2.094f),
                                  0.5f + 0.5f * std::sin(t + 4.189f), 1.0f};

            f.cmd->texture_barrier(f.backbuffer, ge::rhi::TextureState::Undefined,
                                   ge::rhi::TextureState::ColorAttachment);
            f.cmd->begin_rendering(
                {.color = {.texture = f.backbuffer, .clear = colour}, .width = f.width, .height = f.height});
            f.cmd->end_rendering();
            f.cmd->texture_barrier(f.backbuffer, ge::rhi::TextureState::ColorAttachment,
                                   ge::rhi::TextureState::Present);
            if (auto ended = device_->end_frame(); !ended) {
                ge::Log::error("end_frame: {}", ended.error().message);
                quit();
            }
        }

        void on_shutdown() override {
            if (!device_) {
                return;
            }
            device_->wait_idle();
            validation_errors_ = device_->validation_error_count();
            ge::Log::info("{} validation errors", validation_errors_);
            device_.reset();
        }

    private:
        static ge::ApplicationConfig make_config() {
            ge::ApplicationConfig config;
            config.window.title = "hello_clear";
            return config;
        }

        std::unique_ptr<ge::rhi::Device> device_;
        double time_ = 0.0;
        ge::u32 validation_errors_ = 0;
    };
}  // namespace

int main() {
    HelloClear app;
    const int code = app.run();
    if (code != 0) {
        return code;
    }
    return app.validation_errors() > 0 ? 1 : 0;
}
