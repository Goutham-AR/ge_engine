# ge_export_engine(<program>)
# <program> must link gengine::runtime.
# Lets an executable load game modules: they find the engine's functions in the program itself. The linker normally
# drops engine code that the program does not use, so all of core, platform, assets and scene is kept.
function(ge_export_engine target)
    set_target_properties(${target} PROPERTIES ENABLE_EXPORTS ON)
    foreach(module IN ITEMS core platform assets scene)
        target_link_options(${target} PRIVATE "LINKER:-force_load,$<TARGET_FILE:gengine_${module}>")
    endforeach()
endfunction()

# ge_add_game_module(<name> PROGRAM <program> SOURCES <files...>)
# Creates a game module (see gengine/runtime/game_module.hh). <program> is an executable with ge_export_engine: the
# link fails if the module uses an engine function that it does not have. Other such programs can load the module too.
function(ge_add_game_module name)
    cmake_parse_arguments(ARG "" "PROGRAM" "SOURCES" ${ARGN})
    add_library(${name} MODULE ${ARG_SOURCES})
    # Only the headers: linking the engine's libraries would give the module its own copy of the component registry.
    target_include_directories(${name} PRIVATE $<TARGET_PROPERTY:gengine_runtime,INTERFACE_INCLUDE_DIRECTORIES>)
    target_include_directories(${name} SYSTEM PRIVATE
        $<TARGET_PROPERTY:gengine_runtime,INTERFACE_SYSTEM_INCLUDE_DIRECTORIES>)
    target_compile_definitions(${name} PRIVATE $<TARGET_PROPERTY:gengine_runtime,INTERFACE_COMPILE_DEFINITIONS>)
    target_link_libraries(${name} PRIVATE ${ARG_PROGRAM})  # CMake passes it as -bundle_loader
    set_target_properties(${name} PROPERTIES PREFIX "")
    ge_target_options(${name})
endfunction()

# The Vulkan driver that goes into packaged games. Without it (the SDK's core component alone does not have it) they
# need an installed Vulkan loader.
find_file(GE_MOLTENVK libMoltenVK.dylib HINTS "$ENV{VULKAN_SDK}/lib" NO_DEFAULT_PATH)
if(NOT GE_MOLTENVK)
    message(STATUS "MoltenVK not found: packaged games will need an installed Vulkan SDK")
endif()

# ge_add_game(<name> TITLE <title> IDENTIFIER <bundle-id> ASSETS <folder> SCENE <file.scene> SOURCES <files...>
#             [LICENSES <files...>])
# Builds a game module from SOURCES and packages it with the player, the cooked assets, the shaders and MoltenVK into
# <name>.app, which runs on a Mac without any SDK. SCENE is relative to ASSETS. Every build brings the .app up to date.
# <name>_types writes the TypeScript declarations for its scripts to types/gengine.d.ts.
function(ge_add_game name)
    cmake_parse_arguments(ARG "" "TITLE;IDENTIFIER;ASSETS;SCENE" "SOURCES;LICENSES" ${ARGN})
    if(NOT GE_ASSET_COOKER OR NOT TARGET "${GE_ASSET_COOKER}")
        message(FATAL_ERROR "ge_add_game(${name}): the asset cooker is not built (GE_BUILD_TOOLS=OFF)")
    endif()
    get_filename_component(assets "${ARG_ASSETS}" ABSOLUTE)
    ge_add_game_module(${name}_module PROGRAM player SOURCES ${ARG_SOURCES})
    set_target_properties(${name}_module PROPERTIES OUTPUT_NAME ${name})

    set(licenses "")
    foreach(file IN LISTS ARG_LICENSES)
        get_filename_component(file "${file}" ABSOLUTE)
        list(APPEND licenses "${name}=${file}")
    endforeach()
    set(external "${CMAKE_SOURCE_DIR}/external")
    list(APPEND licenses "GLFW=${external}/glfw/LICENSE.md" "QuickJS-ng=${external}/quickjs-ng/LICENSE"
        "volk=${external}/volk/LICENSE.md" "VulkanMemoryAllocator=${external}/VulkanMemoryAllocator/LICENSE.txt"
        "MoltenVK=${external}/Vulkan-Headers/LICENSES/Apache-2.0.txt")  # the same licence, with the same text
    if(GE_ENABLE_PROFILING)
        list(APPEND licenses "Tracy=${external}/tracy/LICENSE")
    endif()

    set(app "${CMAKE_CURRENT_BINARY_DIR}/${name}.app")
    set(stamp "${CMAKE_CURRENT_BINARY_DIR}/${name}_app.stamp")
    set(script "${CMAKE_SOURCE_DIR}/cmake/PackageGame.cmake")
    set(driver "")
    if(GE_MOLTENVK)
        set(driver "${GE_MOLTENVK}")
    endif()
    file(GLOB_RECURSE asset_files CONFIGURE_DEPENDS "${assets}/*")
    file(GLOB shader_files CONFIGURE_DEPENDS ${GE_RENDERER_SHADERS})
    add_custom_command(
        OUTPUT "${stamp}"
        COMMAND ${CMAKE_COMMAND} "-DAPP=${app}" "-DNAME=${name}" "-DTITLE=${ARG_TITLE}"
            "-DIDENTIFIER=${ARG_IDENTIFIER}" "-DVERSION=${PROJECT_VERSION}" "-DSCENE=${ARG_SCENE}"
            "-DASSETS=${assets}" "-DCOOKER=$<TARGET_FILE:${GE_ASSET_COOKER}>" "-DPLAYER=$<TARGET_FILE:player>"
            "-DSHADERS=$<TARGET_FILE_DIR:player>/shaders" "-DMODULE=$<TARGET_FILE:${name}_module>"
            "-DDRIVER=${driver}" "-DLICENSES=${licenses}" "-DMIN_MACOS=${CMAKE_OSX_DEPLOYMENT_TARGET}" -P "${script}"
        COMMAND ${CMAKE_COMMAND} -E touch "${stamp}"
        DEPENDS ${asset_files} ${shader_files} ${GE_ASSET_COOKER} "${GE_ESBUILD}" player player_shaders
            ${name}_module "${script}" ${driver}
        JOB_POOL ge_cook
        COMMENT "Packaging ${name}.app"
        VERBATIM)
    add_custom_target(${name} ALL DEPENDS "${stamp}")

    set(types "${CMAKE_CURRENT_SOURCE_DIR}/types/gengine.d.ts")
    add_custom_target(${name}_types
        COMMAND bindgen --module "$<TARGET_FILE:${name}_module>" "${types}"
        DEPENDS ${name}_module
        VERBATIM)

    if(GE_BUILD_TESTS)
        add_test(NAME ${name}_types_are_current
            COMMAND bindgen --module "$<TARGET_FILE:${name}_module>" --check "${types}")
        add_test(NAME ${name}_app_is_signed COMMAND codesign --verify --deep --strict "${app}")
        # As on a Mac without the Vulkan SDK.
        add_test(NAME ${name}_app_runs
            COMMAND ${CMAKE_COMMAND} -E env --unset=VULKAN_SDK --unset=VK_ICD_FILENAMES --unset=VK_DRIVER_FILES
                --unset=VK_LAYER_PATH --unset=DYLD_LIBRARY_PATH "${app}/Contents/MacOS/player" --frames 30)
        add_test(NAME ${name}_app_validates COMMAND "${app}/Contents/MacOS/player" --frames 30 --validate)
        set_tests_properties(${name}_app_runs ${name}_app_validates PROPERTIES LABELS gpu)
    endif()
endfunction()
