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
        transfer_barrier();
    }

    void VulkanCommandList::transfer_barrier() {
        // texture_barrier is the only explicit barrier API until the M5 render graph, so a copy orders itself
        // before everything recorded after it (reads and writes of either resource).
        const VkMemoryBarrier2 barrier{.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
                                       .srcStageMask = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,
                                       .srcAccessMask = VK_ACCESS_2_TRANSFER_READ_BIT | VK_ACCESS_2_TRANSFER_WRITE_BIT,
                                       .dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
                                       .dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT};
        const VkDependencyInfo dependency{
            .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .memoryBarrierCount = 1, .pMemoryBarriers = &barrier};
        vkCmdPipelineBarrier2(cmd_, &dependency);
    }

    void VulkanCommandList::copy_texture_to_buffer(TextureHandle src, BufferHandle dst) {
        const VulkanTexture* from = device_.texture(src);
        const VulkanBuffer* to = device_.buffer(dst);
        GE_ASSERT(from != nullptr && to != nullptr, "copy_texture_to_buffer: stale handle");
        if (from == nullptr || to == nullptr) {
            return;
        }
        // Every format the RHI exposes is 4 bytes per texel.
        GE_ASSERT(u64{from->width} * from->height * 4 <= to->size, "copy_texture_to_buffer: buffer too small");
        const VkBufferImageCopy region{
            .imageSubresource = {.aspectMask = from->aspect, .mipLevel = 0, .baseArrayLayer = 0, .layerCount = 1},
            .imageExtent = {.width = from->width, .height = from->height, .depth = 1}};
        vkCmdCopyImageToBuffer(cmd_, from->image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, to->buffer, 1, &region);
        transfer_barrier();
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

    void VulkanCommandList::begin_rendering(const RenderingDesc& desc) {
        const VulkanTexture* color = device_.texture(desc.color.texture);
        GE_ASSERT(color != nullptr, "begin_rendering: stale colour texture");
        if (color == nullptr) {
            return;
        }
        const VkRenderingAttachmentInfo color_info{
            .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
            .imageView = color->view,
            .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
            .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
            .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
            .clearValue = {.color = {.float32 = {desc.color.clear.x, desc.color.clear.y, desc.color.clear.z,
                                                 desc.color.clear.w}}}};
        VkRenderingAttachmentInfo depth_info{};
        if (desc.depth.has_value()) {
            const VulkanTexture* depth = device_.texture(desc.depth->texture);
            GE_ASSERT(depth != nullptr, "begin_rendering: stale depth texture");
            if (depth == nullptr) {
                return;
            }
            depth_info = {.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
                          .imageView = depth->view,
                          .imageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
                          .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
                          .storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
                          .clearValue = {.depthStencil = {.depth = desc.depth->clear}}};
        }
        const VkRenderingInfo info{.sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
                                   .renderArea = {.extent = {desc.width, desc.height}},
                                   .layerCount = 1,
                                   .colorAttachmentCount = 1,
                                   .pColorAttachments = &color_info,
                                   .pDepthAttachment = desc.depth.has_value() ? &depth_info : nullptr};
        vkCmdBeginRendering(cmd_, &info);
        // Projection matrices already flip Y for Vulkan clip space, so the viewport is the plain render area.
        const VkViewport viewport{.width = static_cast<f32>(desc.width),
                                  .height = static_cast<f32>(desc.height),
                                  .minDepth = 0.0f,
                                  .maxDepth = 1.0f};
        const VkRect2D scissor{.extent = {desc.width, desc.height}};
        vkCmdSetViewport(cmd_, 0, 1, &viewport);
        vkCmdSetScissor(cmd_, 0, 1, &scissor);
    }

    void VulkanCommandList::end_rendering() { vkCmdEndRendering(cmd_); }

    void VulkanCommandList::set_scissor(const Rect& rect) {
        GE_ASSERT(rect.x >= 0 && rect.y >= 0, "set_scissor: negative offset");
        const VkRect2D scissor{.offset = {rect.x, rect.y}, .extent = {rect.width, rect.height}};
        vkCmdSetScissor(cmd_, 0, 1, &scissor);
    }

    void VulkanCommandList::bind_pipeline(PipelineHandle handle) {
        const VulkanPipeline* pipeline = device_.pipeline(handle);
        GE_ASSERT(pipeline != nullptr, "bind_pipeline: stale pipeline handle");
        if (pipeline == nullptr) {
            return;
        }
        vkCmdBindPipeline(cmd_, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline->pipeline);
    }
}  // namespace ge::rhi::vulkan
