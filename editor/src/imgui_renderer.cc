#include "imgui_renderer.hh"

#include <algorithm>
#include <cstddef>
#include <span>
#include <string>

#include "gengine/core/profile.hh"

namespace ge::editor {
    namespace {
        // Matches PushConstants in imgui.slang.
        struct PushConstants {
            ImVec2 scale;
            ImVec2 translate;
            u32 vertex_buffer = 0;
            u32 vertex_offset = 0;
            u32 texture = 0;
            u32 sampler = 0;
            u32 target_is_srgb = 0;
        };
        static_assert(sizeof(PushConstants) == 36);
        static_assert(sizeof(ImDrawVert) == 20);  // imgui.slang reads it at fixed offsets

        rhi::TextureHandle to_handle(ImTextureID id) {
            return {.index = static_cast<u32>(id & 0xffffffffU), .generation = static_cast<u32>(id >> 32U)};
        }

        bool is_srgb(rhi::Format format) {
            return format == rhi::Format::BGRA8Srgb || format == rhi::Format::RGBA8Srgb;
        }

        // The clip rectangle in pixels, limited to the target. Empty if nothing of it is visible.
        rhi::Rect to_scissor(const ImVec4& clip, const ImDrawData& data) {
            const float width = data.DisplaySize.x * data.FramebufferScale.x;
            const float height = data.DisplaySize.y * data.FramebufferScale.y;
            const float left = std::clamp((clip.x - data.DisplayPos.x) * data.FramebufferScale.x, 0.0f, width);
            const float top = std::clamp((clip.y - data.DisplayPos.y) * data.FramebufferScale.y, 0.0f, height);
            const float right = std::clamp((clip.z - data.DisplayPos.x) * data.FramebufferScale.x, left, width);
            const float bottom = std::clamp((clip.w - data.DisplayPos.y) * data.FramebufferScale.y, top, height);
            const auto x = static_cast<i32>(left);
            const auto y = static_cast<i32>(top);
            return {.x = x,
                    .y = y,
                    .width = static_cast<u32>(static_cast<i32>(right) - x),
                    .height = static_cast<u32>(static_cast<i32>(bottom) - y)};
        }
    }  // namespace

    ImTextureID to_texture_id(rhi::TextureHandle texture) {
        return (static_cast<ImTextureID>(texture.generation) << 32U) | texture.index;
    }

    void declare_renderer_support(ImGuiIO& io) {
        io.BackendRendererName = "gengine_rhi";
        io.BackendFlags |= ImGuiBackendFlags_RendererHasVtxOffset | ImGuiBackendFlags_RendererHasTextures;
    }

    Result<std::unique_ptr<ImGuiRenderer>> ImGuiRenderer::create(rhi::Device& device,
                                                                 const std::filesystem::path& shader_dir,
                                                                 rhi::Format target_format) {
        std::unique_ptr<ImGuiRenderer> r{new ImGuiRenderer(device, target_format)};  // private constructor
        auto pipeline = device.create_graphics_pipeline({.vertex_spirv = shader_dir / "imgui.vert.spv",
                                                         .fragment_spirv = shader_dir / "imgui.frag.spv",
                                                         .color_format = target_format,
                                                         .cull = rhi::CullMode::None,
                                                         .blend = rhi::BlendMode::Alpha,
                                                         .debug_name = "imgui"});
        if (!pipeline) {
            return std::unexpected(std::move(pipeline.error()));
        }
        r->pipeline_ = *pipeline;
        auto sampler = device.create_sampler({.filter = rhi::Filter::Linear, .address = rhi::AddressMode::ClampToEdge});
        if (!sampler) {
            return std::unexpected(std::move(sampler.error()));
        }
        r->sampler_ = *sampler;
        return r;
    }

    ImGuiRenderer::~ImGuiRenderer() {
        // ImGui then asks for its textures again, so a new renderer can take over in the same context.
        for (ImTextureData* texture : ImGui::GetPlatformIO().Textures) {
            if (texture->TexID != ImTextureID_Invalid) {
                device_.destroy(to_handle(texture->TexID));
                texture->SetTexID(ImTextureID_Invalid);
                texture->SetStatus(ImTextureStatus_Destroyed);
            }
        }
        for (const FrameBuffers& frame : frames_) {
            device_.destroy(frame.vertices);
            device_.destroy(frame.indices);
        }
        device_.destroy(sampler_);
        device_.destroy(pipeline_);
    }

