#include "gengine/renderer/renderer.hh"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <span>
#include <utility>

#include "forward_graph.hh"
#include "gengine/core/assert.hh"
#include "gengine/core/log.hh"
#include "gengine/core/profile.hh"

namespace ge::renderer {
    namespace {
        // Matches PushConstants in mesh.slang.
        struct PushConstants {
            Mat4 view_projection;
            Vec4 to_light;
            Vec4 camera_position;
            Vec4 light_color;
            u32 objects = 0;
            u32 sampler = 0;
            u32 object_index = 0;
            u32 pad = 0;
        };
        static_assert(sizeof(PushConstants) == 128 && sizeof(PushConstants) <= rhi::kMaxPushConstantBytes);
        static_assert(offsetof(PushConstants, to_light) == 64);
        static_assert(offsetof(PushConstants, camera_position) == 80);
        static_assert(offsetof(PushConstants, light_color) == 96);
        static_assert(offsetof(PushConstants, objects) == 112);
        static_assert(offsetof(PushConstants, sampler) == 116);
        static_assert(offsetof(PushConstants, object_index) == 120);

        // Scripts and C++ callers can bypass the inspector's range limits.
        f32 material_factor(f32 value, f32 fallback) {
            return std::isfinite(value) ? std::clamp(value, 0.0f, 1.0f) : fallback;
        }

        template <typename T>
        std::span<const std::byte> bytes_of(const std::vector<T>& values) {
            return std::as_bytes(std::span{values});
        }
    }  // namespace

    static_assert(sizeof(Renderer::GpuObject) == 96);
    static_assert(offsetof(Renderer::GpuObject, world) == 0);
    static_assert(offsetof(Renderer::GpuObject, base_color) == 64);
    static_assert(offsetof(Renderer::GpuObject, vertex_buffer) == 80);
    static_assert(offsetof(Renderer::GpuObject, texture) == 84);
    static_assert(offsetof(Renderer::GpuObject, metallic) == 88);
    static_assert(offsetof(Renderer::GpuObject, roughness) == 92);

    Renderer::Renderer(rhi::Device& device, RenderGraph graph) : device_(device), graph_(std::move(graph)) {}

    Result<std::unique_ptr<Renderer>> Renderer::create(rhi::Device& device, const std::filesystem::path& shader_dir,
                                                       rhi::Format color_format, GraphTexture color) {
        auto graph = compile_forward_graph(color);
        if (!graph) return std::unexpected(std::move(graph.error()));
        std::unique_ptr<Renderer> r{new Renderer(device, std::move(*graph))};

        rhi::PipelineDesc desc{.vertex_spirv = shader_dir / "mesh.vert.spv",
                               .fragment_spirv = shader_dir / "mesh.frag.spv",
                               .color_format = color_format,
                               .depth_format = rhi::Format::D32Float,
                               .depth_compare = rhi::CompareOp::Greater,
                               .depth_write = true,
                               .cull = rhi::CullMode::Back,
                               .debug_name = "renderer mesh"};
        auto pipeline = device.create_graphics_pipeline(desc);
        if (!pipeline) {
            return std::unexpected(std::move(pipeline.error()));
        }
        r->pipeline_ = *pipeline;
        desc.front_face = rhi::FrontFace::Clockwise;
        desc.debug_name = "renderer mesh mirrored";
        auto mirrored = device.create_graphics_pipeline(desc);
        if (!mirrored) {
            return std::unexpected(std::move(mirrored.error()));
        }
        r->mirrored_pipeline_ = *mirrored;

        auto sampler = device.create_sampler({.filter = rhi::Filter::Linear, .address = rhi::AddressMode::Repeat});
        if (!sampler) {
            return std::unexpected(std::move(sampler.error()));
        }
        r->sampler_ = *sampler;

        const std::array<std::byte, 4> white{std::byte{255}, std::byte{255}, std::byte{255}, std::byte{255}};
        auto texture = device.create_texture({.width = 1,
                                              .height = 1,
                                              .format = rhi::Format::RGBA8Unorm,
                                              .usage = rhi::TextureUsage::Sampled,
                                              .debug_name = "renderer white"},
                                             white);
        if (!texture) {
            return std::unexpected(std::move(texture.error()));
        }
        r->white_ = *texture;

        for (auto& buffer : r->object_buffers_) {
            auto created = device.create_buffer({.size = u64{kMaxRenderObjects} * sizeof(Renderer::GpuObject),
                                                 .usage = rhi::BufferUsage::Storage,
                                                 .memory = rhi::MemoryUsage::CpuToGpu,
                                                 .debug_name = "renderer objects"});
            if (!created) {
                return std::unexpected(std::move(created.error()));
            }
            buffer = *created;
        }
        return r;
    }

