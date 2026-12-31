# Minimal forward renderer: draws a RenderWorld through the RHI. Never depends on the scene/ECS.
ge_add_module(renderer
    SOURCES
        src/render_graph.cc
        src/renderer.cc
    PUBLIC_DEPS gengine::rhi gengine::assets gengine::core gengine::platform
)

# Executables that use the renderer compile these with ge_add_shaders and pass their shader directory to
# Renderer::create.
set(GE_RENDERER_SHADERS "${CMAKE_CURRENT_SOURCE_DIR}/shaders/mesh.slang" CACHE INTERNAL "Renderer shader sources")

ge_add_module_tests(renderer SOURCES tests/test_render_graph.cc)

ge_add_module_tests(renderer
    SUFFIX gpu
    LABELS gpu
    SOURCES
        tests/test_renderer.cc
)
if(TARGET gengine_renderer_gpu_tests)
    target_link_libraries(gengine_renderer_gpu_tests PRIVATE gengine::rhi_vulkan)
    ge_add_shaders(gengine_renderer_gpu_tests SOURCES ${GE_RENDERER_SHADERS})
    target_compile_definitions(gengine_renderer_gpu_tests
        PRIVATE GE_TEST_SHADER_DIR="$<TARGET_FILE_DIR:gengine_renderer_gpu_tests>/shaders")
endif()
