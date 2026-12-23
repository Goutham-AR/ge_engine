#include "gengine/rhi_vulkan/requirements.hh"

#include <algorithm>
#include <array>
#include <utility>

namespace ge::rhi::vulkan {
    std::vector<std::string> missing_requirements(const DeviceFeatures& f) {
        const std::array<std::pair<bool, const char*>, 13> checks = {{
            {f.api_1_3, "apiVersion 1.3"},
            {f.has_swapchain_extension, "VK_KHR_swapchain"},
            {f.dynamic_rendering, "dynamicRendering"},
            {f.synchronization2, "synchronization2"},
            {f.descriptor_indexing, "descriptorIndexing"},
            {f.runtime_descriptor_array, "runtimeDescriptorArray"},
            {f.descriptor_binding_partially_bound, "descriptorBindingPartiallyBound"},
            {f.sampled_image_update_after_bind, "descriptorBindingSampledImageUpdateAfterBind"},
            {f.storage_buffer_update_after_bind, "descriptorBindingStorageBufferUpdateAfterBind"},
            {f.variable_descriptor_count, "descriptorBindingVariableDescriptorCount"},
            {f.sampled_image_array_non_uniform_indexing, "shaderSampledImageArrayNonUniformIndexing"},
            {f.storage_buffer_array_non_uniform_indexing, "shaderStorageBufferArrayNonUniformIndexing"},
            {f.shader_draw_parameters, "shaderDrawParameters"},
        }};
        std::vector<std::string> missing;
        for (const auto& [ok, name] : checks) {
            if (!ok) {
                missing.emplace_back(name);
            }
        }
        return missing;
    }

    BindlessCounts fit_bindless_counts(BindlessCounts desired, u32 max_per_set_descriptors) {
        const u64 total = u64{desired.textures} + desired.buffers + desired.samplers;
        if (total <= max_per_set_descriptors) {
            return desired;
        }
        const u32 samplers = std::min(desired.samplers, max_per_set_descriptors);
        const u32 half = (max_per_set_descriptors - samplers) / 2;
        return {.textures = std::min(desired.textures, half),
                .buffers = std::min(desired.buffers, half),
                .samplers = samplers};
    }
}  // namespace ge::rhi::vulkan