    Renderer::~Renderer() {
        for (const auto& [guid, mesh] : meshes_) {
            device_.destroy(mesh.vertices);
            device_.destroy(mesh.indices);
        }
        for (const auto& [guid, texture] : textures_) {
            device_.destroy(texture);
        }
        for (const auto buffer : object_buffers_) {
            if (buffer.valid()) {
                device_.destroy(buffer);
            }
        }
        if (white_.valid()) {
            device_.destroy(white_);
        }
        if (sampler_.valid()) {
            device_.destroy(sampler_);
        }
        for (const auto pipeline : {pipeline_, mirrored_pipeline_}) {
            if (pipeline.valid()) {
                device_.destroy(pipeline);
            }
        }
    }

    Result<void> Renderer::upload_mesh(const Guid& guid, const assets::MeshData& mesh) {
        if (mesh.vertices.empty() || mesh.indices.empty()) {
            return make_error(ErrorCode::InvalidArgument, "mesh {} is empty", to_string(guid));
        }
        // The shader pulls vertices by index without robust buffer access: an out-of-range index reads past the
        // buffer, so reject it here.
        for (const u32 index : mesh.indices) {
            if (index >= mesh.vertices.size()) {
                return make_error(ErrorCode::InvalidArgument, "mesh {}: index {} out of range for {} vertices",
                                  to_string(guid), index, mesh.vertices.size());
            }
        }
        const std::string name = to_string(guid);
        auto vertices = device_.create_buffer({.size = mesh.vertices.size() * sizeof(assets::MeshVertex),
                                               .usage = rhi::BufferUsage::Storage | rhi::BufferUsage::TransferDst,
                                               .memory = rhi::MemoryUsage::GpuOnly,
                                               .debug_name = "mesh vertices " + name});
        if (!vertices) {
            return std::unexpected(std::move(vertices.error()));
        }
        auto indices = device_.create_buffer({.size = mesh.indices.size() * sizeof(u32),
                                              .usage = rhi::BufferUsage::Index | rhi::BufferUsage::TransferDst,
                                              .memory = rhi::MemoryUsage::GpuOnly,
                                              .debug_name = "mesh indices " + name});
        if (!indices) {
            device_.destroy(*vertices);
            return std::unexpected(std::move(indices.error()));
        }
        if (auto up = device_.upload_buffer(*vertices, bytes_of(mesh.vertices)); !up) {
            device_.destroy(*vertices);
            device_.destroy(*indices);
            return up;
        }
        if (auto up = device_.upload_buffer(*indices, bytes_of(mesh.indices)); !up) {
            device_.destroy(*vertices);
            device_.destroy(*indices);
            return up;
        }
        if (const auto it = meshes_.find(guid); it != meshes_.end()) {
            device_.destroy(it->second.vertices);
            device_.destroy(it->second.indices);
        }
        meshes_[guid] =
            GpuMesh{.vertices = *vertices, .indices = *indices, .index_count = static_cast<u32>(mesh.indices.size())};
        return {};
    }

