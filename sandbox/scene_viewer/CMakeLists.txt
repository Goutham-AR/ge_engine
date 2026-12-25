# M4a exit test. Needs the asset cooker (GE_BUILD_TOOLS), which cooks assets/ into <exe dir>/cooked at build time.
if(NOT GE_ASSET_COOKER OR NOT TARGET "${GE_ASSET_COOKER}")
    message(STATUS "scene_viewer skipped: the asset cooker is not built (GE_BUILD_TOOLS=OFF)")
    return()
endif()

add_executable(scene_viewer main.cc)
target_link_libraries(scene_viewer PRIVATE gengine::runtime gengine::rhi_vulkan)
ge_target_options(scene_viewer)
ge_add_shaders(scene_viewer SOURCES ${GE_RENDERER_SHADERS})

file(GLOB GE_SCENE_VIEWER_ASSETS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/assets/*")
set(GE_SCENE_VIEWER_COOKED "$<TARGET_FILE_DIR:scene_viewer>/cooked")
add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/cooked.stamp"
    COMMAND $<TARGET_FILE:${GE_ASSET_COOKER}> "${CMAKE_CURRENT_SOURCE_DIR}/assets" "${GE_SCENE_VIEWER_COOKED}"
    COMMAND ${CMAKE_COMMAND} -E touch "${CMAKE_CURRENT_BINARY_DIR}/cooked.stamp"
    DEPENDS ${GE_SCENE_VIEWER_ASSETS} ${GE_ASSET_COOKER}
    COMMENT "Cooking scene_viewer assets"
    VERBATIM)
add_custom_target(scene_viewer_assets DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/cooked.stamp")
add_dependencies(scene_viewer scene_viewer_assets)

target_compile_definitions(scene_viewer PRIVATE
    GE_SHADER_DIR="$<TARGET_FILE_DIR:scene_viewer>/shaders"
    GE_COOKED_DIR="$<TARGET_FILE_DIR:scene_viewer>/cooked")
