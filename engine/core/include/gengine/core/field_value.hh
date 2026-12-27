#pragma once

// A value of any reflected field, so editors and serializers can handle fields without knowing their types.

#include <string>
#include <type_traits>
#include <variant>

#include "gengine/core/guid.hh"
#include "gengine/core/math/quat.hh"
#include "gengine/core/math/vec.hh"
#include "gengine/core/reflect.hh"
#include "gengine/core/types.hh"

namespace ge {
    // The alternatives are in the order of FieldKind (checked in field_value.cc), so index() is the kind.
    using FieldValue = std::variant<f32, u32, bool, Vec3, Vec4, Quat, std::string, Guid>;

    FieldKind kind_of(const FieldValue& value);

    // `object` must be of the type that `field` belongs to.
    FieldValue get_field(const void* object, const FieldInfo& field);
    // False, changing nothing, if the value's kind is not the field's.
    bool set_field(void* object, const FieldInfo& field, const FieldValue& value);

    // Exact comparison; values of different kinds are never equal.
    bool equal(const FieldValue& a, const FieldValue& b);
    // False if any number in the value is NaN or infinite. Kinds without floats are always finite.
    bool is_finite(const FieldValue& value);
}  // namespace ge
