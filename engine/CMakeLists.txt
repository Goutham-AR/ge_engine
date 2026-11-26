add_library(gengine STATIC
    src/core/version.cc
    src/core/log.cc
    src/core/frame_stats.cc
    src/core/fixed_stepper.cc
    src/platform/input.cc
    src/platform/window.cc
    src/renderer/opengl/gl_api.cc
    src/runtime/application.cc
)

target_include_directories(gengine PUBLIC include)
target_compile_definitions(gengine PRIVATE GE_VERSION="${PROJECT_VERSION}")

# PRIVATE on purpose: apps and tests never see GLFW or glad headers. The layering rule is
# enforced by the build system, not by willpower.
target_link_libraries(gengine PRIVATE glfw glad)

ge_target_options(gengine)
