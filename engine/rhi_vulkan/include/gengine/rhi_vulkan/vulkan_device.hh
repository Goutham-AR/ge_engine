#pragma once

#include <memory>

#include "gengine/core/error.hh"
#include "gengine/rhi/device.hh"

namespace ge::rhi::vulkan {
    // Creates the Vulkan backend. Unsupported if the loader, validation layer (when requested) or a required
    // feature is missing; the error message names what is missing. Prefers the MoltenVK driver when several
    // qualify.
    Result<std::unique_ptr<Device>> create_device(const DeviceDesc& desc);
}  // namespace ge::rhi::vulkan
