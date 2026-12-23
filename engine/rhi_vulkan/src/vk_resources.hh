#pragma once

// Private to rhi_vulkan: the Vulkan objects behind rhi handles, and rhi-enum → Vulkan mappings.

#include <volk.h>

#include <vk_mem_alloc.h>

#include "gengine/core/types.hh"
#include "gengine/rhi/types.hh"

namespace ge::rhi::vulkan {
    inline constexpr u32 kNoBindlessIndex = ~0u;

    struct VulkanBuffer {
        VkBuffer buffer = VK_NULL_HANDLE;
        VmaAllocation allocation = VK_NULL_HANDLE;
        u64 size = 0;
        std::byte* mapped = nullptr;  // persistently mapped when CPU-visible
        MemoryUsage memory = MemoryUsage::GpuOnly;
        u32 bindless = kNoBindlessIndex;
    };

    struct VulkanTexture {
        VkImage image = VK_NULL_HANDLE;
        VmaAllocation allocation = VK_NULL_HANDLE;  // null for images the device does not own (swapchain)
        VkImageView view = VK_NULL_HANDLE;
        VkFormat format = VK_FORMAT_UNDEFINED;
        VkImageAspectFlags aspect = VK_IMAGE_ASPECT_COLOR_BIT;
        u32 width = 0;
        u32 height = 0;
        u32 bindless = kNoBindlessIndex;
    };

    struct VulkanSampler {
        VkSampler sampler = VK_NULL_HANDLE;
        u32 bindless = kNoBindlessIndex;
    };

    struct VulkanPipeline {
        VkPipeline pipeline = VK_NULL_HANDLE;
    };

    struct StateInfo {
        VkImageLayout layout;
        VkPipelineStageFlags2 stages;
        VkAccessFlags2 access;
    };

    [[nodiscard]] StateInfo state_info(TextureState state);
    [[nodiscard]] VkFormat to_vk_format(Format format);
    [[nodiscard]] Format from_vk_format(VkFormat format);
    [[nodiscard]] u32 bytes_per_pixel(Format format);
}  // namespace ge::rhi::vulkan
