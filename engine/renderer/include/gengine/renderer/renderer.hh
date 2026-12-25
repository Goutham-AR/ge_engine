#pragma once

#include <array>
#include <filesystem>
#include <memory>
#include <unordered_map>
#include <vector>

#include "gengine/assets/formats.hh"
#include "gengine/core/error.hh"
#include "gengine/core/guid.hh"
#include "gengine/renderer/render_world.hh"
#include "gengine/rhi/command_list.hh"
#include "gengine/rhi/device.hh"

namespace ge::renderer {
    // Minimal forward renderer (replaced in M5): one draw per object, reverse-Z depth, back faces culled.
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

        // Records the frame into cmd. See RenderTarget for the state contract. Call at most once per frame, between
        // Device::begin_frame and end_frame (or inside submit_immediate when no frame is in flight): the per-object
        // data lives in a buffer per frame in flight, reused two frames later.
        RenderStats render(rhi::CommandList& cmd, const RenderTarget& target, const RenderWorld& world);

        // Matches load_object() in mesh.slang, which reads these bytes at fixed offsets (96 bytes).
        struct GpuObject {
            Mat4 world;
            Vec4 base_color;
            u32 vertex_buffer = 0;
            u32 texture = 0;
            u32 pad0 = 0;
            u32 pad1 = 0;
        };

    private:
        struct GpuMesh {
            rhi::BufferHandle vertices;
            rhi::BufferHandle indices;
            u32 index_count = 0;
        };

        struct Draw {
            const GpuMesh* mesh = nullptr;
            bool mirrored = false;  // the world matrix reverses the winding
        };

        explicit Renderer(rhi::Device& device);

        rhi::Device& device_;
        rhi::PipelineHandle pipeline_;
        rhi::PipelineHandle mirrored_pipeline_;  // same state, clockwise front faces
        rhi::SamplerHandle sampler_;
        rhi::TextureHandle white_;
        std::array<rhi::BufferHandle, 2> object_buffers_{};  // alternated by frame_index() % 2
        std::unordered_map<Guid, GpuMesh> meshes_;
        std::unordered_map<Guid, rhi::TextureHandle> textures_;
        std::vector<GpuObject> packed_;  // per-frame scratch, reused to avoid allocation
        std::vector<Draw> draws_;        // parallel to packed_
    };
}  // namespace ge::renderer
