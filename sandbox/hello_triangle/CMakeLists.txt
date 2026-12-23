add_executable(hello_triangle main.cc)
target_link_libraries(hello_triangle PRIVATE gengine::runtime gengine::rhi_vulkan)
ge_target_options(hello_triangle)
ge_add_shaders(hello_triangle SOURCES triangle.slang)
# Sandbox only: shaders are found next to the executable. The asset system replaces this in a later milestone.
target_compile_definitions(hello_triangle PRIVATE GE_SHADER_DIR="$<TARGET_FILE_DIR:hello_triangle>/shaders")
