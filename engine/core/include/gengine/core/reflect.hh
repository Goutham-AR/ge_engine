#pragma once

// Explicit runtime reflection: types register their fields once with
//   reflect<Transform>("Transform").field("translation", &Transform::translation);
// Editors and serializers then walk TypeInfo::fields generically. There is no code generation.

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#include "gengine/core/guid.hh"
#include "gengine/core/math/quat.hh"
#include "gengine/core/math/vec.hh"
#include "gengine/core/types.hh"

namespace ge {
    enum class FieldKind : u8 { F32, U32, Bool, Vec3, Vec4, Quat, String, Guid };

    template <typename T>
    constexpr FieldKind field_kind_of() {
        if constexpr (std::is_same_v<T, f32>) {
            return FieldKind::F32;
        } else if constexpr (std::is_same_v<T, u32>) {
            return FieldKind::U32;
        } else if constexpr (std::is_same_v<T, bool>) {
            return FieldKind::Bool;
        } else if constexpr (std::is_same_v<T, Vec3>) {
            return FieldKind::Vec3;
        } else if constexpr (std::is_same_v<T, Vec4>) {
            return FieldKind::Vec4;
        } else if constexpr (std::is_same_v<T, Quat>) {
            return FieldKind::Quat;
        } else if constexpr (std::is_same_v<T, std::string>) {
            return FieldKind::String;
        } else if constexpr (std::is_same_v<T, Guid>) {
            return FieldKind::Guid;
        } else {
            static_assert(sizeof(T) == 0, "field type is not reflectable; extend FieldKind");
        }
    }

    struct FieldInfo {
        std::string name;
        FieldKind kind = FieldKind::F32;
        std::size_t offset = 0;
        // How an editor should show the field: "", "radians", "color", "asset:mesh" or "asset:texture".
        std::string hint;
    };

    struct TypeInfo {
        std::string name;
        std::size_t size = 0;
        std::vector<FieldInfo> fields;

        [[nodiscard]] const FieldInfo* find_field(std::string_view field_name) const;
    };

    namespace detail {
        // One address per type, used as the registry key (no RTTI needed).
        template <typename T>
        const void* type_key() {
            static const char key = 0;
            return &key;
        }

        // Registers (or re-opens) a type; the returned pointer is stable for the process lifetime.
        TypeInfo* register_type(const void* key, std::string_view name, std::size_t size);
        const TypeInfo* lookup_type(const void* key);
        // Appends a field unless one with that name already exists.
        void add_field(TypeInfo& type, std::string_view name, FieldKind kind, std::size_t offset,
                       std::string_view hint);
    }  // namespace detail

    template <typename T>
    class TypeBuilder {
    public:
        explicit TypeBuilder(TypeInfo& info) : info_(&info) {}

        template <typename M>
        TypeBuilder& field(std::string_view name, M T::* member, std::string_view hint = {}) {
            static_assert(std::is_default_constructible_v<T>, "reflected types must be default-constructible");
            const T probe{};
            const auto* base = reinterpret_cast<const std::byte*>(&probe);
            const auto* at = reinterpret_cast<const std::byte*>(&(probe.*member));
            detail::add_field(*info_, name, field_kind_of<M>(), static_cast<std::size_t>(at - base), hint);
            return *this;
        }

    private:
        TypeInfo* info_;
    };

    // Registers T under name (idempotent) and returns a builder for its fields.
    template <typename T>
    TypeBuilder<T> reflect(std::string_view name) {
        return TypeBuilder<T>{*detail::register_type(detail::type_key<T>(), name, sizeof(T))};
    }

    // Null if T was never registered.
    template <typename T>
    const TypeInfo* type_info() {
        return detail::lookup_type(detail::type_key<T>());
    }

    const TypeInfo* find_type(std::string_view name);

    inline void* field_ptr(void* object, const FieldInfo& field) {
        return static_cast<std::byte*>(object) + field.offset;
    }
    inline const void* field_ptr(const void* object, const FieldInfo& field) {
        return static_cast<const std::byte*>(object) + field.offset;
    }
}  // namespace ge
