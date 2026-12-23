add_executable(spinning_cube main.cc)
target_link_libraries(spinning_cube PRIVATE gengine::runtime gengine::rhi_vulkan)
ge_target_options(spinning_cube)
ge_add_shaders(spinning_cube SOURCES cube.slang)
# Sandbox only: shaders are found next to the executable. The asset system replaces this in a later milestone.
target_compile_definitions(spinning_cube PRIVATE GE_SHADER_DIR="$<TARGET_FILE_DIR:spinning_cube>/shaders")
