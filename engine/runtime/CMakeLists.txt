ge_add_module(runtime
    SOURCES
        src/application.cc
        src/game.cc
        src/game_module.cc
        src/render_extraction.cc
        src/render_assets.cc
    PUBLIC_DEPS gengine::scene gengine::scripting gengine::renderer gengine::assets gengine::core gengine::platform
)

ge_add_module_tests(runtime
    SOURCES
        tests/test_application.cc
        tests/test_game.cc
        tests/test_render_extraction.cc
)
if(TARGET gengine_runtime_tests)
    ge_export_engine(gengine_runtime_tests)
    ge_add_game_module(gengine_test_module PROGRAM gengine_runtime_tests SOURCES tests/game_test_module.cc)
    ge_add_game_module(gengine_wrong_module PROGRAM gengine_runtime_tests SOURCES tests/game_wrong_module.cc)
    target_compile_definitions(gengine_runtime_tests PRIVATE
        GE_TEST_MODULE="$<TARGET_FILE:gengine_test_module>"
        GE_TEST_WRONG_MODULE="$<TARGET_FILE:gengine_wrong_module>")
endif()

ge_add_module_tests(runtime
    SUFFIX gpu
    LABELS gpu
    SOURCES
        tests/test_application_close.cc
        tests/test_render_assets.cc
)
if(TARGET gengine_runtime_gpu_tests)
    target_link_libraries(gengine_runtime_gpu_tests PRIVATE gengine::rhi_vulkan)
    ge_add_shaders(gengine_runtime_gpu_tests SOURCES ${GE_RENDERER_SHADERS})
    target_compile_definitions(gengine_runtime_gpu_tests
        PRIVATE GE_TEST_SHADER_DIR="$<TARGET_FILE_DIR:gengine_runtime_gpu_tests>/shaders")
endif()
