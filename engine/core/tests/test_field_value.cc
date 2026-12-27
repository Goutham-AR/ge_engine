#include <doctest/doctest.h>

#include <array>
#include <limits>
#include <string>

#include "gengine/core/field_value.hh"
#include "gengine/core/reflect.hh"

using namespace ge;

namespace {
    struct AllKinds {
        f32 speed = 1.0f;
        u32 count = 0;
        bool enabled = false;
        Vec3 position;
        Vec4 color;
        Quat rotation;
        std::string label;
        Guid asset;
    };

    const TypeInfo& all_kinds() {
        reflect<AllKinds>("AllKinds")
            .field("speed", &AllKinds::speed)
            .field("count", &AllKinds::count)
            .field("enabled", &AllKinds::enabled)
            .field("position", &AllKinds::position)
            .field("color", &AllKinds::color)
            .field("rotation", &AllKinds::rotation)
            .field("label", &AllKinds::label)
            .field("asset", &AllKinds::asset);
        return *type_info<AllKinds>();
    }
}  // namespace

TEST_CASE("every field kind reads back what was written") {
    const TypeInfo& info = all_kinds();
    const std::array values{FieldValue{2.5f},
                            FieldValue{7U},
                            FieldValue{true},
                            FieldValue{Vec3{1, 2, 3}},
                            FieldValue{Vec4{1, 2, 3, 4}},
                            FieldValue{Quat{0.5f, 0.5f, 0.5f, 0.5f}},
                            FieldValue{std::string("crate")},
                            FieldValue{Guid::generate()}};
    REQUIRE(info.fields.size() == values.size());
    AllKinds object;
    for (std::size_t i = 0; i < values.size(); ++i) {
        const FieldInfo& field = info.fields[i];
        CAPTURE(field.name);
        CHECK(kind_of(values.at(i)) == field.kind);
        CHECK_FALSE(equal(get_field(&object, field), values.at(i)));
        CHECK(set_field(&object, field, values.at(i)));
        CHECK(equal(get_field(&object, field), values.at(i)));
    }
    CHECK(object.speed == 2.5f);
    CHECK(object.label == "crate");
}

TEST_CASE("a value of the wrong kind is refused") {
    AllKinds object;
    CHECK_FALSE(set_field(&object, *all_kinds().find_field("speed"), FieldValue{true}));
    CHECK(object.speed == 1.0f);
}

TEST_CASE("values of different kinds are not equal") {
    CHECK_FALSE(equal(FieldValue{1.0f}, FieldValue{1u}));
    CHECK_FALSE(equal(FieldValue{Vec4{0, 0, 0, 1}}, FieldValue{Quat{}}));
}

TEST_CASE("NaN and infinity are not finite") {
    constexpr f32 kNan = std::numeric_limits<f32>::quiet_NaN();
    constexpr f32 kInf = std::numeric_limits<f32>::infinity();
    for (const f32 bad : {kNan, kInf, -kInf}) {
        CHECK_FALSE(is_finite(FieldValue{bad}));
        CHECK_FALSE(is_finite(FieldValue{Vec3{0, 0, bad}}));
        CHECK_FALSE(is_finite(FieldValue{Vec4{0, 0, 0, bad}}));
        CHECK_FALSE(is_finite(FieldValue{Quat{bad, 0, 0, 1}}));
    }
    CHECK(is_finite(FieldValue{1.0f}));
    CHECK(is_finite(FieldValue{Vec3{1, 2, 3}}));
    CHECK(is_finite(FieldValue{7u}));
    CHECK(is_finite(FieldValue{std::string("nan")}));
}
