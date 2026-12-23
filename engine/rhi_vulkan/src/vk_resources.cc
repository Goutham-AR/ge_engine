// VulkanDevice: buffers, textures, samplers and their bindless descriptors.

#include <cstring>

#include "vk_command_list.hh"
#include "vk_device.hh"

namespace ge::rhi::vulkan {
    namespace {
        std::unexpected<Error> vk_error(std::string_view what, VkResult result) {
            return make_error(ErrorCode::PlatformError, "{} failed (VkResult {})", what, static_cast<int>(result));
        }

        VkBufferUsageFlags to_vk_buffer_usage(BufferUsage usage) {
            // Transfers are always allowed: uploads and readbacks copy through staging buffers.
            VkBufferUsageFlags flags = VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
            if (has_flag(usage, BufferUsage::Storage)) {
                flags |= VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
            }
            if (has_flag(usage, BufferUsage::Index)) {
                flags |= VK_BUFFER_USAGE_INDEX_BUFFER_BIT;
            }
            return flags;
        }

        VkImageUsageFlags to_vk_image_usage(TextureUsage usage) {
            VkImageUsageFlags flags = 0;
            if (has_flag(usage, TextureUsage::Sampled)) {
                flags |= VK_IMAGE_USAGE_SAMPLED_BIT;
            }
            if (has_flag(usage, TextureUsage::ColorAttachment)) {
                flags |= VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
            }
            if (has_flag(usage, TextureUsage::DepthAttachment)) {
                flags |= VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
            }
            if (has_flag(usage, TextureUsage::TransferDst)) {
                flags |= VK_IMAGE_USAGE_TRANSFER_DST_BIT;
            }
            if (has_flag(usage, TextureUsage::TransferSrc)) {
                flags |= VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
            }
            return flags;
        }
    }  // namespace

    StateInfo state_info(TextureState state) {
        switch (state) {
            case TextureState::Undefined:
                // Discards the contents, but earlier writes (a depth buffer shared by frames in flight) must still
                // be ordered before the layout transition's own write: a write-after-write needs MEMORY_WRITE here.
                return {VK_IMAGE_LAYOUT_UNDEFINED, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_WRITE_BIT};
            case TextureState::TransferDst:
                return {VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,
                        VK_ACCESS_2_TRANSFER_WRITE_BIT};
            case TextureState::ShaderRead:
                return {VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                        VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT |
                            VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
                        VK_ACCESS_2_SHADER_SAMPLED_READ_BIT};
            case TextureState::ColorAttachment:
                return {VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                        VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT};
            case TextureState::DepthAttachment:
                // DEPTH_STENCIL_* is valid for depth-only formats without the separateDepthStencilLayouts feature.
                return {VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
                        VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT,
                        VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT};
            case TextureState::TransferSrc:
                return {VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,
                        VK_ACCESS_2_TRANSFER_READ_BIT};
            case TextureState::Present:
                // Presentation is ordered by semaphores; ALL_COMMANDS keeps the barrier in that dependency chain.
                return {VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_NONE};
        }
        return {VK_IMAGE_LAYOUT_UNDEFINED, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_NONE};
    }

    VkFormat to_vk_format(Format format) {
        switch (format) {
            case Format::Undefined:
                return VK_FORMAT_UNDEFINED;
            case Format::RGBA8Unorm:
                return VK_FORMAT_R8G8B8A8_UNORM;
            case Format::RGBA8Srgb:
                return VK_FORMAT_R8G8B8A8_SRGB;
            case Format::BGRA8Srgb:
                return VK_FORMAT_B8G8R8A8_SRGB;
            case Format::BGRA8Unorm:
                return VK_FORMAT_B8G8R8A8_UNORM;
            case Format::D32Float:
                return VK_FORMAT_D32_SFLOAT;
        }
        return VK_FORMAT_UNDEFINED;
    }