    Result<void> ImGuiRenderer::update_textures(ImDrawData& data) {
        if (data.Textures == nullptr) {
            return {};
        }
        for (ImTextureData* texture : *data.Textures) {
            if (texture->Status == ImTextureStatus_WantCreate || texture->Status == ImTextureStatus_WantUpdates) {
                // An update replaces the whole texture: frames in flight keep reading the old one until its deferred
                // destruction, and updates are rare (new glyphs).
                const std::span pixels(reinterpret_cast<const std::byte*>(texture->GetPixels()),
                                       static_cast<std::size_t>(texture->GetSizeInBytes()));
                auto created = device_.create_texture({.width = static_cast<u32>(texture->Width),
                                                       .height = static_cast<u32>(texture->Height),
                                                       .format = rhi::Format::RGBA8Srgb,
                                                       .usage = rhi::TextureUsage::Sampled,
                                                       .debug_name = "imgui texture"},
                                                      pixels);
                if (!created) {
                    return std::unexpected(std::move(created.error()));
                }
                device_.destroy(to_handle(texture->TexID));  // does nothing for a new texture
                texture->SetTexID(to_texture_id(*created));
                texture->SetStatus(ImTextureStatus_OK);
            } else if (texture->Status == ImTextureStatus_WantDestroy && texture->UnusedFrames > 0) {
                device_.destroy(to_handle(texture->TexID));
                texture->SetTexID(ImTextureID_Invalid);
                texture->SetStatus(ImTextureStatus_Destroyed);
            }
        }
        return {};
    }

    Result<void> ImGuiRenderer::reserve(rhi::BufferHandle& buffer, u64& capacity, u64 needed, rhi::BufferUsage usage) {
        if (needed <= capacity) {
            return {};
        }
        const u64 size = needed + (needed / 2);
        auto created = device_.create_buffer(
            {.size = size, .usage = usage, .memory = rhi::MemoryUsage::CpuToGpu, .debug_name = "imgui geometry"});
        if (!created) {
            return std::unexpected(std::move(created.error()));
        }
        device_.destroy(buffer);
        buffer = *created;
        capacity = size;
        return {};
    }

    Result<void> ImGuiRenderer::render(rhi::CommandList& cmd, const ImDrawData& data) {
        GE_PROFILE_ZONE("imgui::render");
        if (data.TotalVtxCount == 0 || data.DisplaySize.x <= 0.0f || data.DisplaySize.y <= 0.0f) {
            return {};
        }
        FrameBuffers& frame = frames_.at(device_.frame_index() % frames_.size());
        const u64 vertex_bytes = static_cast<u64>(data.TotalVtxCount) * sizeof(ImDrawVert);
        const u64 index_bytes = static_cast<u64>(data.TotalIdxCount) * sizeof(ImDrawIdx);
        if (auto ok = reserve(frame.vertices, frame.vertex_capacity, vertex_bytes, rhi::BufferUsage::Storage); !ok) {
            return ok;
        }
        if (auto ok = reserve(frame.indices, frame.index_capacity, index_bytes, rhi::BufferUsage::Index); !ok) {
            return ok;
        }

        cmd.bind_pipeline(pipeline_);
        cmd.bind_index_buffer(frame.indices,
                              sizeof(ImDrawIdx) == sizeof(u16) ? rhi::IndexType::U16 : rhi::IndexType::U32);
        const ImVec2 scale{2.0f / data.DisplaySize.x, 2.0f / data.DisplaySize.y};
        PushConstants push{.scale = scale,
                           .translate = {-1.0f - (data.DisplayPos.x * scale.x), -1.0f - (data.DisplayPos.y * scale.y)},
                           .vertex_buffer = device_.bindless_index(frame.vertices),
                           .sampler = device_.bindless_index(sampler_),
                           .target_is_srgb = is_srgb(format_) ? 1U : 0U};

        // The lists are packed one after another, so each one's offsets are shifted by those before it.
        u32 first_vertex = 0;
        u32 first_index = 0;
        for (const ImDrawList* list : data.CmdLists) {
            const auto vertices = std::as_bytes(std::span(list->VtxBuffer.begin(), list->VtxBuffer.end()));
            const auto indices = std::as_bytes(std::span(list->IdxBuffer.begin(), list->IdxBuffer.end()));
            if (auto ok = device_.upload_buffer(frame.vertices, vertices, u64{first_vertex} * sizeof(ImDrawVert));
                !ok) {
                return ok;
            }
            if (auto ok = device_.upload_buffer(frame.indices, indices, u64{first_index} * sizeof(ImDrawIdx)); !ok) {
                return ok;
            }
            for (const ImDrawCmd& command : list->CmdBuffer) {
                if (command.UserCallback != nullptr) {
                    command.UserCallback(list, &command);
                    continue;
                }
                const rhi::Rect scissor = to_scissor(command.ClipRect, data);
                const u32 texture = device_.bindless_index(to_handle(command.GetTexID()));
                if (command.ElemCount == 0 || scissor.width == 0 || scissor.height == 0 ||
                    texture == rhi::kNoBindlessIndex) {
                    continue;
                }
                push.texture = texture;
                push.vertex_offset = first_vertex + command.VtxOffset;
                cmd.push_constants(std::as_bytes(std::span{&push, 1}));
                cmd.set_scissor(scissor);
                cmd.draw_indexed(command.ElemCount, first_index + command.IdxOffset);
            }
            first_vertex += static_cast<u32>(list->VtxBuffer.Size);
            first_index += static_cast<u32>(list->IdxBuffer.Size);
        }
        return {};
    }
}  // namespace ge::editor
