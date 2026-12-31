#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <string>
#include <vector>

#include "gengine/core/log.hh"
#include "gengine/scene/component_registry.hh"
#include "gengine/scene/components.hh"
#include "gengine/scripting/script_runtime.hh"

using namespace ge;
using namespace ge::scene;
using namespace ge::scripting;

namespace {
    constexpr Guid kScript{1, 1};

    struct Everything {
        f32 number = 1.5f;
        u32 count = 7;
        bool flag = true;
        Vec3 vec3{1, 2, 3};
        Vec4 vec4{1, 2, 3, 4};
        Quat quat;
        std::string text = "héllo";
        Guid guid{0xab, 0xcd};
    };

    void register_everything() {
        register_components();
        register_component<Everything>("Everything")
            .field("number", &Everything::number)
            .field("count", &Everything::count)
            .field("flag", &Everything::flag)
            .field("vec3", &Everything::vec3)
            .field("vec4", &Everything::vec4)
            .field("quat", &Everything::quat)
            .field("text", &Everything::text)
            .field("guid", &Everything::guid);
    }

    struct Fixture {
        std::unique_ptr<ScriptRuntime> scripts;
        InputState input;
        World world;
        Entity entity;
        std::vector<std::string> log;

        explicit Fixture(ScriptRuntimeConfig config = {}) {
            register_everything();
            scripts = create_script_runtime(config).value();
            entity = add("Truck", kScript);
            Log::set_sink([this](LogLevel, std::string_view message) { log.emplace_back(message); });
        }
        ~Fixture() { Log::reset_sink(); }
        Fixture(const Fixture&) = delete;
        Fixture& operator=(const Fixture&) = delete;
        Fixture(Fixture&&) = delete;
        Fixture& operator=(Fixture&&) = delete;

        Entity add(std::string name, Guid script) {
            const Entity e = world.create();
            world.add<Name>(e, std::move(name));
            world.add<Transform>(e);
            world.add<Script>(e, script);
            return e;
        }
        // A script whose update runs `body`.
        void load(std::string_view body, Guid guid = kScript) {
            const auto ok = scripts->load(guid, "test.ts", script(body));
            REQUIRE_MESSAGE(ok.has_value(), ok.error().message);
        }
        static std::string script(std::string_view body) {
            return "import { findEntity, input } from \"gengine\";\n"
                   "export default class T {\n"
                   "constructor(entity) { this.entity = entity; this.n = 0; }\n"
                   "update(dt) { const entity = this.entity;\n" +
                   std::string(body) + "\n}}\n";
        }
        void run(f32 dt = 0.25f) {
            const auto errors = scripts->update(world, dt, input);
            REQUIRE_MESSAGE(errors.empty(), errors.front());
        }
        std::string error() {
            const auto errors = scripts->update(world, 0.25f, input);
            REQUIRE(errors.size() == 1);
            return errors.front();
        }
        Transform& transform() { return *world.get<Transform>(entity); }
    };
}  // namespace

TEST_CASE("a script reads and edits reflected material factors") {
    Fixture f;
    f.world.add<MeshRenderer>(f.entity);
    f.load(R"(const m = entity.get("MeshRenderer");
              entity.set("MeshRenderer", { metallic: m.metallic + 0.25, roughness: m.roughness - 0.5 });)");
    f.run();
    const auto* material = f.world.get<MeshRenderer>(f.entity);
    CHECK(material->metallic == 0.25f);
    CHECK(material->roughness == 0.5f);
}

TEST_CASE("a script moves its entity") {
    Fixture f;
    f.load(
        "const t = entity.get(\"Transform\"); t.translation.x += 2 * dt;"
        "entity.set(\"Transform\", { translation: t.translation });");
    f.run();
    f.run();
    CHECK(f.transform().translation == Vec3{1, 0, 0});
    CHECK(f.transform().scale == Vec3{1, 1, 1});  // not named, so not changed
}

TEST_CASE("every entity has its own instance, which keeps its state") {
    Fixture f;
    const Entity second = f.add("Second", kScript);
    f.load("this.n += 1; entity.set(\"Transform\", { translation: { x: this.n, y: 0, z: 0 } });");
    f.run();
    f.world.remove<Script>(second);
    f.run();
    CHECK(f.transform().translation.x == 2);
    CHECK(f.world.get<Transform>(second)->translation.x == 1);
    f.world.add<Script>(second, kScript);  // a new instance
    f.run();
    CHECK(f.world.get<Transform>(second)->translation.x == 1);
    CHECK(f.world.destroy(second));
    f.run();
    CHECK(f.transform().translation.x == 4);
}

