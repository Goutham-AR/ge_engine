#include <doctest/doctest.h>

#include <vector>

#include "options.hh"

using namespace ge;
using namespace ge::editor;

namespace {
    Result<EditorOptions> parse(const std::vector<const char*>& args) { return parse_options(args, "default"); }
}  // namespace

TEST_CASE("options") {
    const auto none = parse({});
    REQUIRE(none.has_value());
    CHECK(none->assets_dir == "default");
    CHECK_FALSE(none->scene.has_value());
    CHECK_FALSE(none->help);

    const auto scene = parse({"a.scene"});
    REQUIRE(scene.has_value());
    CHECK(scene->assets_dir == "default");
    CHECK(scene->scene == "a.scene");

    for (const auto& args : {std::vector{"--assets", "dir", "a.scene"}, std::vector{"a.scene", "--assets", "dir"}}) {
        const auto both = parse(args);
        REQUIRE(both.has_value());
        CHECK(both->assets_dir == "dir");
        CHECK(both->scene == "a.scene");
    }
    const auto help = parse({"--help"});
    REQUIRE(help.has_value());
    CHECK(help->help);
}

TEST_CASE("bad options are refused with the reason") {
    const auto refused = [](const std::vector<const char*>& args, const char* reason) {
        const auto result = parse(args);
        REQUIRE_FALSE(result.has_value());
        CHECK(result.error().code == ErrorCode::InvalidArgument);
        CHECK_MESSAGE(result.error().message.contains(reason), result.error().message);
    };
    refused({"--assets"}, "--assets");
    refused({"--assets", ""}, "--assets");
    refused({"--colour"}, "--colour");
    refused({"a.scene", "b.scene"}, "b.scene");
}

TEST_CASE("the scene extension is appended only when it is missing") {
    CHECK(with_scene_extension("dir/level1") == "dir/level1.scene");
    CHECK(with_scene_extension("dir/level1.scene") == "dir/level1.scene");
    CHECK(with_scene_extension("dir/level1.v2") == "dir/level1.v2.scene");
}
