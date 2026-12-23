# Offline asset cooker: imports glTF and PNG sources into the engine's cooked formats.
add_library(gengine_asset_cooker_lib STATIC
    src/cook.cc
    src/gltf_import.cc
    src/png_import.cc
)
target_include_directories(gengine_asset_cooker_lib PUBLIC src)
target_link_libraries(gengine_asset_cooker_lib PUBLIC gengine::assets PRIVATE cgltf::cgltf ge_stb_image)
ge_target_options(gengine_asset_cooker_lib)

add_executable(asset_cooker main.cc)
target_link_libraries(asset_cooker PRIVATE gengine_asset_cooker_lib)
ge_target_options(asset_cooker)
# Read by sandbox targets that cook their assets at build time.
set(GE_ASSET_COOKER asset_cooker CACHE INTERNAL "Asset cooker target name")

if(GE_BUILD_TESTS)
    add_executable(gengine_asset_cooker_tests tests/test_cook.cc)
    target_include_directories(gengine_asset_cooker_tests PRIVATE tests)
    target_link_libraries(gengine_asset_cooker_tests PRIVATE gengine_asset_cooker_lib ge_stb_image_write gengine_test_main)
    ge_target_options(gengine_asset_cooker_tests)
    add_test(NAME gengine_asset_cooker_tests COMMAND gengine_asset_cooker_tests)
endif()
