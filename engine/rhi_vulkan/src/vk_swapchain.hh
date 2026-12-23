#pragma once

// Private to rhi_vulkan: per-frame and per-swapchain-image Vulkan objects.

#include <volk.h>

#include <array>
#include <vector>

#include "gengine/rhi/handle.hh"
#include "gengine/rhi_vulkan/swapchain_extent.hh"

namespace ge::rhi::vulkan {
    inline constexpr u32 kFramesInFlight = 2;

    // One per frame in flight: recording a frame only waits for the frame kFramesInFlight back.
    struct FrameSlot {
        VkCommandPool pool = VK_NULL_HANDLE;
        VkCommandBuffer cmd = VK_NULL_HANDLE;
        VkFence fence = VK_NULL_HANDLE;  // signalled when this slot's last submission finished
        VkSemaphore image_acquired = VK_NULL_HANDLE;
    };

    struct SwapchainState {
        VkSurfaceKHR surface = VK_NULL_HANDLE;
        VkSwapchainKHR swapchain = VK_NULL_HANDLE;
        VkFormat format = VK_FORMAT_UNDEFINED;
        Extent extent{};
        Extent framebuffer{};                      // size the swapchain was last built for
        std::vector<TextureHandle> images;         // registered in the texture pool, not device-owned
        std::vector<VkSemaphore> render_finished;  // per image: present waits on the image's own semaphore
        std::array<FrameSlot, kFramesInFlight> frames{};
        u32 image_index = 0;
        bool dirty = true;  // recreate before the next acquire (resize, OUT_OF_DATE, SUBOPTIMAL)
        bool vsync = true;
    };
}  // namespace ge::rhi::vulkan
