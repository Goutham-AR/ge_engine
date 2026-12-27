ge_add_module(runtime
    SOURCES
        src/application.cc
        src/render_extraction.cc
        src/render_assets.cc
    PUBLIC_DEPS gengine::scene gengine::renderer gengine::assets gengine::core gengine::platform
)

ge_add_module_tests(runtime
    SOURCES
        tests/test_application.cc
        tests/test_render_extraction.cc
)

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
