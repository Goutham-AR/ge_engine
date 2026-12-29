# The scene editor. Only this directory links Dear ImGui.
if(NOT GE_ASSET_COOKER OR NOT TARGET "${GE_ASSET_COOKER}")
    message(STATUS "editor skipped: the asset cooker is not built (GE_BUILD_TOOLS=OFF)")
    return()
endif()

add_library(gengine_editor_lib STATIC
    src/delete_prompt.cc
    src/edit_session.cc
    src/editor_app.cc
    src/editor_camera.cc
    src/hierarchy_panel.cc
    src/imgui_platform.cc
    src/imgui_renderer.cc
    src/inspector_panel.cc
    src/options.cc
    src/save_path.cc
    src/status_bar.cc
    src/unsaved_guard.cc
    src/viewport.cc
)
target_include_directories(gengine_editor_lib PUBLIC src)
target_link_libraries(gengine_editor_lib PUBLIC gengine::runtime ge_imgui PRIVATE gengine::rhi_vulkan)
ge_target_options(gengine_editor_lib)

add_executable(editor main.cc)
target_link_libraries(editor PRIVATE gengine_editor_lib)
ge_target_options(editor)
ge_export_engine(editor)  # game modules add components
ge_add_shaders(editor SOURCES ${GE_RENDERER_SHADERS} shaders/imgui.slang)
# The assets a new user can place; other folders are chosen on the command line.
ge_cook_assets(editor "${CMAKE_SOURCE_DIR}/games/sample/assets")
target_compile_definitions(editor PRIVATE
    GE_SHADER_DIR="$<TARGET_FILE_DIR:editor>/shaders"
    GE_COOKED_DIR="$<TARGET_FILE_DIR:editor>/cooked")

if(GE_BUILD_TESTS)
    add_executable(gengine_editor_tests
        tests/test_delete_prompt.cc
        tests/test_edit_session.cc
        tests/test_editor_camera.cc
        tests/test_hierarchy_panel.cc
        tests/test_imgui_platform.cc
        tests/test_inspector_panel.cc
        tests/test_options.cc
        tests/test_save_path.cc
        tests/test_unsaved_guard.cc
    )
    target_link_libraries(gengine_editor_tests PRIVATE gengine_editor_lib gengine_test_main)
    ge_target_options(gengine_editor_tests)
    add_test(NAME gengine_editor_tests COMMAND gengine_editor_tests)

    add_executable(gengine_editor_gpu_tests
        tests/test_imgui_renderer.cc
        tests/test_viewport.cc
    )
    target_link_libraries(gengine_editor_gpu_tests PRIVATE gengine_editor_lib gengine::rhi_vulkan gengine_test_main)
    ge_target_options(gengine_editor_gpu_tests)
    ge_add_shaders(gengine_editor_gpu_tests SOURCES ${GE_RENDERER_SHADERS} shaders/imgui.slang)
    target_compile_definitions(gengine_editor_gpu_tests
        PRIVATE GE_TEST_SHADER_DIR="$<TARGET_FILE_DIR:gengine_editor_gpu_tests>/shaders")
    add_test(NAME gengine_editor_gpu_tests COMMAND gengine_editor_gpu_tests)
    set_tests_properties(gengine_editor_gpu_tests PROPERTIES LABELS gpu)
endif()