    Result<void> Renderer::upload_texture(const Guid& guid, const assets::TextureData& texture) {
        auto created =
            device_.create_texture({.width = texture.width,
                                    .height = texture.height,
                                    .format = texture.srgb ? rhi::Format::RGBA8Srgb : rhi::Format::RGBA8Unorm,
                                    .usage = rhi::TextureUsage::Sampled,
                                    .debug_name = "texture " + to_string(guid)},
                                   texture.rgba8);
        if (!created) {
            return std::unexpected(std::move(created.error()));
        }
        if (const auto it = textures_.find(guid); it != textures_.end()) {
            device_.destroy(it->second);
        }
        textures_[guid] = *created;
        return {};
    }

    RenderStats Renderer::render(rhi::CommandList& cmd, const RenderTarget& target, const RenderWorld& world) {
        GE_PROFILE_ZONE("renderer::render");
        RenderStats stats;
        const rhi::BufferHandle objects = object_buffers_[device_.frame_index() % object_buffers_.size()];

        // Pack drawable objects before recording GPU work.
        packed_.clear();
        draws_.clear();
        for (const RenderObject& object : world.objects) {
            const auto mesh = meshes_.find(object.mesh);
            if (mesh == meshes_.end() || draws_.size() == kMaxRenderObjects) {
                ++stats.skipped;
                continue;
            }
            const auto texture = textures_.find(object.texture);
            packed_.push_back(Renderer::GpuObject{
                .world = object.world,
                .base_color = object.base_color,
                .vertex_buffer = device_.bindless_index(mesh->second.vertices),
                .texture = device_.bindless_index(texture != textures_.end() ? texture->second : white_),
                .metallic = material_factor(object.metallic, 0.0f),
                .roughness = material_factor(object.roughness, 1.0f)});
            draws_.push_back(Draw{.mesh = &mesh->second, .mirrored = determinant3x3(object.world) < 0.0f});
        }
        // upload_buffer on a mapped buffer is memcpy + flush: the memory may not be host-coherent.
        if (!packed_.empty()) {
            auto uploaded = device_.upload_buffer(objects, std::as_bytes(std::span{packed_}));
            GE_ASSERT(uploaded.has_value(), "renderer: object upload failed");
        }

        const std::array textures{target.color, target.depth};
        auto recorded =
            graph_.execute(cmd, textures, [&](std::size_t /*pass*/) { record_forward(cmd, target, world, objects); });
        if (!recorded) {
            Log::error("renderer: {}", recorded.error().message);
            stats.skipped += static_cast<u32>(draws_.size());
        } else {
            stats.drawn = static_cast<u32>(draws_.size());
        }
        return stats;
    }

    void Renderer::record_forward(rhi::CommandList& cmd, const RenderTarget& target, const RenderWorld& world,
                                  rhi::BufferHandle objects) const {
        GE_PROFILE_ZONE("renderer::forward");
        cmd.begin_rendering({.color = {.texture = target.color, .clear = world.clear_color},
                             .depth = rhi::DepthAttachment{.texture = target.depth, .clear = 0.0f},
                             .width = target.width,
                             .height = target.height});
        const Vec3 light = normalize(world.to_light);
        PushConstants push{
            .view_projection = world.projection * world.view,
            .to_light = Vec4{light.x, light.y, light.z, std::max(world.light_intensity, 0.0f)},
            .camera_position = Vec4{world.camera_position.x, world.camera_position.y, world.camera_position.z, 1.0f},
            .light_color = Vec4{world.light_color.x, world.light_color.y, world.light_color.z, 0.0f},
            .objects = device_.bindless_index(objects),
            .sampler = device_.bindless_index(sampler_)};
        rhi::PipelineHandle bound;
        for (u32 slot = 0; slot < draws_.size(); ++slot) {
            const Draw& draw = draws_[slot];
            const rhi::PipelineHandle wanted = draw.mirrored ? mirrored_pipeline_ : pipeline_;
            if (bound != wanted) {
                cmd.bind_pipeline(wanted);
                bound = wanted;
            }
            push.object_index = slot;
            cmd.push_constants(std::as_bytes(std::span{&push, 1}));
            cmd.bind_index_buffer(draw.mesh->indices, rhi::IndexType::U32);
            cmd.draw_indexed(draw.mesh->index_count);
        }
        cmd.end_rendering();
    }
}  // namespace ge::renderer
