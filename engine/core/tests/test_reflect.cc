#include <doctest/doctest.h>

#include <cstddef>
#include <string>

#include "gengine/core/guid.hh"
#include "gengine/core/math/vec.hh"
#include "gengine/core/reflect.hh"

using namespace ge;

namespace {
    struct Probe {
        f32 speed = 0.0f;
        Vec3 position;
        std::string label;
        Guid asset;
        bool enabled = false;
    };

    struct Unregistered {
        u32 value = 0;
    };

    void register_probe() {
        reflect<Probe>("Probe")
            .field("speed", &Probe::speed)
            .field("position", &Probe::position)
            .field("label", &Probe::label)
            .field("asset", &Probe::asset)
            .field("enabled", &Probe::enabled);
    }
}  // namespace

TEST_CASE("reflected fields report name, kind and offset") {
    register_probe();
    const TypeInfo* info = type_info<Probe>();
    REQUIRE(info != nullptr);
    CHECK(info->name == "Probe");
    CHECK(info->size == sizeof(Probe));
    REQUIRE(info->fields.size() == 5);
    CHECK(info->fields[0].name == "speed");
    CHECK(info->fields[0].kind == FieldKind::F32);
    CHECK(info->fields[0].offset == offsetof(Probe, speed));
    CHECK(info->fields[1].kind == FieldKind::Vec3);
    CHECK(info->fields[1].offset == offsetof(Probe, position));
    CHECK(info->fields[2].kind == FieldKind::String);
    CHECK(info->fields[2].offset == offsetof(Probe, label));
    CHECK(info->fields[3].kind == FieldKind::Guid);
    CHECK(info->fields[3].offset == offsetof(Probe, asset));
    CHECK(info->fields[4].kind == FieldKind::Bool);
    CHECK(info->fields[4].offset == offsetof(Probe, enabled));
}

TEST_CASE("types are found by name and by type") {
    register_probe();
    CHECK(find_type("Probe") == type_info<Probe>());
    CHECK(find_type("NoSuchType") == nullptr);
    const TypeInfo* info = find_type("Probe");
    REQUIRE(info != nullptr);
    REQUIRE(info->find_field("label") != nullptr);
    CHECK(info->find_field("label")->kind == FieldKind::String);
    CHECK(info->find_field("missing") == nullptr);
}

TEST_CASE("field_ptr reads and writes through the registry") {
    register_probe();
    Probe probe;
    const TypeInfo* info = type_info<Probe>();
    REQUIRE(info != nullptr);
    *static_cast<f32*>(field_ptr(&probe, *info->find_field("speed"))) = 3.5f;
    CHECK(probe.speed == 3.5f);
    probe.label = "hello";
    const Probe& view = probe;
    CHECK(*static_cast<const std::string*>(field_ptr(&view, *info->find_field("label"))) == "hello");
}

TEST_CASE("registering a type twice keeps one entry") {
    register_probe();
    const std::size_t before = type_info<Probe>()->fields.size();
    reflect<Probe>("Probe").field("speed", &Probe::speed);
    CHECK(type_info<Probe>()->fields.size() == before);
    register_probe();
    CHECK(type_info<Probe>()->fields.size() == before);
}

TEST_CASE("a field keeps its hint") {
    struct Hinted {
        f32 angle = 0.0f;
        f32 plain = 0.0f;
    };
    reflect<Hinted>("Hinted").field("angle", &Hinted::angle, "radians").field("plain", &Hinted::plain);
    CHECK(type_info<Hinted>()->find_field("angle")->hint == "radians");
    CHECK(type_info<Hinted>()->find_field("plain")->hint.empty());
}

TEST_CASE("unregistered type has no info") {
    CHECK(type_info<Unregistered>() == nullptr);
    CHECK(find_type("Unregistered") == nullptr);
}
