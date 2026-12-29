#pragma once

#include <filesystem>
#include <memory>

#include "gengine/core/error.hh"
#include "gengine/rhi/device.hh"

namespace ge::rhi::vulkan {
    // Creates the Vulkan backend. Unsupported if the loader, validation layer (when requested) or a required
    // feature is missing; the error message names what is missing. Prefers the MoltenVK driver when several
    // qualify.
    // driver is a Vulkan driver library to use directly, such as the libMoltenVK.dylib inside a packaged game; then no
    // Vulkan loader needs to be installed, but there are no validation layers. Empty: use the installed loader. The
    // choice is process-wide: do not mix both while devices exist.
    Result<std::unique_ptr<Device>> create_device(const DeviceDesc& desc, const std::filesystem::path& driver = {});
}  // namespace ge::rhi::vulkan
