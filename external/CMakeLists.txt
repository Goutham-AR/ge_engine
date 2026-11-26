# --- GLFW: build only the library, skip examples/tests/docs/install ---
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS    OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_DOCS     OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL        OFF CACHE BOOL "" FORCE)
add_subdirectory(glfw)

# --- doctest: single header, so we define our own INTERFACE target instead of
# --- running its CMakeLists (avoids old cmake_minimum_required issues).
if(GE_BUILD_TESTS)
    add_library(doctest INTERFACE)
    target_include_directories(doctest SYSTEM INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/doctest)
    add_library(doctest::doctest ALIAS doctest)
endif()

# --- glad: vendored, generated with: glad --api="gl:core=4.1" --extensions="" c ---
add_subdirectory(glad)
