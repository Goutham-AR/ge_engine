ge_add_module(core
    SOURCES
        src/version.cc
        src/log.cc
        src/frame_stats.cc
        src/fixed_stepper.cc
        src/error.cc
        src/math/mat4.cc
        src/math/quat.cc
        src/math/bounds.cc
        src/math/transform.cc
        src/guid.cc
        src/reflect.cc
    PUBLIC_DEPS
        Tracy::TracyClient
)
target_compile_definitions(gengine_core PUBLIC GE_ENABLE_PROFILING=$<BOOL:${GE_ENABLE_PROFILING}>)
target_compile_definitions(gengine_core PRIVATE GE_VERSION="${PROJECT_VERSION}")

ge_add_module_tests(core
    SOURCES
        tests/test_version.cc
        tests/test_log.cc
        tests/test_assert.cc
        tests/test_timer.cc
        tests/test_frame_stats.cc
        tests/test_fixed_stepper.cc
        tests/test_error.cc
        tests/test_math_vec.cc
        tests/test_math_mat4.cc
        tests/test_math_quat.cc
        tests/test_math_bounds.cc
        tests/test_math_transform.cc
        tests/test_guid.cc
        tests/test_reflect.cc
        tests/test_profile.cc
)
