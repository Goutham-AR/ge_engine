# Vulkan toolchain: the LunarG SDK provides the loader, MoltenVK, validation layers and slangc.
set(GE_VULKAN_SDK_VERSION "1.4.370.0")

if(NOT DEFINED ENV{VULKAN_SDK})
    message(FATAL_ERROR
        "VULKAN_SDK is not set. Install the LunarG Vulkan SDK ${GE_VULKAN_SDK_VERSION} and source its "
        "setup-env.sh (see M3 plan, Task 1).")
endif()

find_program(GE_SLANGC slangc HINTS "$ENV{VULKAN_SDK}/bin" NO_DEFAULT_PATH)
if(NOT GE_SLANGC)
    message(FATAL_ERROR "slangc not found in $ENV{VULKAN_SDK}/bin (Vulkan SDK ${GE_VULKAN_SDK_VERSION} expected).")
endif()
message(STATUS "Vulkan SDK: $ENV{VULKAN_SDK}, slangc: ${GE_SLANGC}")
