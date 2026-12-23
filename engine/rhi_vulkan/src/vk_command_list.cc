#include "vk_command_list.hh"

#include "gengine/core/assert.hh"
#include "vk_device.hh"

namespace ge::rhi::vulkan {
    // CommandList methods return void, so a stale handle here is a programmer bug: GE_ASSERT, then skip.

    void VulkanCommandList::texture_barrier(TextureHandle handle, TextureState from, TextureState to) {
        const VulkanTexture* texture = device_.texture(handle);
        GE_ASSERT(texture != nullptr, "texture_barrier: stale texture handle");
        if (texture == nullptr) {
            return;
        }
        const StateInfo src = state_info(from);
        const StateInfo dst = state_info(to);
        const VkImageMemoryBarrier2 barrier{
            .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
            .srcStageMask = src.stages,
            .srcAccessMask = src.access,
            .dstStageMask = dst.stages,
            .dstAccessMask = dst.access,
            .oldLayout = src.layout,
            .newLayout = dst.layout,
            .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .image = texture->image,
            .subresourceRange = {.aspectMask = texture->aspect, .levelCount = 1, .layerCount = 1}};
        const VkDependencyInfo dependency{
            .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .imageMemoryBarrierCount = 1, .pImageMemoryBarriers = &barrier};
        vkCmdPipelineBarrier2(cmd_, &dependency);
    }

    void VulkanCommandList::copy_buffer(BufferHandle src, BufferHandle dst, u64 size) {
        const VulkanBuffer* from = device_.buffer(src);
        const VulkanBuffer* to = device_.buffer(dst);
        GE_ASSERT(from != nullptr && to != nullptr, "copy_buffer: stale buffer handle");
        if (from == nullptr || to == nullptr) {
            return;
        }
        GE_ASSERT(size <= from->size && size <= to->size, "copy_buffer: size exceeds a buffer");
        const VkBufferCopy region{.size = size};
        vkCmdCopyBuffer(cmd_, from->buffer, to->buffer, 1, &region);
    }

    void VulkanCommandList::push_constants(std::span<const std::byte> data) {
        GE_ASSERT(data.size() <= kMaxPushConstantBytes, "push_constants: more than 128 bytes");
        vkCmdPushConstants(cmd_, device_.pipeline_layout(), VK_SHADER_STAGE_ALL, 0, static_cast<u32>(data.size()),
                           data.data());
    }

    void VulkanCommandList::bind_index_buffer(BufferHandle handle, IndexType type) {
        const VulkanBuffer* buffer = device_.buffer(handle);
        GE_ASSERT(buffer != nullptr, "bind_index_buffer: stale buffer handle");
        if (buffer == nullptr) {
            return;
        }
        vkCmdBindIndexBuffer(cmd_, buffer->buffer, 0,
                             type == IndexType::U16 ? VK_INDEX_TYPE_UINT16 : VK_INDEX_TYPE_UINT32);
    }

    void VulkanCommandList::draw(u32 vertex_count, u32 instance_count, u32 first_vertex) {
        vkCmdDraw(cmd_, vertex_count, instance_count, first_vertex, 0);
    }

    void VulkanCommandList::draw_indexed(u32 index_count, u32 first_index, i32 vertex_offset) {
        vkCmdDrawIndexed(cmd_, index_count, 1, first_index, vertex_offset, 0);
    }

    // Implemented with swapchain frames (Task 6) and pipelines (Task 7).
    void VulkanCommandList::begin_rendering(const RenderingDesc&) { GE_ASSERT(false, "begin_rendering: not yet"); }
    void VulkanCommandList::end_rendering() { GE_ASSERT(false, "end_rendering: not yet"); }
    void VulkanCommandList::bind_pipeline(PipelineHandle) { GE_ASSERT(false, "bind_pipeline: not yet"); }
}  // namespace ge::rhi::vulkan
