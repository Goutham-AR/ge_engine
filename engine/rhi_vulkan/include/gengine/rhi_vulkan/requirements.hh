#pragma once

#include <string>
#include <vector>

#include "gengine/core/types.hh"

namespace ge::rhi::vulkan {
    // Vulkan capabilities the engine requires, as plain bools so the check is testable without a GPU.
    struct DeviceFeatures {
        bool api_1_3 = false;
        bool has_swapchain_extension = false;
        bool dynamic_rendering = false;
        bool synchronization2 = false;
        bool descriptor_indexing = false;
        bool runtime_descriptor_array = false;
        bool descriptor_binding_partially_bound = false;
        bool sampled_image_update_after_bind = false;
        bool storage_buffer_update_after_bind = false;
        bool variable_descriptor_count = false;
        bool sampled_image_array_non_uniform_indexing = false;
        bool storage_buffer_array_non_uniform_indexing = false;
        bool shader_draw_parameters = false;  // Vulkan 1.1; Slang's SV_VertexID needs it
    };

    // Names (Vulkan spelling) of every required capability that is missing; empty means the device qualifies.
    [[nodiscard]] std::vector<std::string> missing_requirements(const DeviceFeatures& features);

    // Descriptor counts of the global bindless set.
    struct BindlessCounts {
        u32 textures = 0;
        u32 buffers = 0;
        u32 samplers = 0;
        bool operator==(const BindlessCounts&) const = default;
    };

    // Shrinks `desired` so the whole set fits `max_per_set_descriptors` (VkPhysicalDeviceVulkan11Properties):
    // samplers are kept (they are few), the remaining budget is split evenly between textures and buffers.
    [[nodiscard]] BindlessCounts fit_bindless_counts(BindlessCounts desired, u32 max_per_set_descriptors);
}  // namespace ge::rhi::vulkan
