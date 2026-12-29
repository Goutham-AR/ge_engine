# --- GLFW: build only the library, skip examples/tests/docs/install ---
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS    OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_DOCS     OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL        OFF CACHE BOOL "" FORCE)
add_subdirectory(glfw)

# --- doctest: single header, so we define our own INTERFACE target instead of
# --- running its CMakeLists (avoids old cmake_minimum_required issues).
if(GE_BUILD_TESTS)
    add_library(doctest INTERFACE)
    target_include_directories(doctest SYSTEM INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/doctest)
    add_library(doctest::doctest ALIAS doctest)

    # Shared doctest main so each module's test executable only lists its own test files.
    add_library(gengine_test_main STATIC ${CMAKE_SOURCE_DIR}/engine/test_support/doctest_main.cc)
    target_link_libraries(gengine_test_main PUBLIC doctest::doctest)
endif()

# --- Tracy: third-party profiler client. Our warning flags are deliberately not applied to it.
set(TRACY_ENABLE ${GE_ENABLE_PROFILING} CACHE BOOL "" FORCE)
set(TRACY_ON_DEMAND ON CACHE BOOL "" FORCE)
add_subdirectory(tracy)
# Make Tracy's headers SYSTEM for consumers so -Werror/-Wconversion in our code is not triggered by them.
get_target_property(_tracy_inc TracyClient INTERFACE_INCLUDE_DIRECTORIES)
if(_tracy_inc)
    set_target_properties(TracyClient PROPERTIES INTERFACE_SYSTEM_INCLUDE_DIRECTORIES "${_tracy_inc}")
endif()
# Tracy's own sources use sprintf (deprecated on macOS); silence that for the third-party target only.
target_compile_options(TracyClient PRIVATE -Wno-deprecated-declarations)

# --- Vulkan: headers, volk (meta-loader, so we never link libvulkan directly) and VMA.
add_subdirectory(Vulkan-Headers)  # defines Vulkan::Headers
# Make the Vulkan headers SYSTEM for consumers, like Tracy's, so our warning flags never apply to them.
get_target_property(_vk_inc Vulkan-Headers INTERFACE_INCLUDE_DIRECTORIES)
if(_vk_inc)
    set_target_properties(Vulkan-Headers PROPERTIES INTERFACE_SYSTEM_INCLUDE_DIRECTORIES "${_vk_inc}")
endif()

add_library(ge_volk STATIC ${CMAKE_CURRENT_SOURCE_DIR}/volk/volk.c)
target_include_directories(ge_volk SYSTEM PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/volk)
target_link_libraries(ge_volk PUBLIC Vulkan::Headers)
target_compile_definitions(ge_volk PUBLIC VK_NO_PROTOTYPES)
if(APPLE)
    target_compile_definitions(ge_volk PUBLIC VK_USE_PLATFORM_METAL_EXT)
endif()
add_library(volk::volk ALIAS ge_volk)

add_library(ge_vma INTERFACE)
target_include_directories(ge_vma SYSTEM INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/VulkanMemoryAllocator/include)
target_link_libraries(ge_vma INTERFACE Vulkan::Headers)
add_library(GPUOpen::VulkanMemoryAllocator ALIAS ge_vma)
# VMA config must be identical in every TU that includes vk_mem_alloc.h, so it lives on the INTERFACE target.
# Entry points come from volk's loaded pointers (VK_NO_PROTOTYPES): never linked statically.
target_compile_definitions(ge_vma INTERFACE VMA_STATIC_VULKAN_FUNCTIONS=0 VMA_DYNAMIC_VULKAN_FUNCTIONS=1
                                            VMA_VULKAN_VERSION=1003000)

# --- Asset importers (used only by tools/asset_cooker). Implementation TUs are C files compiled with -w:
# --- third-party code is kept out of our warning flags and clang-tidy.
add_library(ge_cgltf STATIC ${CMAKE_CURRENT_SOURCE_DIR}/ge_impl/cgltf_impl.c)
target_include_directories(ge_cgltf SYSTEM PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/cgltf)
target_compile_options(ge_cgltf PRIVATE -w)
add_library(cgltf::cgltf ALIAS ge_cgltf)

add_library(ge_stb_image STATIC ${CMAKE_CURRENT_SOURCE_DIR}/ge_impl/stb_image_impl.c)
target_include_directories(ge_stb_image SYSTEM PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/stb)
target_compile_options(ge_stb_image PRIVATE -w)

add_library(ge_stb_image_write STATIC ${CMAKE_CURRENT_SOURCE_DIR}/ge_impl/stb_image_write_impl.c)
target_include_directories(ge_stb_image_write SYSTEM PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/stb)
target_compile_options(ge_stb_image_write PRIVATE -w)

# --- QuickJS-ng: the JavaScript engine, used only by engine/scripting. Its libc bindings (files, processes) are left out.
add_library(ge_quickjs STATIC
    quickjs-ng/dtoa.c
    quickjs-ng/libregexp.c
    quickjs-ng/libunicode.c
    quickjs-ng/quickjs.c)
target_include_directories(ge_quickjs SYSTEM PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/quickjs-ng)
target_compile_definitions(ge_quickjs PRIVATE _GNU_SOURCE)
target_compile_options(ge_quickjs PRIVATE -w)

# --- Dear ImGui (docking branch), used only by editor/. No backends: the editor draws through the engine's RHI.
if(GE_BUILD_EDITOR)
    add_library(ge_imgui STATIC
        imgui/imgui.cpp
        imgui/imgui_demo.cpp
        imgui/imgui_draw.cpp
        imgui/imgui_tables.cpp
        imgui/imgui_widgets.cpp
        imgui/misc/cpp/imgui_stdlib.cpp)
    target_include_directories(ge_imgui SYSTEM PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/imgui
        ${CMAKE_CURRENT_SOURCE_DIR}/imgui/misc/cpp)
    target_compile_definitions(ge_imgui PUBLIC IMGUI_DISABLE_OBSOLETE_FUNCTIONS)
    target_compile_options(ge_imgui PRIVATE -w)
endif()
