# Vulkan backend of the rhi. Vulkan/volk/VMA are PRIVATE: consumers see only rhi interfaces.
ge_add_module(rhi_vulkan
    SOURCES
        src/vk_requirements.cc
        src/vk_device.cc
        src/vma_impl.cc
    PUBLIC_DEPS gengine::rhi
    PRIVATE_DEPS volk::volk GPUOpen::VulkanMemoryAllocator
)
# VMA must fetch Vulkan entry points through volk's loaded pointers (VK_NO_PROTOTYPES), never link them.
target_compile_definitions(gengine_rhi_vulkan PRIVATE VMA_STATIC_VULKAN_FUNCTIONS=0 VMA_DYNAMIC_VULKAN_FUNCTIONS=1
                                                      VMA_VULKAN_VERSION=1003000)
# VMA's implementation is third-party code compiled in our target; keep our warning flags off that one file.
set_source_files_properties(src/vma_impl.cc PROPERTIES COMPILE_OPTIONS "-w")

ge_add_module_tests(rhi_vulkan
    SOURCES
        tests/test_requirements.cc
)

ge_add_module_tests(rhi_vulkan
    SUFFIX gpu
    LABELS gpu
    SOURCES
        tests/test_device.cc
)
if(TARGET gengine_rhi_vulkan_gpu_tests)
    # The GPU tests reach into the backend's private header to provoke a validation error on purpose.
    target_link_libraries(gengine_rhi_vulkan_gpu_tests PRIVATE volk::volk GPUOpen::VulkanMemoryAllocator)
endif()
