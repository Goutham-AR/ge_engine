add_library(gengine STATIC
    src/core/version.cc
    src/core/log.cc
    src/core/frame_stats.cc
    src/platform/input.cc
)

target_include_directories(gengine PUBLIC include)
target_compile_definitions(gengine PRIVATE GE_VERSION="${PROJECT_VERSION}")
ge_target_options(gengine)
