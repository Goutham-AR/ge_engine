# The player: runs a cooked game. No editor or tool code is linked. ge_add_game (cmake/Game.cmake) puts it into an .app.
add_library(gengine_player_lib STATIC
    src/game_folder.cc
    src/options.cc
    src/player_app.cc
)
target_include_directories(gengine_player_lib PUBLIC src)
target_link_libraries(gengine_player_lib PUBLIC gengine::runtime PRIVATE gengine::rhi_vulkan)
ge_target_options(gengine_player_lib)

add_executable(player main.cc)
target_link_libraries(player PRIVATE gengine_player_lib)
ge_target_options(player)
ge_export_engine(player)
ge_add_shaders(player SOURCES ${GE_RENDERER_SHADERS})

if(GE_BUILD_TESTS)
    add_executable(gengine_player_tests tests/test_game_folder.cc tests/test_options.cc)
    target_link_libraries(gengine_player_tests PRIVATE gengine_player_lib gengine_test_main)
    ge_target_options(gengine_player_tests)
    add_test(NAME gengine_player_tests COMMAND gengine_player_tests)
endif()
