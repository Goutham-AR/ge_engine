# GLFW is PRIVATE on purpose: users of the platform module never see GLFW headers.
ge_add_module(platform
    SOURCES
        src/input.cc
        src/window.cc
    PUBLIC_DEPS gengine::core
    PRIVATE_DEPS glfw
)

ge_add_module_tests(platform
    SOURCES
        tests/test_input_state.cc
        tests/test_window_config.cc
)
