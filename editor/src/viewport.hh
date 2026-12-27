#pragma once

#include <filesystem>
#include <memory>

#include "gengine/core/error.hh"
#include "gengine/renderer/render_world.hh"
#include "gengine/renderer/renderer.hh"
#include "gengine/rhi/command_list.hh"
#include "gengine/rhi/device.hh"

namespace ge::editor {
    // Renders the scene into a texture that the UI shows. The device must outlive it.
    class Viewport {
    public:
        // shader_dir holds the renderer's shaders.
        static Result<std::unique_ptr<Viewport>> create(rhi::Device& device, const std::filesystem::path& shader_dir);
        ~Viewport();
        Viewport(const Viewport&) = delete;
        Viewport& operator=(const Viewport&) = delete;
        Viewport(Viewport&&) = delete;
        Viewport& operator=(Viewport&&) = delete;

        // In pixels. Recreates the textures if the size changed; a zero size releases them.
        Result<void> resize(u32 width, u32 height);
        // Leaves texture() ready to be sampled. Does nothing without a texture. At most once per frame.
        void render(rhi::CommandList& cmd, const renderer::RenderWorld& world);
        // Invalid while the size is zero. Its contents are undefined until the first render() after a resize.
        [[nodiscard]] rhi::TextureHandle texture() const { return target_.color; }
        [[nodiscard]] u32 width() const { return target_.width; }
        [[nodiscard]] u32 height() const { return target_.height; }
        // To upload assets to.
        [[nodiscard]] renderer::Renderer& renderer() { return *renderer_; }

    private:
        Viewport(rhi::Device& device, std::unique_ptr<renderer::Renderer> renderer);

        void release_textures();

        rhi::Device& device_;
        std::unique_ptr<renderer::Renderer> renderer_;
        renderer::RenderTarget target_;
    };
}  // namespace ge::editor
