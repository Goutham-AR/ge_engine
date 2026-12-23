#include <doctest/doctest.h>

#include <string>
#include <vector>

#include "gengine/rhi_vulkan/requirements.hh"

namespace {
    ge::rhi::vulkan::DeviceFeatures all_present() {
        return ge::rhi::vulkan::DeviceFeatures{
            .api_1_3 = true,
            .has_swapchain_extension = true,
            .dynamic_rendering = true,
            .synchronization2 = true,
            .descriptor_indexing = true,
            .runtime_descriptor_array = true,
            .descriptor_binding_partially_bound = true,
            .sampled_image_update_after_bind = true,
            .storage_buffer_update_after_bind = true,
            .variable_descriptor_count = true,
            .sampled_image_array_non_uniform_indexing = true,
            .storage_buffer_array_non_uniform_indexing = true,
            .shader_draw_parameters = true,
        };
    }
}  // namespace

TEST_CASE("all features present means nothing missing") {
    CHECK(ge::rhi::vulkan::missing_requirements(all_present()).empty());
}

TEST_CASE("missing dynamicRendering is reported by name") {
    auto features = all_present();
    features.dynamic_rendering = false;
    CHECK(ge::rhi::vulkan::missing_requirements(features) == std::vector<std::string>{"dynamicRendering"});
}

TEST_CASE("every missing requirement is reported") {
    CHECK(ge::rhi::vulkan::missing_requirements(ge::rhi::vulkan::DeviceFeatures{}).size() == 13);
}

TEST_CASE("missing shaderDrawParameters is reported by name") {
    // Slang's SV_VertexID lowers to the SPIR-V DrawParameters capability.
    auto features = all_present();
    features.shader_draw_parameters = false;
    CHECK(ge::rhi::vulkan::missing_requirements(features) == std::vector<std::string>{"shaderDrawParameters"});
}

TEST_CASE("bindless counts that fit the per-set limit are unchanged") {
    const ge::rhi::vulkan::BindlessCounts desired{.textures = 100, .buffers = 100, .samplers = 16};
    CHECK(ge::rhi::vulkan::fit_bindless_counts(desired, 1000) == desired);
}

TEST_CASE("bindless counts are shrunk to the per-set limit, samplers kept") {
    // MoltenVK on Apple M4 reports maxPerSetDescriptors = 1212.
    const auto fitted = ge::rhi::vulkan::fit_bindless_counts({.textures = 4096, .buffers = 4096, .samplers = 64}, 1212);
    CHECK(fitted.samplers == 64);
    CHECK(fitted.textures == 574);
    CHECK(fitted.buffers == 574);
    CHECK(fitted.textures + fitted.buffers + fitted.samplers <= 1212);
}
