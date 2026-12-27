#include "gengine/core/field_value.hh"

#include <cmath>
#include <cstddef>
#include <utility>

#include "gengine/core/assert.hh"

namespace ge {
    namespace {
        constexpr std::size_t kKindCount = std::variant_size_v<FieldValue>;

        template <std::size_t... I>
        constexpr bool kinds_match(std::index_sequence<I...>) {
            return ((field_kind_of<std::variant_alternative_t<I, FieldValue>>() == static_cast<FieldKind>(I)) && ...);
        }
        static_assert(static_cast<std::size_t>(FieldKind::Guid) + 1 == kKindCount);
        static_assert(kinds_match(std::make_index_sequence<kKindCount>{}));

        // Reads the alternative whose index is `kind`.
        template <std::size_t I = 0>
        FieldValue read(const void* at, std::size_t kind) {
            if constexpr (I < kKindCount) {
                if (kind == I) {
                    return *static_cast<const std::variant_alternative_t<I, FieldValue>*>(at);
                }
                return read<I + 1>(at, kind);
            } else {
                GE_ASSERT(false && "unknown FieldKind");
                return {};
            }
        }
    }  // namespace

    FieldKind kind_of(const FieldValue& value) { return static_cast<FieldKind>(value.index()); }

    FieldValue get_field(const void* object, const FieldInfo& field) {
        return read(field_ptr(object, field), static_cast<std::size_t>(field.kind));
    }

    bool set_field(void* object, const FieldInfo& field, const FieldValue& value) {
        if (kind_of(value) != field.kind) {
            return false;
        }
        std::visit([at = field_ptr(object, field)]<typename T>(const T& v) { *static_cast<T*>(at) = v; }, value);
        return true;
    }

    bool equal(const FieldValue& a, const FieldValue& b) { return a == b; }

    bool is_finite(const FieldValue& value) {
        return std::visit(
            []<typename T>(const T& v) {
                if constexpr (std::is_same_v<T, f32>) {
                    return std::isfinite(v);
                } else if constexpr (std::is_same_v<T, Vec3>) {
                    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
                } else if constexpr (std::is_same_v<T, Vec4> || std::is_same_v<T, Quat>) {
                    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z) && std::isfinite(v.w);
                } else {
                    return true;
                }
            },
            value);
    }
}  // namespace ge
