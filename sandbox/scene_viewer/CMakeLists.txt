# M4a exit test. Needs the asset cooker (GE_BUILD_TOOLS), which cooks the sample game's assets into <exe dir>/cooked at build time.
if(NOT GE_ASSET_COOKER OR NOT TARGET "${GE_ASSET_COOKER}")
    message(STATUS "scene_viewer skipped: the asset cooker is not built (GE_BUILD_TOOLS=OFF)")
    return()
endif()

add_executable(scene_viewer main.cc)
target_link_libraries(scene_viewer PRIVATE gengine::runtime gengine::rhi_vulkan)
ge_target_options(scene_viewer)
ge_add_shaders(scene_viewer SOURCES ${GE_RENDERER_SHADERS})

ge_cook_assets(scene_viewer "${CMAKE_SOURCE_DIR}/games/sample/assets")

target_compile_definitions(scene_viewer PRIVATE
    GE_SHADER_DIR="$<TARGET_FILE_DIR:scene_viewer>/shaders"
    GE_COOKED_DIR="$<TARGET_FILE_DIR:scene_viewer>/cooked")
