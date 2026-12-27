#pragma once

// Private to rhi_vulkan: records into one VkCommandBuffer.

#include <volk.h>

#include "gengine/rhi/command_list.hh"

namespace ge::rhi::vulkan {
    class VulkanDevice;

    class VulkanCommandList final : public CommandList {
    public:
        VulkanCommandList(VulkanDevice& device, VkCommandBuffer cmd) : device_(device), cmd_(cmd) {}

        void texture_barrier(TextureHandle texture, TextureState from, TextureState to) override;
        void copy_buffer(BufferHandle src, BufferHandle dst, u64 size) override;
        void copy_texture_to_buffer(TextureHandle src, BufferHandle dst) override;
        void begin_rendering(const RenderingDesc& desc) override;
        void end_rendering() override;
        void set_scissor(const Rect& rect) override;
        void bind_pipeline(PipelineHandle pipeline) override;
        void push_constants(std::span<const std::byte> data) override;
        void bind_index_buffer(BufferHandle buffer, IndexType type) override;
        void draw(u32 vertex_count, u32 instance_count, u32 first_vertex) override;
        void draw_indexed(u32 index_count, u32 first_index, i32 vertex_offset) override;

        [[nodiscard]] VkCommandBuffer vk_command_buffer() const { return cmd_; }

    private:
        // Orders a just-recorded transfer before everything recorded after it.
        void transfer_barrier();

        VulkanDevice& device_;
        VkCommandBuffer cmd_;
    };
}  // namespace ge::rhi::vulkan
