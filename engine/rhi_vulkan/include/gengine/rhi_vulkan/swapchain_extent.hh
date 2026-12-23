#pragma once

#include <optional>

#include "gengine/core/types.hh"

namespace ge::rhi::vulkan {
    struct Extent {
        u32 width = 0;
        u32 height = 0;
        friend bool operator==(Extent, Extent) = default;
    };

    // Swapchain size for a framebuffer of fb_width x fb_height. nullopt when either is 0 (minimized: skip the
    // frame). Otherwise the surface's current extent when it defines one, else the framebuffer size clamped to
    // [min, max].
    [[nodiscard]] std::optional<Extent> compute_swapchain_extent(u32 fb_width, u32 fb_height, Extent min, Extent max,
                                                                 std::optional<Extent> current);
}  // namespace ge::rhi::vulkan
