#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
#include <optional>
#include <string>

#include "save_path.hh"
#include "session_helpers.hh"

using namespace ge;
using namespace ge::editor;
using Path = std::optional<std::filesystem::path>;

namespace {
    std::string name_of(const Result<Path>& result) {
        if (!result) return "error: " + result.error().message;
        const Path& path = *result;
        return path ? path->string() : "(cancelled)";
    }

    // What Save As gives if the user picks this path.
    Result<Path> pick(const std::filesystem::path& chosen) {
        return choose_save_path("old.scene", true, [&] { return Path{chosen}; });
    }
}  // namespace

TEST_CASE("Save writes to the opened file, whatever its name") {
    for (const char* name : {"level1.scene", "level1.txt", "level1.scene.bak", "Level1.SCENE", "level1"}) {
        bool asked = false;
        const auto path = choose_save_path(name, false, [&] {
            asked = true;
            return Path{};
        });
        CHECK(name_of(path) == name);
        CHECK_FALSE(asked);
    }
}

TEST_CASE("Save without a file and Save As ask, and cancelling gives no path") {
    const auto cancel = [] { return Path{}; };
    CHECK(name_of(choose_save_path(std::nullopt, false, cancel)) == "(cancelled)");
    CHECK(name_of(choose_save_path("old.scene", true, cancel)) == "(cancelled)");
    CHECK(name_of(pick("new.scene")) == "new.scene");
}

TEST_CASE("a chosen name gets the scene extension if it lacks it") {
    CHECK(name_of(pick("dir/level1")) == "dir/level1.scene");
    CHECK(name_of(pick("dir/level1.v2")) == "dir/level1.v2.scene");
    CHECK(name_of(pick("dir/Level1.SCENE")) == "dir/Level1.SCENE");
}

TEST_CASE("adding the extension never picks an existing file") {
    const TempFolder folder;
    std::ofstream(folder.path() / "level1.scene") << "keep";
    const auto added = pick(folder.path() / "level1");
    REQUIRE_FALSE(added.has_value());
    CHECK(added.error().code == ErrorCode::InvalidArgument);
    CHECK(added.error().message.contains("level1.scene"));
    // Chosen by its full name, the dialog has asked already.
    CHECK(pick(folder.path() / "level1.scene").has_value());
}
