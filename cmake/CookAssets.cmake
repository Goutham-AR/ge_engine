# One cook at a time: several targets cook the same folder, and the first one gives new files their GUIDs.
set_property(GLOBAL APPEND PROPERTY JOB_POOLS ge_cook=1)

# ge_cook_assets(<target> <source_dir>)
# Cooks every asset in source_dir into $<TARGET_FILE_DIR:target>/cooked when <target> is built. Needs the asset
# cooker: check GE_ASSET_COOKER first (it is only built with GE_BUILD_TOOLS).
function(ge_cook_assets target source_dir)
    if(NOT GE_ASSET_COOKER OR NOT TARGET "${GE_ASSET_COOKER}")
        message(FATAL_ERROR "ge_cook_assets(${target}): the asset cooker is not built (GE_BUILD_TOOLS=OFF)")
    endif()

    file(GLOB_RECURSE assets CONFIGURE_DEPENDS "${source_dir}/*")
    set(stamp "${CMAKE_CURRENT_BINARY_DIR}/${target}_cooked.stamp")
    add_custom_command(
        OUTPUT "${stamp}"
        COMMAND $<TARGET_FILE:${GE_ASSET_COOKER}> "${source_dir}" "$<TARGET_FILE_DIR:${target}>/cooked"
        COMMAND ${CMAKE_COMMAND} -E touch "${stamp}"
        DEPENDS ${assets} ${GE_ASSET_COOKER} "${GE_ESBUILD}"
        JOB_POOL ge_cook
        COMMENT "Cooking ${target} assets"
        VERBATIM)
    add_custom_target(${target}_assets DEPENDS "${stamp}")
    add_dependencies(${target} ${target}_assets)
endfunction()