TEST_CASE("every kind of field is read and written") {
    Fixture f;
    f.world.add<Everything>(f.entity);
    f.load(R"(
        const e = entity.get("Everything");
        console.log(JSON.stringify(e));
        entity.set("Everything", {
            number: -2.5, count: 4294967295, flag: false, vec3: { x: 4, y: 5, z: 6 }, vec4: { x: 5, y: 6, z: 7, w: 8 },
            quat: { x: 1, y: 0, z: 0, w: 0 }, text: "wörld", guid: "00000000000000010000000000000002" });)");
    f.run();
    REQUIRE(f.log.size() == 1);
    CHECK(f.log[0].contains(R"({"number":1.5,"count":7,"flag":true,"vec3":{"x":1,"y":2,"z":3},)"
                            R"("vec4":{"x":1,"y":2,"z":3,"w":4},"quat":{"x":0,"y":0,"z":0,"w":1},)"
                            R"("text":"héllo","guid":"00000000000000ab00000000000000cd"})"));
    const auto& e = *f.world.get<Everything>(f.entity);
    CHECK(e.number == -2.5f);
    CHECK(e.count == 4294967295U);
    CHECK_FALSE(e.flag);
    CHECK(e.vec3 == Vec3{4, 5, 6});
    CHECK(e.vec4 == Vec4{5, 6, 7, 8});
    CHECK(e.quat == Quat{1, 0, 0, 0});
    CHECK(e.text == "wörld");
    CHECK(e.guid == Guid{1, 2});
}

TEST_CASE("a wrong value throws and changes nothing") {
    Fixture f;
    f.world.add<Everything>(f.entity);
    const auto refused = [&](const std::string& component, const std::string& fields, const std::string& reason) {
        CAPTURE(fields);
        f.load("entity.set(\"" + component + "\", " + fields + ");");
        const std::string error = f.error();
        CHECK_MESSAGE(error.contains(reason), error);
        CHECK(f.world.get<Everything>(f.entity)->number == 1.5f);
    };
    refused("Everything", "{ number: 3, nope: 1 }", "Everything has no field nope");
    refused("Everything", "{ number: 3, count: -1 }", "Everything.count");
    refused("Everything", "{ number: 3, count: 1.5 }", "Everything.count");
    refused("Everything", "{ number: 3, count: 4294967296 }", "Everything.count");
    refused("Everything", "{ number: \"3\" }", "Everything.number");
    refused("Everything", "{ number: NaN }", "Everything.number");
    refused("Everything", "{ number: 1e300 }", "Everything.number");
    refused("Everything", "{ number: 3, flag: 1 }", "Everything.flag");
    refused("Everything", "{ number: 3, text: 1 }", "Everything.text");
    refused("Everything", "{ number: 3, guid: \"xyz\" }", "Everything.guid");
    refused("Everything", "{ number: 3, vec3: { x: 1, y: 2 } }", "Everything.vec3");
    refused("Everything", "{ number: 3, vec3: null }", "Everything.vec3");
    refused("Everything", "{ number: 3, quat: { x: 0, y: 0, z: 0, w: 0 } }", "Everything.quat");
    refused("Everything", "3", "fields");
    refused("Camera", "{ z_near: 1 }", "no Camera");
    refused("Nothing", "{}", "unknown component Nothing");
}

TEST_CASE("rotations are stored with unit length") {
    Fixture f;
    f.load("entity.set(\"Transform\", { rotation: { x: 0, y: 3, z: 0, w: 4 } });");
    f.run();
    CHECK(approx_equal(f.transform().rotation, Quat{0, 0.6f, 0, 0.8f}));
}

TEST_CASE("entities are found by name, and a destroyed one is an error") {
    Fixture f;
    const Entity other = f.add("Other", {});
    f.load(R"(
        this.other ??= findEntity("Other");
        if (findEntity("Missing") !== undefined || entity.has("Camera") || !entity.has("Transform")
            || entity.get("Camera") !== undefined) { throw new Error("wrong"); }
        this.other.set("Transform", { translation: { x: 9, y: 0, z: 0 } });)");
    f.run();
    CHECK(f.world.get<Transform>(other)->translation.x == 9);
    f.world.destroy(other);
    CHECK(f.error().contains("no longer exists"));
}

