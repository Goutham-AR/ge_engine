// M3 exit test: a lit, checker-textured cube spinning with reverse-Z depth. Exits 1 if Vulkan validation reported
// errors.

#include <array>
#include <cstddef>
#include <filesystem>
#include <memory>
#include <span>
#include <vector>

#include "gengine/core/error.hh"
#include "gengine/core/log.hh"
#include "gengine/core/math/common.hh"
#include "gengine/core/math/mat4.hh"
#include "gengine/core/math/quat.hh"
#include "gengine/platform/input.hh"
#include "gengine/rhi/device.hh"
#include "gengine/rhi_vulkan/vulkan_device.hh"
#include "gengine/runtime/application.hh"

namespace {
    struct Vertex {
        ge::Vec4 position;
        ge::Vec4 normal;
        ge::Vec4 uv;
    };

    // Matches PushConstants in cube.slang.
    struct PushConstants {
        ge::Mat4 mvp;
        ge::Vec4 to_light;  // object space
        ge::u32 vertex_buffer = 0;
        ge::u32 texture = 0;
        ge::u32 sampler = 0;
        ge::u32 pad = 0;
    };
    static_assert(sizeof(PushConstants) == 96);
    static_assert(sizeof(PushConstants) <= ge::rhi::kMaxPushConstantBytes);

    constexpr ge::u32 kTextureSize = 256;
    constexpr ge::u32 kCheckerCell = 32;

    // One face per entry: outward normal n and in-plane axes u, v with cross(u, v) == n, so the corners
    // -u-v, +u-v, +u+v, -u+v are counter-clockwise seen from outside (the pipeline's front face).
    struct Face {
        ge::Vec3 n, u, v;
    };
    constexpr std::array<Face, 6> kFaces{{
        {{1, 0, 0}, {0, 0, -1}, {0, 1, 0}},
        {{-1, 0, 0}, {0, 0, 1}, {0, 1, 0}},
        {{0, 1, 0}, {1, 0, 0}, {0, 0, -1}},
        {{0, -1, 0}, {1, 0, 0}, {0, 0, 1}},
        {{0, 0, 1}, {1, 0, 0}, {0, 1, 0}},
        {{0, 0, -1}, {-1, 0, 0}, {0, 1, 0}},
    }};

    struct CubeMesh {
        std::array<Vertex, 24> vertices{};
        std::array<ge::u16, 36> indices{};
    };

    CubeMesh make_cube() {
        CubeMesh mesh;
        constexpr std::array<ge::Vec2, 4> kCorners{{{-1, -1}, {1, -1}, {1, 1}, {-1, 1}}};
        for (std::size_t f = 0; f < kFaces.size(); ++f) {
            const Face& face = kFaces[f];
            for (std::size_t c = 0; c < kCorners.size(); ++c) {
                const ge::Vec3 p = face.n * 0.5f + face.u * (0.5f * kCorners[c].x) + face.v * (0.5f * kCorners[c].y);
                mesh.vertices[f * 4 + c] = {.position = {p.x, p.y, p.z, 1.0f},
                                            .normal = {face.n.x, face.n.y, face.n.z, 0.0f},
                                            .uv = {0.5f + 0.5f * kCorners[c].x, 0.5f - 0.5f * kCorners[c].y, 0, 0}};
            }
            const auto base = static_cast<ge::u16>(f * 4);
            const std::array<ge::u16, 6> quad{0, 1, 2, 0, 2, 3};
            for (std::size_t i = 0; i < quad.size(); ++i) {
                mesh.indices[f * 6 + i] = static_cast<ge::u16>(base + quad[i]);
            }
        }
        return mesh;
    }

