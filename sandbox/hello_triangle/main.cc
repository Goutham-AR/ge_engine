// M3 sandbox: draws one triangle whose vertices are pulled from a bindless storage buffer.
// Exits 1 if Vulkan validation reported errors.

#include <array>
#include <memory>
#include <span>

#include "gengine/core/error.hh"
#include "gengine/core/log.hh"
#include "gengine/platform/input.hh"
#include "gengine/rhi/device.hh"
#include "gengine/rhi_vulkan/vulkan_device.hh"
#include "gengine/runtime/application.hh"

namespace {
    struct Vertex {
        ge::Vec4 position;  // clip space
        ge::Vec4 color;
    };

    class HelloTriangle : public ge::Application {
    public:
        HelloTriangle() : ge::Application(make_config()) {}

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

            // Vulkan clip space: y points down, so the apex at y = -0.6 is at the top of the window.
            const std::array<Vertex, 3> vertices{{{{0.0f, -0.6f, 0.0f, 1.0f}, {1.0f, 0.2f, 0.2f, 1.0f}},
                                                  {{0.6f, 0.6f, 0.0f, 1.0f}, {0.2f, 1.0f, 0.2f, 1.0f}},
                                                  {{-0.6f, 0.6f, 0.0f, 1.0f}, {0.2f, 0.2f, 1.0f, 1.0f}}}};
            auto buffer = device_->create_buffer({.size = sizeof(vertices), .debug_name = "triangle vertices"});
            if (!buffer) {
                return std::unexpected(buffer.error());
            }
            vertex_buffer_ = *buffer;
            if (auto uploaded = device_->upload_buffer(vertex_buffer_, std::as_bytes(std::span{vertices})); !uploaded) {
                return std::unexpected(uploaded.error());
            }
            ge::Log::info("Resize the window; press Esc to quit");
            return {};
        }

        void on_update(double) override {
            if (window().input().was_pressed(ge::Key::Escape)) {
                quit();
            }
        }

        void on_render() override {
            const auto size = window().framebuffer_size();
            auto frame = device_->begin_frame(static_cast<ge::u32>(size.width), static_cast<ge::u32>(size.height));
            if (!frame) {
                fail("begin_frame", frame.error());
                return;
            }
            if (!frame->has_value()) {
                return;  // minimized
            }
            const ge::rhi::Frame& f = **frame;
            // The pipeline needs the swapchain format, which is only known once a frame exists.
            if (auto ready = ensure_pipeline(f.backbuffer_format); !ready) {
                fail("create_graphics_pipeline", ready.error());
                return;
            }

            const ge::u32 vertex_buffer = device_->bindless_index(vertex_buffer_);
            f.cmd->texture_barrier(f.backbuffer, ge::rhi::TextureState::Undefined,
                                   ge::rhi::TextureState::ColorAttachment);
            f.cmd->begin_rendering({.color = {.texture = f.backbuffer, .clear = {0.05f, 0.05f, 0.08f, 1.0f}},
                                    .width = f.width,
                                    .height = f.height});
            f.cmd->bind_pipeline(pipeline_);
            f.cmd->push_constants(std::as_bytes(std::span{&vertex_buffer, 1}));
            f.cmd->draw(3);
            f.cmd->end_rendering();
            f.cmd->texture_barrier(f.backbuffer, ge::rhi::TextureState::ColorAttachment,
                                   ge::rhi::TextureState::Present);
            if (auto ended = device_->end_frame(); !ended) {
                fail("end_frame", ended.error());
            }
        }

        void on_shutdown() override {
            if (!device_) {
                return;
            }
            device_->wait_idle();
            device_->destroy(pipeline_);
            device_->destroy(vertex_buffer_);
            device_->wait_idle();
            validation_errors_ = device_->validation_error_count();
            ge::Log::info("{} validation errors", validation_errors_);
            device_.reset();
        }

    private:
        static ge::ApplicationConfig make_config() {
            ge::ApplicationConfig config;
            config.window.title = "hello_triangle";
            return config;
        }

        ge::Result<void> ensure_pipeline(ge::rhi::Format format) {
            if (pipeline_format_ == format) {
                return {};
            }
            device_->destroy(pipeline_);  // deferred; a no-op for the initial null handle
            auto pipeline = device_->create_graphics_pipeline({.vertex_spirv = shader_dir_ / "triangle.vert.spv",
                                                               .fragment_spirv = shader_dir_ / "triangle.frag.spv",
                                                               .color_format = format,
                                                               .cull = ge::rhi::CullMode::None,
                                                               .debug_name = "triangle"});
            if (!pipeline) {
                return std::unexpected(pipeline.error());
            }
            pipeline_ = *pipeline;
            pipeline_format_ = format;
            return {};
        }

        void fail(const char* what, const ge::Error& error) {
            ge::Log::error("{}: {}", what, error.message);
            quit();
        }

        std::filesystem::path shader_dir_{GE_SHADER_DIR};
        std::unique_ptr<ge::rhi::Device> device_;
        ge::rhi::BufferHandle vertex_buffer_;
        ge::rhi::PipelineHandle pipeline_;
        ge::rhi::Format pipeline_format_ = ge::rhi::Format::Undefined;
        ge::u32 validation_errors_ = 0;
    };
}  // namespace

int main() {
    HelloTriangle app;
    const int code = app.run();
    if (code != 0) {
        return code;
    }
    return app.validation_errors() > 0 ? 1 : 0;
}