TEST_CASE("a failing script is reported once, with its line, and the others go on") {
    Fixture f;
    const Entity good = f.add("Good", Guid{2, 2});
    f.load("this.n.missing.field = 1;");
    f.load("this.n += 1; entity.set(\"Transform\", { translation: { x: this.n, y: 0, z: 0 } });", Guid{2, 2});
    const std::string error = f.error();
    CHECK_MESSAGE(error.contains("test.ts"), error);
    CHECK_MESSAGE(error.contains("Truck"), error);
    CHECK_MESSAGE(error.contains("TypeError"), error);
    CHECK_MESSAGE(error.contains(":5"), error);
    f.run();
    CHECK(f.world.get<Transform>(good)->translation.x == 2);
}

TEST_CASE("loading a failed script again starts it over") {
    Fixture f;
    f.load("throw new Error(\"no\");");
    CHECK(f.error().contains("no"));
    f.load("entity.set(\"Transform\", { translation: { x: 1, y: 0, z: 0 } });");
    f.run();
    CHECK(f.transform().translation.x == 1);
}

TEST_CASE("modules that cannot be loaded") {
    Fixture f;
    const auto refused = [&](std::string_view code, std::string_view reason) {
        CAPTURE(code);
        const auto result = f.scripts->load(kScript, "bad.ts", code);
        REQUIRE_FALSE(result.has_value());
        CHECK_MESSAGE(result.error().message.contains("bad.ts"), result.error().message);
        CHECK_MESSAGE(result.error().message.contains(reason), result.error().message);
        CHECK_FALSE(f.scripts->loaded(kScript));
    };
    refused("export default class {", "SyntaxError");
    refused("throw new Error(\"top\");", "top");
    refused("export const a = 1;", "default");
    refused("export default 3;", "class");
    refused("export default () => 1;", "class");
    refused("import x from \"other\"; export default class {}", "other");
    refused("import { nothing } from \"gengine\"; nothing(); export default class {}", "nothing");
    refused("await new Promise(() => {}); export default class {}", "await");
    refused(R"(import { input } from "gengine"; input.mousePosition(); export default class {})", "update");
    refused(R"(import { findEntity } from "gengine"; findEntity("a"); export default class {})", "update");
}

TEST_CASE("an entity whose script is not loaded is reported once") {
    Fixture f;
    CHECK(f.error().contains("not loaded"));
    f.run();
    f.load("");
    f.run();
}

TEST_CASE("an entity without a script and a class without update are fine") {
    Fixture f;
    f.world.get<Script>(f.entity)->script = {};
    f.run();
    f.world.get<Script>(f.entity)->script = kScript;
    REQUIRE(f.scripts->load(kScript, "a.ts", "export default class {}").has_value());
    f.run();
}

TEST_CASE("an endless loop is stopped") {
    Fixture f{{.time_limit = std::chrono::milliseconds{50}}};
    f.load("while (true) {}");
    const auto start = std::chrono::steady_clock::now();
    CHECK(f.error().contains("50 ms"));
    CHECK(std::chrono::steady_clock::now() - start < std::chrono::seconds{5});
    f.run();
}

TEST_CASE("a script cannot catch its own time limit") {
    Fixture f{{.time_limit = std::chrono::milliseconds{50}}};
    f.load("while (true) { try { while (true) {} } catch { } finally { } }");
    CHECK(f.error().contains("50 ms"));
}

TEST_CASE("promises that never end stop all scripts") {
    Fixture f{{.time_limit = std::chrono::milliseconds{50}}};
    f.load("const again = () => Promise.resolve().then(again); again();");
    CHECK(f.error().contains("promise"));
    f.run();
}

TEST_CASE("endless recursion is an error") {
    Fixture f;
    f.load("const f = () => f() + 1; f();");
    CHECK(f.error().contains("stack"));
}

TEST_CASE("too much memory is an error that says so") {
    // Whether QuickJS still has room for an error object depends on the limit and on what the script allocates.
    for (const std::size_t megabytes : {4U, 8U, 16U, 32U}) {
        Fixture f{{.memory_limit = megabytes * 1024 * 1024}};
        for (const char* body : {"const a = []; while (true) a.push(new Array(1000).fill(1));",
                                 "const a = []; while (true) a.push({ x: 1 });"}) {
            f.load(body);
            const std::string error = f.error();
            CHECK_MESSAGE(error.contains("memory"), megabytes, " MB: ", error);
        }
    }
}

