#include <doctest/doctest.h>

#include <optional>

#include "gengine/rhi_vulkan/swapchain_extent.hh"

using ge::rhi::vulkan::compute_swapchain_extent;
using ge::rhi::vulkan::Extent;

namespace {
    constexpr Extent kMin{.width = 1, .height = 1};
    constexpr Extent kMax{.width = 4096, .height = 4096};
}  // namespace

TEST_CASE("zero framebuffer size skips the frame") {
    CHECK_FALSE(compute_swapchain_extent(0, 720, kMin, kMax, std::nullopt).has_value());
    CHECK_FALSE(compute_swapchain_extent(1280, 0, kMin, kMax, std::nullopt).has_value());
    // Minimized windows report 0 even when the surface claims a current extent.
    CHECK_FALSE(compute_swapchain_extent(0, 0, kMin, kMax, Extent{.width = 800, .height = 600}).has_value());
}

TEST_CASE("extent is clamped to surface limits") {
    CHECK(compute_swapchain_extent(8000, 200, kMin, kMax, std::nullopt) == Extent{.width = 4096, .height = 200});
    CHECK(compute_swapchain_extent(1280, 720, Extent{.width = 1300, .height = 800}, kMax, std::nullopt) ==
          Extent{.width = 1300, .height = 800});
}

TEST_CASE("defined current extent wins") {
    CHECK(compute_swapchain_extent(1280, 720, kMin, kMax, Extent{.width = 2560, .height = 1440}) ==
          Extent{.width = 2560, .height = 1440});
}
