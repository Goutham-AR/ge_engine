#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>

#include "game_folder.hh"
#include "gengine/core/guid.hh"

using namespace ge::player;
namespace fs = std::filesystem;

TEST_CASE("a packaged player finds its game in the bundle") {
    CHECK(default_game_folder("/Applications/Sample.app/Contents/MacOS/player") ==
          "/Applications/Sample.app/Contents/Resources");
}

TEST_CASE("a player outside of a bundle uses its own folder") {
    CHECK(default_game_folder("/build/player/player") == "/build/player");
    CHECK(default_game_folder("/build/MacOS/player") == "/build/MacOS");
    CHECK(bundled_driver("/build/player/player").empty());
}

TEST_CASE("the bundled driver is used only if it is there") {
    const fs::path root = fs::temp_directory_path() / ("gengine_bundle_" + ge::to_string(ge::Guid::generate()));
    const fs::path executable = root / "Contents/MacOS/player";
    const fs::path driver = root / "Contents/Frameworks/libMoltenVK.dylib";
    CHECK(bundled_driver(executable).empty());
    fs::create_directories(driver.parent_path());
    std::ofstream(driver) << "x";
    CHECK(bundled_driver(executable) == driver);
    fs::remove_all(root);
}