    std::vector<std::byte> make_checkerboard() {
        std::vector<std::byte> pixels(static_cast<std::size_t>(kTextureSize) * kTextureSize * 4);
        for (ge::u32 y = 0; y < kTextureSize; ++y) {
            for (ge::u32 x = 0; x < kTextureSize; ++x) {
                const bool light = ((x / kCheckerCell) + (y / kCheckerCell)) % 2 == 0;
                const std::size_t i = (static_cast<std::size_t>(y) * kTextureSize + x) * 4;
                pixels[i + 0] = static_cast<std::byte>(light ? 235 : 40);
                pixels[i + 1] = static_cast<std::byte>(light ? 200 : 60);
                pixels[i + 2] = static_cast<std::byte>(light ? 150 : 110);
                pixels[i + 3] = std::byte{255};
            }
        }
        return pixels;
    }

    class SpinningCube : public ge::Application {
    public:
        SpinningCube() : ge::Application(make_config()) {}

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

            const CubeMesh mesh = make_cube();
            auto vertices = device_->create_buffer({.size = sizeof(mesh.vertices), .debug_name = "cube vertices"});
            if (!vertices) {
                return std::unexpected(vertices.error());
            }
            vertex_buffer_ = *vertices;
            if (auto r = device_->upload_buffer(vertex_buffer_, std::as_bytes(std::span{mesh.vertices})); !r) {
                return std::unexpected(r.error());
            }
            auto indices = device_->create_buffer(
                {.size = sizeof(mesh.indices), .usage = ge::rhi::BufferUsage::Index, .debug_name = "cube indices"});
            if (!indices) {
                return std::unexpected(indices.error());
            }
            index_buffer_ = *indices;
            if (auto r = device_->upload_buffer(index_buffer_, std::as_bytes(std::span{mesh.indices})); !r) {
                return std::unexpected(r.error());
            }

            const std::vector<std::byte> pixels = make_checkerboard();
            auto texture = device_->create_texture({.width = kTextureSize,
                                                    .height = kTextureSize,
                                                    .format = ge::rhi::Format::RGBA8Srgb,
                                                    .usage = ge::rhi::TextureUsage::Sampled,
                                                    .debug_name = "checkerboard"},
                                                   pixels);
            if (!texture) {
                return std::unexpected(texture.error());
            }
            texture_ = *texture;
            auto sampler =
                device_->create_sampler({.filter = ge::rhi::Filter::Linear, .address = ge::rhi::AddressMode::Repeat});
            if (!sampler) {
                return std::unexpected(sampler.error());
            }
            sampler_ = *sampler;
            ge::Log::info("Resize, minimize and restore the window; press Esc to quit");
            return {};
        }

        void on_update(double dt) override {
            angle_ += static_cast<ge::f32>(dt);  // 1 rad/s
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
            if (auto ready = prepare_targets(f); !ready) {
                fail("prepare_targets", ready.error());
                return;
            }

            const ge::Quat rotation = ge::from_axis_angle(ge::normalize(ge::Vec3{0.3f, 1.0f, 0.2f}), angle_);
            const ge::Mat4 model = ge::to_mat4(rotation);
            const ge::Mat4 view = ge::look_at({0.0f, 1.2f, 2.8f}, {0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f});
            const ge::f32 aspect = static_cast<ge::f32>(f.width) / static_cast<ge::f32>(f.height);
            const ge::Mat4 projection = ge::perspective_reverse_z(ge::radians(60.0f), aspect, 0.1f, 100.0f);
            // The light is fixed in world space; the inverse rotation brings it into the cube's object space.
            const ge::Vec3 world_to_light = ge::normalize(ge::Vec3{0.4f, 0.8f, 0.6f});
            const ge::Vec4 to_light = ge::to_mat4(ge::inverse(rotation)) *
                                      ge::Vec4{world_to_light.x, world_to_light.y, world_to_light.z, 0.0f};
            const PushConstants push{.mvp = projection * view * model,
                                     .to_light = to_light,
                                     .vertex_buffer = device_->bindless_index(vertex_buffer_),
                                     .texture = device_->bindless_index(texture_),
                                     .sampler = device_->bindless_index(sampler_)};

            f.cmd->texture_barrier(f.backbuffer, ge::rhi::TextureState::Undefined,
                                   ge::rhi::TextureState::ColorAttachment);
            f.cmd->texture_barrier(depth_, ge::rhi::TextureState::Undefined, ge::rhi::TextureState::DepthAttachment);
            f.cmd->begin_rendering({.color = {.texture = f.backbuffer, .clear = {0.05f, 0.05f, 0.08f, 1.0f}},
                                    .depth = ge::rhi::DepthAttachment{.texture = depth_, .clear = 0.0f},
                                    .width = f.width,
                                    .height = f.height});
            f.cmd->bind_pipeline(pipeline_);
            f.cmd->push_constants(std::as_bytes(std::span{&push, 1}));
            f.cmd->bind_index_buffer(index_buffer_, ge::rhi::IndexType::U16);
            f.cmd->draw_indexed(36);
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
            device_->destroy(depth_);
            device_->destroy(sampler_);
            device_->destroy(texture_);
            device_->destroy(index_buffer_);
            device_->destroy(vertex_buffer_);
            device_->wait_idle();
            validation_errors_ = device_->validation_error_count();
            ge::Log::info("{} validation errors", validation_errors_);
            device_.reset();
        }

