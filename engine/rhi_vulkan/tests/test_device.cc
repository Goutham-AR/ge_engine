#include <doctest/doctest.h>

#include <volk.h>

#include <cstdlib>
#include <filesystem>

#include "../src/vk_device.hh"
#include "gengine/rhi_vulkan/vulkan_device.hh"

// GPU tests: need a Vulkan driver (MoltenVK) and the validation layer. Labelled "gpu"; CI skips them.

TEST_CASE("headless device creates and destroys with zero validation errors") {
    const ge::u32 before = ge::rhi::vulkan::process_validation_error_count();
    {
        auto device = ge::rhi::vulkan::create_device({.enable_validation = true});
        REQUIRE_MESSAGE(device.has_value(), (device ? "" : device.error().message));
        (*device)->wait_idle();
        CHECK((*device)->validation_error_count() == 0);
    }
    // Destruction-time errors (leaked objects) are only observable after the device is gone.
    CHECK(ge::rhi::vulkan::process_validation_error_count() == before);
}

TEST_CASE("validation errors are counted") {
    // Proves the callback -> counter wiring without passing an invalid call down to the driver.
    auto device = ge::rhi::vulkan::create_device({.enable_validation = true});
    REQUIRE(device.has_value());
    auto* vk = static_cast<ge::rhi::vulkan::VulkanDevice*>(device->get());
    const VkDebugUtilsMessengerCallbackDataEXT data{.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CALLBACK_DATA_EXT,
                                                    .pMessage = "g_engine test: injected error"};
    vkSubmitDebugUtilsMessageEXT(vk->vk_instance(), VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT,
                                 VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT, &data);
    CHECK(vk->validation_error_count() == 1);
}

TEST_CASE("a leaked object is reported when the device is destroyed") {
    // Proves the validation layer is really active and destruction-time errors reach the process counter.
    // The buffer is valid; only its destruction is skipped on purpose.
    const ge::u32 before = ge::rhi::vulkan::process_validation_error_count();
    {
        auto device = ge::rhi::vulkan::create_device({.enable_validation = true});
        REQUIRE(device.has_value());
        auto* vk = static_cast<ge::rhi::vulkan::VulkanDevice*>(device->get());
        const VkBufferCreateInfo info{
            .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = 256, .usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT};
        VkBuffer leaked = VK_NULL_HANDLE;
        REQUIRE(vkCreateBuffer(vk->vk_device(), &info, nullptr, &leaked) == VK_SUCCESS);
    }
    CHECK(ge::rhi::vulkan::process_validation_error_count() > before);
}

TEST_CASE("the driver can be used without the Vulkan loader") {
    const char* sdk = std::getenv("VULKAN_SDK");
    REQUIRE(sdk != nullptr);
    const std::filesystem::path driver = std::filesystem::path(sdk) / "lib/libMoltenVK.dylib";
    auto device = ge::rhi::vulkan::create_device({.enable_validation = false}, driver);
    REQUIRE_MESSAGE(device.has_value(), (device ? "" : device.error().message));
    const auto buffer = (*device)->create_buffer({.size = 256, .usage = ge::rhi::BufferUsage::Storage});
    CHECK(buffer.has_value());
    CHECK((*device)->destroy(*buffer));
}

TEST_CASE("a missing or wrong driver library is an error") {
    const auto missing = ge::rhi::vulkan::create_device({.enable_validation = false}, "/no/such/driver.dylib");
    REQUIRE_FALSE(missing.has_value());
    CHECK(missing.error().message.contains("/no/such/driver.dylib"));
}
