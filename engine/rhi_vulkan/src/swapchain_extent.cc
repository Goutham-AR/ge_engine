#include "gengine/rhi_vulkan/swapchain_extent.hh"

#include <algorithm>

namespace ge::rhi::vulkan {
    std::optional<Extent> compute_swapchain_extent(u32 fb_width, u32 fb_height, Extent min, Extent max,
                                                   std::optional<Extent> current) {
        if (fb_width == 0 || fb_height == 0) {
            return std::nullopt;
        }
        if (current.has_value()) {
            return current;
        }
        return Extent{.width = std::clamp(fb_width, min.width, std::max(min.width, max.width)),
                      .height = std::clamp(fb_height, min.height, std::max(min.height, max.height))};
    }
}  // namespace ge::rhi::vulkan