    private:
        static ge::ApplicationConfig make_config() {
            ge::ApplicationConfig config;
            config.window.title = "spinning_cube";
            return config;
        }

        // The pipeline follows the swapchain format and the depth buffer follows the backbuffer size; both are only
        // known once a frame exists. Old objects are destroyed deferred, so the in-flight frame keeps using them.
        ge::Result<void> prepare_targets(const ge::rhi::Frame& f) {
            if (pipeline_format_ != f.backbuffer_format) {
                device_->destroy(pipeline_);
                pipeline_ = {};
                auto pipeline = device_->create_graphics_pipeline({.vertex_spirv = shader_dir_ / "cube.vert.spv",
                                                                   .fragment_spirv = shader_dir_ / "cube.frag.spv",
                                                                   .color_format = f.backbuffer_format,
                                                                   .depth_format = ge::rhi::Format::D32Float,
                                                                   .depth_compare = ge::rhi::CompareOp::Greater,
                                                                   .cull = ge::rhi::CullMode::Back,
                                                                   .debug_name = "cube"});
                if (!pipeline) {
                    return std::unexpected(pipeline.error());
                }
                pipeline_ = *pipeline;
                pipeline_format_ = f.backbuffer_format;
            }
            if (depth_width_ != f.width || depth_height_ != f.height) {
                device_->destroy(depth_);
                depth_ = {};
                auto depth = device_->create_texture({.width = f.width,
                                                      .height = f.height,
                                                      .format = ge::rhi::Format::D32Float,
                                                      .usage = ge::rhi::TextureUsage::DepthAttachment,
                                                      .debug_name = "cube depth"});
                if (!depth) {
                    return std::unexpected(depth.error());
                }
                depth_ = *depth;
                depth_width_ = f.width;
                depth_height_ = f.height;
            }
            return {};
        }

        void fail(const char* what, const ge::Error& error) {
            ge::Log::error("{}: {}", what, error.message);
            quit();
        }

        std::filesystem::path shader_dir_{GE_SHADER_DIR};
        std::unique_ptr<ge::rhi::Device> device_;
        ge::rhi::BufferHandle vertex_buffer_;
        ge::rhi::BufferHandle index_buffer_;
        ge::rhi::TextureHandle texture_;
        ge::rhi::SamplerHandle sampler_;
        ge::rhi::TextureHandle depth_;
        ge::u32 depth_width_ = 0;
        ge::u32 depth_height_ = 0;
        ge::rhi::PipelineHandle pipeline_;
        ge::rhi::Format pipeline_format_ = ge::rhi::Format::Undefined;
        ge::f32 angle_ = 0.0f;
        ge::u32 validation_errors_ = 0;
    };
}  // namespace

int main() {
    SpinningCube app;
    const int code = app.run();
    if (code != 0) {
        return code;
    }
    return app.validation_errors() > 0 ? 1 : 0;
}