    Format from_vk_format(VkFormat format) {
        switch (format) {
            case VK_FORMAT_R8G8B8A8_UNORM:
                return Format::RGBA8Unorm;
            case VK_FORMAT_R8G8B8A8_SRGB:
                return Format::RGBA8Srgb;
            case VK_FORMAT_B8G8R8A8_SRGB:
                return Format::BGRA8Srgb;
            case VK_FORMAT_B8G8R8A8_UNORM:
                return Format::BGRA8Unorm;
            case VK_FORMAT_D32_SFLOAT:
                return Format::D32Float;
            default:
                return Format::Undefined;
        }
    }

    u32 bytes_per_pixel(Format format) { return format == Format::Undefined ? 0 : 4; }

    void VulkanDevice::set_debug_name(VkObjectType type, u64 handle, const std::string& name) const {
        if (messenger_ == VK_NULL_HANDLE || name.empty()) {
            return;  // debug utils is only enabled together with validation
        }
        const VkDebugUtilsObjectNameInfoEXT info{.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_OBJECT_NAME_INFO_EXT,
                                                 .objectType = type,
                                                 .objectHandle = handle,
                                                 .pObjectName = name.c_str()};
        vkSetDebugUtilsObjectNameEXT(device_, &info);
    }

    void VulkanDevice::write_storage_buffer_descriptor(const VulkanBuffer& buffer) const {
        const VkDescriptorBufferInfo info{.buffer = buffer.buffer, .offset = 0, .range = VK_WHOLE_SIZE};
        const VkWriteDescriptorSet write{.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
                                         .dstSet = bindless_set_,
                                         .dstBinding = kBindingBuffers,
                                         .dstArrayElement = buffer.bindless,
                                         .descriptorCount = 1,
                                         .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                                         .pBufferInfo = &info};
        vkUpdateDescriptorSets(device_, 1, &write, 0, nullptr);
    }

