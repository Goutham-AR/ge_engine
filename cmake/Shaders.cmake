# ge_add_shaders(<target> SOURCES <files.slang...>)
# Compiles each Slang file to <name>.vert.spv (entry vertexMain) and <name>.frag.spv (entry fragmentMain) in
# $<TARGET_FILE_DIR:target>/shaders, and makes <target> depend on them. Shaders may `import bindless;`.
set(GE_SHADER_INCLUDE_DIR "${CMAKE_SOURCE_DIR}/engine/rhi/shaders")

function(ge_add_shaders target)
    cmake_parse_arguments(ARG "" "" "SOURCES" ${ARGN})
    if(NOT ARG_SOURCES)
        message(FATAL_ERROR "ge_add_shaders(${target}): no SOURCES given")
    endif()

    # The executable's directory: custom-command OUTPUTs may not use target-dependent generator expressions such
    # as $<TARGET_FILE_DIR>, so it is derived the same way CMake places executables (single-config generators).
    get_target_property(exe_dir ${target} RUNTIME_OUTPUT_DIRECTORY)
    if(NOT exe_dir)
        set(exe_dir "${CMAKE_CURRENT_BINARY_DIR}")
    endif()
    set(out_dir "${exe_dir}/shaders")
    # E41012: Slang notes it widened spirv_1_5 by capabilities the bindless arrays imply; that is expected.
    set(flags -target spirv -profile spirv_1_5 -fvk-use-entrypoint-name -matrix-layout-column-major
              -warnings-disable 41012 -warnings-as-errors all -I "${GE_SHADER_INCLUDE_DIR}")
    set(outputs "")
    foreach(source IN LISTS ARG_SOURCES)
        get_filename_component(abs "${source}" ABSOLUTE)
        get_filename_component(name "${source}" NAME_WE)
        foreach(stage IN ITEMS vertex fragment)
            if(stage STREQUAL "vertex")
                set(entry vertexMain)
                set(ext vert)
            else()
                set(entry fragmentMain)
                set(ext frag)
            endif()
            set(spv "${out_dir}/${name}.${ext}.spv")
            add_custom_command(
                OUTPUT "${spv}"
                COMMAND "${CMAKE_COMMAND}" -E make_directory "${out_dir}"
                COMMAND "${GE_SLANGC}" "${abs}" ${flags} -entry ${entry} -stage ${stage} -o "${spv}"
                        -depfile "${spv}.d"
                DEPENDS "${abs}" "${GE_SHADER_INCLUDE_DIR}/bindless.slang"
                DEPFILE "${spv}.d"
                COMMENT "slangc ${name}.slang (${stage})"
                VERBATIM)
            list(APPEND outputs "${spv}")
        endforeach()
    endforeach()

    add_custom_target(${target}_shaders DEPENDS ${outputs})
    add_dependencies(${target} ${target}_shaders)
endfunction()
