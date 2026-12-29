cmake_minimum_required(VERSION 3.25)
project(g_engine VERSION 0.1.0 LANGUAGES C CXX OBJC OBJCXX) # Version taken for the engine in version.cc

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

option(GE_ENABLE_ASAN "Build with AddressSanitizer and UBSan" OFF)
option(GE_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
option(GE_BUILD_TESTS "Build unit tests" ON)
option(GE_ENABLE_PROFILING "Enable Tracy profiling instrumentation" ON)
option(GE_BUILD_SANDBOX "Build sandbox demos" ON)
option(GE_BUILD_TOOLS "Build developer tools" ON)
option(GE_BUILD_EDITOR "Build the editor (needs GE_BUILD_TOOLS)" ON)

include(cmake/CompilerSettings.cmake)
include(cmake/GeModule.cmake)
include(cmake/Game.cmake)
include(cmake/Tooling.cmake)
include(cmake/Vulkan.cmake)
include(cmake/Shaders.cmake)
include(cmake/CookAssets.cmake)
if(GE_BUILD_TOOLS)
    include(cmake/Esbuild.cmake)
endif()

if(GE_BUILD_TESTS)
    enable_testing()
endif()

add_subdirectory(external)
add_subdirectory(engine)

if(GE_BUILD_TOOLS)
    add_subdirectory(tools)
endif()

add_subdirectory(player)

if(GE_BUILD_EDITOR)
    if(NOT GE_BUILD_TOOLS)
        message(FATAL_ERROR "GE_BUILD_EDITOR needs GE_BUILD_TOOLS: the editor's assets are cooked at build time")
    endif()
    add_subdirectory(editor)
endif()

if(GE_BUILD_TOOLS)
    add_subdirectory(games)
endif()

if(GE_BUILD_SANDBOX)
    add_subdirectory(sandbox)
endif()
