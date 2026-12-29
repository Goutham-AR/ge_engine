# Pinned formatting/lint tooling: local and CI must use the exact same version.
set(GE_CLANG_TOOLS_VERSION "23.1.8")

execute_process(COMMAND python3 -m site --user-base
    OUTPUT_VARIABLE GE_PY_USER_BASE OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
set(GE_TOOL_HINTS "${GE_PY_USER_BASE}/bin")

find_program(GE_CLANG_FORMAT clang-format HINTS ${GE_TOOL_HINTS})
find_program(GE_CLANG_TIDY clang-tidy HINTS ${GE_TOOL_HINTS})

# Returns the tool's version in `out`, or empty if the tool is missing.
function(ge_tool_version tool out)
    set(${out} "" PARENT_SCOPE)
    if(NOT tool)
        return()
    endif()
    execute_process(COMMAND ${tool} --version OUTPUT_VARIABLE text ERROR_QUIET)
    if(text MATCHES "version ([0-9]+\\.[0-9]+\\.[0-9]+)")
        set(${out} "${CMAKE_MATCH_1}" PARENT_SCOPE)
    endif()
endfunction()

# Registers a target that fails with a clear message if the tool is missing or
# the wrong version.
function(ge_tool_unavailable name tool version)
    add_custom_target(${name}
        COMMAND ${CMAKE_COMMAND} -E echo
            "${name}: need ${GE_CLANG_TOOLS_VERSION}, found '${version}' (${tool}). Run: python3 -m pip install -r tools/requirements-dev.txt"
        COMMAND ${CMAKE_COMMAND} -E false
        VERBATIM)
endfunction()

file(GLOB_RECURSE GE_FORMAT_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/engine/*.cc" "${CMAKE_SOURCE_DIR}/engine/*.hh" "${CMAKE_SOURCE_DIR}/engine/*.mm"
    "${CMAKE_SOURCE_DIR}/sandbox/*.cc" "${CMAKE_SOURCE_DIR}/sandbox/*.hh"
    "${CMAKE_SOURCE_DIR}/tools/*.cc" "${CMAKE_SOURCE_DIR}/tools/*.hh"
    "${CMAKE_SOURCE_DIR}/editor/*.cc" "${CMAKE_SOURCE_DIR}/editor/*.hh"
    "${CMAKE_SOURCE_DIR}/player/*.cc" "${CMAKE_SOURCE_DIR}/player/*.hh"
    "${CMAKE_SOURCE_DIR}/games/*.cc" "${CMAKE_SOURCE_DIR}/games/*.hh")

ge_tool_version("${GE_CLANG_FORMAT}" GE_CLANG_FORMAT_VERSION)
if(GE_CLANG_FORMAT_VERSION STREQUAL GE_CLANG_TOOLS_VERSION)
    add_custom_target(format
        COMMAND ${GE_CLANG_FORMAT} -i ${GE_FORMAT_SOURCES}
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} VERBATIM)
    add_custom_target(format-check
        COMMAND ${GE_CLANG_FORMAT} --dry-run --Werror ${GE_FORMAT_SOURCES}
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} VERBATIM)
else()
    ge_tool_unavailable(format "${GE_CLANG_FORMAT}" "${GE_CLANG_FORMAT_VERSION}")
    ge_tool_unavailable(format-check "${GE_CLANG_FORMAT}" "${GE_CLANG_FORMAT_VERSION}")
endif()

file(GLOB_RECURSE GE_TIDY_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/engine/*.cc" "${CMAKE_SOURCE_DIR}/tools/*.cc" "${CMAKE_SOURCE_DIR}/editor/*.cc"
    "${CMAKE_SOURCE_DIR}/player/*.cc" "${CMAKE_SOURCE_DIR}/games/*.cc")

ge_tool_version("${GE_CLANG_TIDY}" GE_CLANG_TIDY_VERSION)
if(GE_CLANG_TIDY_VERSION STREQUAL GE_CLANG_TOOLS_VERSION)
    # The pip clang-tidy does not know the Apple SDK location.
    set(GE_TIDY_SDK_ARG "")
    if(APPLE)
        execute_process(COMMAND xcrun --show-sdk-path
            RESULT_VARIABLE GE_SDK_RESULT
            OUTPUT_VARIABLE GE_SDK_PATH OUTPUT_STRIP_TRAILING_WHITESPACE)
        if(GE_SDK_RESULT EQUAL 0 AND GE_SDK_PATH)
            set(GE_TIDY_SDK_ARG "--extra-arg=-isysroot${GE_SDK_PATH}")
        else()
            set(GE_TIDY_SDK_MISSING TRUE)
        endif()
    endif()
    if(GE_TIDY_SDK_MISSING)
        add_custom_target(tidy
            COMMAND ${CMAKE_COMMAND} -E echo "tidy: 'xcrun --show-sdk-path' failed; install Xcode command line tools (xcode-select --install)"
            COMMAND ${CMAKE_COMMAND} -E false
            VERBATIM)
    else()
        add_custom_target(tidy
            COMMAND ${GE_CLANG_TIDY} -p ${CMAKE_BINARY_DIR} --warnings-as-errors=* ${GE_TIDY_SDK_ARG} ${GE_TIDY_SOURCES}
            WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} VERBATIM)
    endif()
else()
    ge_tool_unavailable(tidy "${GE_CLANG_TIDY}" "${GE_CLANG_TIDY_VERSION}")
endif()
