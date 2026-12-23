#pragma once

#include <array>
#include <filesystem>
#include <memory>
#include <unordered_map>

#include "gengine/assets/formats.hh"
#include "gengine/core/error.hh"
#include "gengine/core/guid.hh"
#include "gengine/renderer/render_world.hh"
#include "gengine/rhi/command_list.hh"
#include "gengine/rhi/device.hh"

namespace ge::renderer {
    // Minimal forward renderer (replaced in M5): one pipeline, one draw per object, reverse-Z depth.
    class Renderer {
    public:
        // shader_dir holds mesh.{vert,frag}.spv (built from GE_RENDERER_SHADERS). Depth is always D32Float.
        static Result<std::unique_ptr<Renderer>> create(rhi::Device& device, const std::filesystem::path& shader_dir,
                                                        rhi::Format color_format);
        ~Renderer();
        Renderer(const Renderer&) = delete;
        Renderer& operator=(const Renderer&) = delete;
        Renderer(Renderer&&) = delete;
        Renderer& operator=(Renderer&&) = delete;

        // Uploads (or replaces, via deferred destroy) the GPU copy of an asset.
        Result<void> upload_mesh(const Guid& guid, const assets::MeshData& mesh);
        Result<void> upload_texture(const Guid& guid, const assets::TextureData& texture);
        [[nodiscard]] bool has_mesh(const Guid& guid) const { return meshes_.contains(guid); }
        [[nodiscard]] bool has_texture(const Guid& guid) const { return textures_.contains(guid); }

        // Records the frame into cmd. See RenderTarget for the state contract.
        RenderStats render(rhi::CommandList& cmd, const RenderTarget& target, const RenderWorld& world);

    private:
        struct GpuMesh {
            rhi::BufferHandle vertices;
            rhi::BufferHandle indices;
            u32 index_count = 0;
        };

        explicit Renderer(rhi::Device& device);

        rhi::Device& device_;
        rhi::PipelineHandle pipeline_;
        rhi::SamplerHandle sampler_;
        rhi::TextureHandle white_;
        std::array<rhi::BufferHandle, 2> object_buffers_{};  // alternated by frame_index() % 2
        std::unordered_map<Guid, GpuMesh> meshes_;
        std::unordered_map<Guid, rhi::TextureHandle> textures_;
    };
}  // namespace ge::renderer
