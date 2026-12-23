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

    # Shared doctest main so each module's test executable only lists its own test files.
    add_library(gengine_test_main STATIC ${CMAKE_SOURCE_DIR}/engine/test_support/doctest_main.cc)
    target_link_libraries(gengine_test_main PUBLIC doctest::doctest)
endif()
