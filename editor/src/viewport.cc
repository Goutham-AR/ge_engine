#include "viewport.hh"

#include <utility>

namespace ge::editor {
    namespace {
        constexpr rhi::Format kColorFormat = rhi::Format::RGBA8Srgb;
    }

    Viewport::Viewport(rhi::Device& device, std::unique_ptr<renderer::Renderer> renderer)
        : device_(device), renderer_(std::move(renderer)) {}

    Result<std::unique_ptr<Viewport>> Viewport::create(rhi::Device& device, const std::filesystem::path& shader_dir) {
        auto renderer = renderer::Renderer::create(device, shader_dir, kColorFormat);
        if (!renderer) {
            return std::unexpected(std::move(renderer.error()));
        }
        return std::unique_ptr<Viewport>(new Viewport(device, std::move(*renderer)));
    }

    Viewport::~Viewport() { release_textures(); }

    void Viewport::release_textures() {
        device_.destroy(target_.color);  // false for an invalid handle, which is fine
        device_.destroy(target_.depth);
        target_ = {};
    }

    Result<void> Viewport::resize(u32 width, u32 height) {
        if (width == 0 || height == 0) {
            release_textures();
            return {};
        }
        if (target_.color.valid() && target_.width == width && target_.height == height) {
            return {};
        }
        release_textures();
        auto color = device_.create_texture({.width = width,
                                             .height = height,
                                             .format = kColorFormat,
                                             .usage = rhi::TextureUsage::ColorAttachment | rhi::TextureUsage::Sampled,
                                             .debug_name = "viewport color"});
        if (!color) {
            return std::unexpected(std::move(color.error()));
        }
        auto depth = device_.create_texture({.width = width,
                                             .height = height,
                                             .format = rhi::Format::D32Float,
                                             .usage = rhi::TextureUsage::DepthAttachment,
                                             .debug_name = "viewport depth"});
        if (!depth) {
            device_.destroy(*color);
            return std::unexpected(std::move(depth.error()));
        }
        target_ = {.color = *color, .depth = *depth, .width = width, .height = height};
        return {};
    }

    void Viewport::render(rhi::CommandList& cmd, const renderer::RenderWorld& world) {
        if (!target_.color.valid()) {
            return;
        }
        // Undefined: the old contents are not needed. The barrier still waits for the previous frame's sampling.
        cmd.texture_barrier(target_.color, rhi::TextureState::Undefined, rhi::TextureState::ColorAttachment);
        renderer_->render(cmd, target_, world);
        cmd.texture_barrier(target_.color, rhi::TextureState::ColorAttachment, rhi::TextureState::ShaderRead);
    }
}  // namespace ge::editor
