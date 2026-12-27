#pragma once

#include <imgui.h>

#include <array>
#include <filesystem>
#include <memory>

#include "gengine/core/error.hh"
#include "gengine/rhi/command_list.hh"
#include "gengine/rhi/device.hh"

namespace ge::editor {
    // Lets an RHI texture be used with ImGui::Image. Never ImTextureID_Invalid for a valid handle. If the texture is
    // destroyed while ImGui still draws it, that image is skipped.
    ImTextureID to_texture_id(rhi::TextureHandle texture);

    // Tells ImGui what ImGuiRenderer supports. Call it before the first ImGui::NewFrame(), which is before a renderer
    // can exist: the swapchain format is known only once a frame has begun.
    void declare_renderer_support(ImGuiIO& io);

    // Draws ImGui through the RHI. The device and the ImGui context must outlive it.
    class ImGuiRenderer {
    public:
        // shader_dir holds imgui.{vert,frag}.spv; target_format is the format render() draws into.
        static Result<std::unique_ptr<ImGuiRenderer>> create(rhi::Device& device,
                                                             const std::filesystem::path& shader_dir,
                                                             rhi::Format target_format);
        ~ImGuiRenderer();
        ImGuiRenderer(const ImGuiRenderer&) = delete;
        ImGuiRenderer& operator=(const ImGuiRenderer&) = delete;
        ImGuiRenderer(ImGuiRenderer&&) = delete;
        ImGuiRenderer& operator=(ImGuiRenderer&&) = delete;

        // Creates, replaces and destroys the textures ImGui asks for. Call it before render(), outside begin_rendering.
        // Do not call render() for the same data if this fails.
        Result<void> update_textures(ImDrawData& data);
        // Records the draws. Call it at most once per frame, between begin_rendering and end_rendering, with a render
        // area of data.DisplaySize * data.FramebufferScale pixels.
        Result<void> render(rhi::CommandList& cmd, const ImDrawData& data);

    private:
        struct FrameBuffers {
            rhi::BufferHandle vertices;
            rhi::BufferHandle indices;
            u64 vertex_capacity = 0;  // bytes
            u64 index_capacity = 0;   // bytes
        };

        ImGuiRenderer(rhi::Device& device, rhi::Format target_format) : device_(device), format_(target_format) {}

        // Replaces the buffer with a larger one if it holds fewer than `needed` bytes.
        Result<void> reserve(rhi::BufferHandle& buffer, u64& capacity, u64 needed, rhi::BufferUsage usage);

        rhi::Device& device_;
        rhi::Format format_;
        rhi::PipelineHandle pipeline_;
        rhi::SamplerHandle sampler_;
        std::array<FrameBuffers, 2> frames_;  // one per frame in flight
    };
}  // namespace ge::editor
