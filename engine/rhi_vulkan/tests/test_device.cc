#include <doctest/doctest.h>

#include <volk.h>

#include "../src/vk_device.hh"
#include "gengine/rhi_vulkan/vulkan_device.hh"

// GPU tests: need a Vulkan driver (MoltenVK) and the validation layer. Labelled "gpu"; CI skips them.

TEST_CASE("headless device creates with zero validation errors") {
    auto device = ge::rhi::vulkan::create_device({.enable_validation = true});
    REQUIRE_MESSAGE(device.has_value(), (device ? "" : device.error().message));
    (*device)->wait_idle();
    CHECK((*device)->validation_error_count() == 0);
}

TEST_CASE("validation errors are counted") {
    // Proves the gate works: a deliberately invalid call must raise the counter, or "0 errors" means nothing.
    auto device = ge::rhi::vulkan::create_device({.enable_validation = true});
    REQUIRE(device.has_value());
    auto* vk = static_cast<ge::rhi::vulkan::VulkanDevice*>(device->get());

    const VkBufferCreateInfo invalid{.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
                                     .size = 0,  // VUID-VkBufferCreateInfo-size-00912: size must be > 0
                                     .usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT};
    VkBuffer buffer = VK_NULL_HANDLE;
    vkCreateBuffer(vk->vk_device(), &invalid, nullptr, &buffer);
    if (buffer != VK_NULL_HANDLE) {
        vkDestroyBuffer(vk->vk_device(), buffer, nullptr);
    }
    CHECK(vk->validation_error_count() >= 1);
}
