# Vulkan backend of the rhi. Vulkan/volk/VMA are PRIVATE: consumers see only rhi interfaces.
ge_add_module(rhi_vulkan
    SOURCES
        src/vk_requirements.cc
        src/vk_device.cc
        src/vk_resources.cc
        src/vk_command_list.cc
        src/vk_swapchain.cc
        src/vk_pipeline.cc
        src/swapchain_extent.cc
        src/vma_impl.cc
    PUBLIC_DEPS gengine::rhi
    PRIVATE_DEPS volk::volk GPUOpen::VulkanMemoryAllocator
)
# VMA's implementation is third-party code compiled in our target; keep our warning flags off that one file.
set_source_files_properties(src/vma_impl.cc PROPERTIES COMPILE_OPTIONS "-w")

ge_add_module_tests(rhi_vulkan
    SOURCES
        tests/test_requirements.cc
        tests/test_bindless_slots.cc
        tests/test_swapchain_extent.cc
)

ge_add_module_tests(rhi_vulkan
    SUFFIX gpu
    LABELS gpu
    SOURCES
        tests/test_device.cc
        tests/test_resources.cc
        tests/test_pipeline.cc
)
if(TARGET gengine_rhi_vulkan_gpu_tests)
    # The GPU tests reach into the backend's private header to provoke a validation error on purpose.
    target_link_libraries(gengine_rhi_vulkan_gpu_tests PRIVATE volk::volk GPUOpen::VulkanMemoryAllocator)
    ge_add_shaders(gengine_rhi_vulkan_gpu_tests SOURCES tests/shaders/test_triangle.slang)
    target_compile_definitions(gengine_rhi_vulkan_gpu_tests
        PRIVATE GE_TEST_SHADER_DIR="$<TARGET_FILE_DIR:gengine_rhi_vulkan_gpu_tests>/shaders")
endif()