TEST_CASE("promise callbacks run, and an unhandled rejection is reported") {
    Fixture f;
    f.load(
        "this.n += 1; if (this.n > 1) return; Promise.resolve().then(() => console.log(\"later\"));"
        "Promise.reject(new Error(\"lost\")); Promise.reject(1).catch(() => {});");
    CHECK(f.error().contains("lost"));
    REQUIRE(f.log.size() == 1);
    CHECK(f.log[0].contains("later"));
    f.run();
}

TEST_CASE("update cannot be async") {
    Fixture f;
    REQUIRE(f.scripts->load(kScript, "a.ts", "export default class { async update() { throw new Error(\"x\"); } }")
                .has_value());
    CHECK(f.error().contains("async"));
    f.run();
}

TEST_CASE("console writes to the log") {
    Fixture f;
    f.load(R"(console.log("a", 1, true, undefined, { b: [2] }); console.warn("w"); console.error(new Error("e"));)");
    f.run();
    REQUIRE(f.log.size() == 3);
    CHECK(f.log[0].contains(R"(a 1 true undefined {"b":[2]})"));
    CHECK(f.log[1].contains('w'));
    CHECK(f.log[2].contains("Error: e"));
}

TEST_CASE("values that try to trick the engine") {
    Fixture f;
    f.world.add<Everything>(f.entity);
    SUBCASE("a getter that throws") {
        f.load(R"(entity.set("Everything", { number: 9, get flag() { throw new Error("trap"); } });)");
        CHECK(f.error().contains("trap"));
        CHECK(f.world.get<Everything>(f.entity)->number == 1.5f);
    }
    SUBCASE("a getter that writes the same component") {
        f.load(R"(entity.set("Everything", { get number() { entity.set("Everything", { text: "in" }); return 9; })"
               "});");
        f.run();
        CHECK(f.world.get<Everything>(f.entity)->number == 9);
        CHECK(f.world.get<Everything>(f.entity)->text == "in");
    }
    SUBCASE("methods on another object") {
        f.load("entity.get.call({}, \"Transform\");");
        CHECK(f.error().contains("TypeError"));
    }
    SUBCASE("a thrown value that cannot be printed") {
        f.load("throw { toString() { throw 1; } };");
        CHECK_FALSE(f.error().empty());
    }
    SUBCASE("a class whose constructor throws") {
        REQUIRE(f.scripts->load(kScript, "a.ts", "export default class { constructor() { throw new Error(\"c\"); } }")
                    .has_value());
        CHECK(f.error().contains("Error: c"));
        f.run();
    }
}

TEST_CASE("scripts see the current frame's keyboard, mouse and scroll state") {
    Fixture f;
    f.load(R"(
        const pos = input.mousePosition();
        const move = input.mouseDelta();
        const scroll = input.scrollDelta();
        if (pos.x !== -4 || pos.y !== 3 || input.isDown("W") === false) throw Error("held");
        if (this.n++ === 0) {
            if (!input.wasPressed("W") || input.wasReleased("W") || !input.mouseButtonDown("Right")
                || !input.mouseButtonPressed("Right") || input.mouseButtonReleased("Right")) throw Error("press");
            if (move.x !== -5 || move.y !== 1 || scroll.x !== 0.25 || scroll.y !== -2) throw Error("delta");
        } else {
            if (input.wasPressed("W") || !input.wasReleased("Space") || input.mouseButtonDown("Right")
                || input.mouseButtonPressed("Right") || !input.mouseButtonReleased("Right")) throw Error("release");
            if (move.x || move.y || scroll.x || scroll.y) throw Error("reset");
        }
    )");
    f.input.set_key(Key::W, true);
    f.input.set_key(Key::Space, true);
    f.input.set_mouse_button(MouseButton::Right, true);
    f.input.set_mouse_position(1, 2);
    f.input.apply(MouseMoveEvent{-4, 3});
    f.input.apply(ScrollEvent{0.25, -2});
    f.run();
    f.input.begin_frame();
    f.input.set_key(Key::Space, false);
    f.input.set_mouse_button(MouseButton::Right, false);
    f.run();
}

TEST_CASE("invalid input names throw descriptive script errors") {
    Fixture f;
    f.load(R"(input.isDown("Spcae");)");
    CHECK(f.error().contains("unknown key: Spcae"));
    f.load(R"(input.mouseButtonDown("W");)");
    CHECK(f.error().contains("unknown mouse button: W"));
    f.load("input.wasPressed();");
    CHECK(f.error().contains("expected a key"));
}
