# GLFW is PRIVATE on purpose: users of the platform module never see GLFW headers.
ge_add_module(platform
    SOURCES
        src/executable_path_mac.cc
        src/file_dialog_mac.mm
        src/input.cc
        src/key_codes.cc
        src/window.cc
        src/window_metal.mm
    PUBLIC_DEPS gengine::core
    PRIVATE_DEPS glfw "-framework Cocoa" "-framework QuartzCore" "-framework UniformTypeIdentifiers"
)

ge_add_module_tests(platform
    SOURCES
        tests/test_executable_path.cc
        tests/test_input_state.cc
        tests/test_window_config.cc
)

ge_add_module_tests(platform
    SUFFIX gpu
    LABELS gpu
    SOURCES
        tests/test_native_surface.cc
        tests/test_window_services.mm
)
if(TARGET gengine_platform_gpu_tests)
    target_link_libraries(gengine_platform_gpu_tests PRIVATE "-framework Cocoa")
endif()
