#include <doctest/doctest.h>

#include <algorithm>
#include <filesystem>
#include <string>

#include "cook.hh"
#include "fixtures.hh"
#include "gengine/assets/formats.hh"
#include "gengine/assets/loader.hh"
#include "gengine/assets/meta.hh"

using namespace ge;
using namespace ge::assets;

namespace {
    cooker::CookOptions with_esbuild() { return {.esbuild = GE_ESBUILD}; }

    ScriptData cooked_script(const std::filesystem::path& cooked, std::string_view source) {
        const auto loader = AssetLoader::open(cooked);
        REQUIRE(loader.has_value());
        const auto guid = loader->find(source, AssetType::Script);
        REQUIRE(guid.has_value());
        auto script = loader->load_script(*guid);
        REQUIRE(script.has_value());
        return *script;
    }
}  // namespace

TEST_CASE("an editor scene cooks to a world") {
    const fixtures::TempDir src;
    const fixtures::TempDir out;
    fixtures::write_text(src.path() / "main.scene",
                         "gengine-scene 1\n\nentity 0000000000000001\n  Spin\n    speed 2\n");
    const auto report = cooker::cook_directory(src.path(), out.path());
    CHECK(report.errors.empty());
    CHECK(report.cooked == 1);
    const auto loader = AssetLoader::open(out.path());
    REQUIRE(loader.has_value());
    const auto guid = loader->find("main.scene", AssetType::World);
    REQUIRE(guid.has_value());
    CHECK(*guid == read_meta(src.path() / "main.scene").value());
    const auto world = loader->load_world(*guid);
    REQUIRE(world.has_value());
    // The cooker does not know the component: it may come from a game module.
    CHECK(world->entities.at(0).components.at(0).type == "Spin");
}

TEST_CASE("a damaged editor scene is reported with its line") {
    const fixtures::TempDir src;
    const fixtures::TempDir out;
    fixtures::write_text(src.path() / "bad.scene", "gengine-scene 1\n\nentity 12\n");
    const auto report = cooker::cook_directory(src.path(), out.path());
    REQUIRE(report.errors.size() == 1);
    CHECK(report.errors[0].starts_with("bad.scene: "));
    CHECK(report.errors[0].contains("line 3"));
}

TEST_CASE("typescript cooks to javascript without its types") {
    const fixtures::TempDir src;
    const fixtures::TempDir out;
    fixtures::write_text(src.path() / "scripts/move.ts",
                         "import { findEntity, type Entity } from \"gengine\";\n"
                         "export default class Move {\n"
                         "    constructor(private readonly entity: Entity) { findEntity(\"x\"); }\n"
                         "    update(dt: number): void {}\n"
                         "}\n");
    const auto report = cooker::cook_directory(src.path(), out.path(), with_esbuild());
    REQUIRE_MESSAGE(report.errors.empty(), report.errors.front());
    const ScriptData script = cooked_script(out.path(), "scripts/move.ts");
    CHECK(script.name == "scripts/move.ts");
    CHECK(script.code.contains("from \"gengine\""));  // provided by the engine, so not bundled
    CHECK(script.code.contains("export"));
    CHECK_FALSE(script.code.contains(": number"));
    CHECK_FALSE(script.code.contains(src.path().string()));  // or cooking elsewhere would give other bytes
}

TEST_CASE("a script contains what it imports from other files") {
    const fixtures::TempDir src;
    const fixtures::TempDir out;
    fixtures::write_text(src.path() / "lib/speed.ts", "export const speed: number = 1234;\n");
    fixtures::write_text(src.path() / "main.ts",
                         "import { speed } from \"./lib/speed\";\nexport default class A { s = speed; }\n");
    const auto report = cooker::cook_directory(src.path(), out.path(), with_esbuild());
    REQUIRE_MESSAGE(report.errors.empty(), report.errors.front());
    CHECK(cooked_script(out.path(), "main.ts").code.contains("1234"));
}

TEST_CASE("a syntax error names the file and line, and other assets still cook") {
    const fixtures::TempDir src;
    const fixtures::TempDir out;
    fixtures::write_text(src.path() / "bad.ts", "export default class A {\n    speed = ;\n}\n");
    fixtures::write_text(src.path() / "good.ts", "export default class A {}\n");
    const auto report = cooker::cook_directory(src.path(), out.path(), with_esbuild());
    REQUIRE(report.errors.size() == 1);
    CHECK(report.errors[0].starts_with("bad.ts: "));
    CHECK(report.errors[0].contains("bad.ts:2:"));
    CHECK_FALSE(report.errors[0].ends_with('\n'));
    CHECK(report.cooked == 1);
    // Nothing is left of the failed script.
    for (const auto& entry : std::filesystem::directory_iterator(out.path())) {
        CHECK(entry.path().extension() != ".tmp");
    }
}

TEST_CASE("declaration files are not scripts") {
    const fixtures::TempDir src;
    const fixtures::TempDir out;
    fixtures::write_text(src.path() / "gengine.d.ts", "declare module \"gengine\" {}\n");
    const auto report = cooker::cook_directory(src.path(), out.path(), with_esbuild());
    CHECK(report.errors.empty());
    CHECK(report.cooked == 0);
    CHECK_FALSE(std::filesystem::exists(src.path() / "gengine.d.ts.meta"));
}

TEST_CASE("a script needs esbuild") {
    const fixtures::TempDir src;
    const fixtures::TempDir out;
    fixtures::write_text(src.path() / "a.ts", "export default class A {}\n");
    const auto without = cooker::cook_directory(src.path(), out.path());
    REQUIRE(without.errors.size() == 1);
    CHECK(without.errors[0].contains("esbuild"));
    const auto missing = cooker::cook_directory(src.path(), out.path(), {.esbuild = "/no/such/esbuild"});
    REQUIRE(missing.errors.size() == 1);
    CHECK(missing.errors[0].contains("/no/such/esbuild"));
}
