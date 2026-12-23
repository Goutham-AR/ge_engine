# GLFW is PRIVATE on purpose: users of the platform module never see GLFW headers.
ge_add_module(platform
    SOURCES
        src/input.cc
        src/window.cc
        src/window_metal.mm
    PUBLIC_DEPS gengine::core
    PRIVATE_DEPS glfw "-framework Cocoa" "-framework QuartzCore"
)

ge_add_module_tests(platform
    SOURCES
        tests/test_input_state.cc
        tests/test_window_config.cc
)

ge_add_module_tests(platform
    SUFFIX gpu
    LABELS gpu
    SOURCES
        tests/test_native_surface.cc
)