    void VulkanDevice::write_texture_descriptor(const VulkanTexture& texture) const {
        const VkDescriptorImageInfo info{.imageView = texture.view,
                                         .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        const VkWriteDescriptorSet write{.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
                                         .dstSet = bindless_set_,
                                         .dstBinding = kBindingTextures,
                                         .dstArrayElement = texture.bindless,
                                         .descriptorCount = 1,
                                         .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,
                                         .pImageInfo = &info};
        vkUpdateDescriptorSets(device_, 1, &write, 0, nullptr);
    }

    void VulkanDevice::write_sampler_descriptor(const VulkanSampler& sampler) const {
        const VkDescriptorImageInfo info{.sampler = sampler.sampler};
        const VkWriteDescriptorSet write{.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
                                         .dstSet = bindless_set_,
                                         .dstBinding = kBindingSamplers,
                                         .dstArrayElement = sampler.bindless,
                                         .descriptorCount = 1,
                                         .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER,
                                         .pImageInfo = &info};
        vkUpdateDescriptorSets(device_, 1, &write, 0, nullptr);
    }

    Result<VulkanBuffer> VulkanDevice::allocate_buffer(u64 size, VkBufferUsageFlags usage, MemoryUsage memory) {
        const VkBufferCreateInfo info{.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = size, .usage = usage};
        VmaAllocationCreateInfo alloc{.usage = VMA_MEMORY_USAGE_AUTO};
        if (memory == MemoryUsage::CpuToGpu) {
            alloc.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT;
        } else if (memory == MemoryUsage::GpuToCpu) {
            alloc.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT;
        }
        VulkanBuffer out{.size = size, .memory = memory};
        VmaAllocationInfo alloc_info{};
        if (const VkResult result =
                vmaCreateBuffer(allocator_, &info, &alloc, &out.buffer, &out.allocation, &alloc_info);
            result != VK_SUCCESS) {
            return vk_error("vmaCreateBuffer", result);
        }
        out.mapped = static_cast<std::byte*>(alloc_info.pMappedData);
        return out;
    }

    Result<BufferHandle> VulkanDevice::create_buffer(const BufferDesc& desc) {
        if (desc.size == 0) {
            return make_error(ErrorCode::InvalidArgument, "create_buffer: size must be > 0");
        }
        auto buffer = allocate_buffer(desc.size, to_vk_buffer_usage(desc.usage), desc.memory);
        if (!buffer) {
            return std::unexpected(buffer.error());
        }
        if (has_flag(desc.usage, BufferUsage::Storage)) {
            const auto slot = buffer_slots_.allocate();
            if (!slot) {
                vmaDestroyBuffer(allocator_, buffer->buffer, buffer->allocation);
                return make_error(ErrorCode::Unsupported, "create_buffer: bindless buffer table is full ({})",
                                  bindless_counts_.buffers);
            }
            buffer->bindless = *slot;
            write_storage_buffer_descriptor(*buffer);
        }
        set_debug_name(VK_OBJECT_TYPE_BUFFER, reinterpret_cast<u64>(buffer->buffer), desc.debug_name);
        return buffers_.insert(*buffer);
    }

    Result<void> VulkanDevice::upload_buffer(BufferHandle handle, std::span<const std::byte> data, u64 offset) {
        const VulkanBuffer* buffer = buffers_.get(handle);
        if (buffer == nullptr) {
            return make_error(ErrorCode::InvalidArgument, "upload_buffer: stale or invalid buffer handle");
        }
        if (offset > buffer->size || data.size() > buffer->size - offset) {
            return make_error(ErrorCode::InvalidArgument, "upload_buffer: {} bytes at offset {} exceed buffer size {}",
                              data.size(), offset, buffer->size);
        }
        if (data.empty()) {
            return {};
        }
        if (buffer->mapped != nullptr) {
            std::memcpy(buffer->mapped + offset, data.data(), data.size());
            vmaFlushAllocation(allocator_, buffer->allocation, offset, data.size());
            return {};
        }

        auto staging = allocate_buffer(data.size(), VK_BUFFER_USAGE_TRANSFER_SRC_BIT, MemoryUsage::CpuToGpu);
        if (!staging) {
            return std::unexpected(staging.error());
        }
        std::memcpy(staging->mapped, data.data(), data.size());
        vmaFlushAllocation(allocator_, staging->allocation, 0, data.size());
        const VkBuffer dst = buffer->buffer;
        auto submitted = submit_immediate([&](CommandList& cmd) {
            const VkBufferCopy region{.srcOffset = 0, .dstOffset = offset, .size = data.size()};
            vkCmdCopyBuffer(static_cast<VulkanCommandList&>(cmd).vk_command_buffer(), staging->buffer, dst, 1, &region);
        });
        vmaDestroyBuffer(allocator_, staging->buffer, staging->allocation);  // submit_immediate waited on the GPU
        return submitted;
    }

    Result<std::span<std::byte>> VulkanDevice::mapped(BufferHandle handle) {
        const VulkanBuffer* buffer = buffers_.get(handle);
        if (buffer == nullptr) {
            return make_error(ErrorCode::InvalidArgument, "mapped: stale or invalid buffer handle");
        }
        if (buffer->mapped == nullptr) {
            return make_error(ErrorCode::InvalidArgument, "mapped: buffer is GpuOnly, not CPU-visible");
        }
        // Make GPU writes visible on non-coherent memory before the caller reads.
        vmaInvalidateAllocation(allocator_, buffer->allocation, 0, VK_WHOLE_SIZE);
        return std::span<std::byte>(buffer->mapped, buffer->size);
    }

    Result<TextureHandle> VulkanDevice::create_texture(const TextureDesc& desc, std::span<const std::byte> initial) {
        if (desc.width == 0 || desc.height == 0) {
            return make_error(ErrorCode::InvalidArgument, "create_texture: size must be positive, got {}x{}",
                              desc.width, desc.height);
        }
        const bool depth = desc.format == Format::D32Float;
        if (!initial.empty()) {
            const u64 expected = u64{desc.width} * desc.height * bytes_per_pixel(desc.format);
            if (depth || initial.size() != expected) {
                return make_error(ErrorCode::InvalidArgument,
                                  "create_texture: initial data is {} bytes, expected {} (colour formats only)",
                                  initial.size(), expected);
            }
        }

        VkImageUsageFlags usage = to_vk_image_usage(desc.usage);
        if (!initial.empty()) {
            usage |= VK_IMAGE_USAGE_TRANSFER_DST_BIT;
        }
        VulkanTexture texture{.format = to_vk_format(desc.format),
                              .aspect = depth ? VkImageAspectFlags{VK_IMAGE_ASPECT_DEPTH_BIT}
                                              : VkImageAspectFlags{VK_IMAGE_ASPECT_COLOR_BIT},
                              .width = desc.width,
                              .height = desc.height};
        const VkImageCreateInfo image_info{.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
                                           .imageType = VK_IMAGE_TYPE_2D,
                                           .format = texture.format,
                                           .extent = {desc.width, desc.height, 1},
                                           .mipLevels = 1,
                                           .arrayLayers = 1,
                                           .samples = VK_SAMPLE_COUNT_1_BIT,
                                           .tiling = VK_IMAGE_TILING_OPTIMAL,
                                           .usage = usage,
                                           .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED};
        const VmaAllocationCreateInfo alloc{.usage = VMA_MEMORY_USAGE_AUTO};
        if (const VkResult result =
                vmaCreateImage(allocator_, &image_info, &alloc, &texture.image, &texture.allocation, nullptr);
            result != VK_SUCCESS) {
            return vk_error("vmaCreateImage", result);
        }
        const VkImageViewCreateInfo view_info{
            .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
            .image = texture.image,
            .viewType = VK_IMAGE_VIEW_TYPE_2D,
            .format = texture.format,
            .subresourceRange = {.aspectMask = texture.aspect, .levelCount = 1, .layerCount = 1}};
        if (const VkResult result = vkCreateImageView(device_, &view_info, nullptr, &texture.view);
            result != VK_SUCCESS) {
            vmaDestroyImage(allocator_, texture.image, texture.allocation);
            return vk_error("vkCreateImageView", result);
        }

        if (has_flag(desc.usage, TextureUsage::Sampled)) {
            const auto slot = texture_slots_.allocate();
            if (!slot) {
                vkDestroyImageView(device_, texture.view, nullptr);
                vmaDestroyImage(allocator_, texture.image, texture.allocation);
                return make_error(ErrorCode::Unsupported, "create_texture: bindless texture table is full ({})",
                                  bindless_counts_.textures);
            }
            texture.bindless = *slot;
            write_texture_descriptor(texture);
        }
        set_debug_name(VK_OBJECT_TYPE_IMAGE, reinterpret_cast<u64>(texture.image), desc.debug_name);
        const TextureHandle handle = textures_.insert(texture);

        if (!initial.empty()) {
            auto staging = allocate_buffer(initial.size(), VK_BUFFER_USAGE_TRANSFER_SRC_BIT, MemoryUsage::CpuToGpu);
            if (!staging) {
                destroy(handle);
                return std::unexpected(staging.error());
            }
            std::memcpy(staging->mapped, initial.data(), initial.size());
            vmaFlushAllocation(allocator_, staging->allocation, 0, initial.size());
            auto submitted = submit_immediate([&](CommandList& cmd) {
                cmd.texture_barrier(handle, TextureState::Undefined, TextureState::TransferDst);
                const VkBufferImageCopy region{
                    .imageSubresource = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .layerCount = 1},
                    .imageExtent = {desc.width, desc.height, 1}};
                vkCmdCopyBufferToImage(static_cast<VulkanCommandList&>(cmd).vk_command_buffer(), staging->buffer,
                                       texture.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
                cmd.texture_barrier(handle, TextureState::TransferDst, TextureState::ShaderRead);
            });
            vmaDestroyBuffer(allocator_, staging->buffer, staging->allocation);
            if (!submitted) {
                destroy(handle);
                return std::unexpected(submitted.error());
            }
        }
        return handle;
    }

    Result<SamplerHandle> VulkanDevice::create_sampler(const SamplerDesc& desc) {
        const VkFilter filter = desc.filter == Filter::Linear ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
        const VkSamplerAddressMode address = desc.address == AddressMode::Repeat
                                                 ? VK_SAMPLER_ADDRESS_MODE_REPEAT
                                                 : VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        const VkSamplerCreateInfo info{.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
                                       .magFilter = filter,
                                       .minFilter = filter,
                                       .mipmapMode = desc.filter == Filter::Linear ? VK_SAMPLER_MIPMAP_MODE_LINEAR
                                                                                   : VK_SAMPLER_MIPMAP_MODE_NEAREST,
                                       .addressModeU = address,
                                       .addressModeV = address,
                                       .addressModeW = address,
                                       .maxLod = VK_LOD_CLAMP_NONE};
        VulkanSampler sampler{};
        if (const VkResult result = vkCreateSampler(device_, &info, nullptr, &sampler.sampler); result != VK_SUCCESS) {
            return vk_error("vkCreateSampler", result);
        }
        const auto slot = sampler_slots_.allocate();
        if (!slot) {
            vkDestroySampler(device_, sampler.sampler, nullptr);
            return make_error(ErrorCode::Unsupported, "create_sampler: bindless sampler table is full ({})",
                              bindless_counts_.samplers);
        }
        sampler.bindless = *slot;
        write_sampler_descriptor(sampler);
        return samplers_.insert(sampler);
    }

    // Destruction is deferred until the GPU has finished the frame that may still use the resource; the bindless
    // slot is only recycled then, so an in-flight frame never sees its descriptor overwritten.
    bool VulkanDevice::destroy(BufferHandle handle) {
        auto buffer = buffers_.remove(handle);
        if (!buffer) {
            return false;
        }
        deletion_queue_.push(frame_index_, [this, b = *buffer] {
            if (b.bindless != kNoBindlessIndex) {
                buffer_slots_.release(b.bindless);
            }
            vmaDestroyBuffer(allocator_, b.buffer, b.allocation);
        });
        return true;
    }

    bool VulkanDevice::destroy(TextureHandle handle) {
        auto texture = textures_.remove(handle);
        if (!texture) {
            return false;
        }
        deletion_queue_.push(frame_index_, [this, t = *texture] {
            if (t.bindless != kNoBindlessIndex) {
                texture_slots_.release(t.bindless);
            }
            vkDestroyImageView(device_, t.view, nullptr);
            if (t.allocation != VK_NULL_HANDLE) {
                vmaDestroyImage(allocator_, t.image, t.allocation);
            }
        });
        return true;
    }

    bool VulkanDevice::destroy(SamplerHandle handle) {
        auto sampler = samplers_.remove(handle);
        if (!sampler) {
            return false;
        }
        deletion_queue_.push(frame_index_, [this, s = *sampler] {
            sampler_slots_.release(s.bindless);
            vkDestroySampler(device_, s.sampler, nullptr);
        });
        return true;
    }

    u32 VulkanDevice::bindless_index(BufferHandle handle) const {
        const VulkanBuffer* buffer = buffers_.get(handle);
        return buffer != nullptr ? buffer->bindless : kNoBindlessIndex;
    }

    u32 VulkanDevice::bindless_index(TextureHandle handle) const {
        const VulkanTexture* texture = textures_.get(handle);
        return texture != nullptr ? texture->bindless : kNoBindlessIndex;
    }

    u32 VulkanDevice::bindless_index(SamplerHandle handle) const {
        const VulkanSampler* sampler = samplers_.get(handle);
        return sampler != nullptr ? sampler->bindless : kNoBindlessIndex;
    }
}  // namespace ge::rhi::vulkan
