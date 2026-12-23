# Sanitizers are applied globally so every target (and its dependencies) is
# instrumented consistently; mixing instrumented and plain code is error-prone.
if(GE_ENABLE_ASAN)
    add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined -fno-sanitize-recover=undefined)
endif()

# Warnings are applied per target, only to OUR code (not to GLFW).
function(ge_target_options target)
    # Newer clang (19+, and the clang inside clang-tidy) puts -Wmissing-designated-field-initializers in -Wextra. The
    # engine relies on designated initializers zeroing the fields they omit (every Vulkan create-info), so it is off.
    target_compile_options(${target} PRIVATE
        -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wno-missing-designated-field-initializers)
    if(GE_WARNINGS_AS_ERRORS)
        target_compile_options(${target} PRIVATE -Werror)
    endif()
endfunction()
