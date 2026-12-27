#pragma once

// The list of component types that editors and scene files work with, for code that knows a component only by name.
// Registering a component fills its reflection data and adds it here:
//   register_component<Camera>("Camera").field("z_near", &Camera::z_near);

#include <span>
#include <string_view>

#include "gengine/core/reflect.hh"
#include "gengine/scene/entity.hh"
#include "gengine/scene/world.hh"

namespace ge::scene {
    struct ComponentOptions {
        bool removable = true;  // false: every entity in a scene file has it
    };

    struct ComponentType {
        const TypeInfo* info = nullptr;
        bool removable = true;
        // Adds a default T, or returns the existing one unchanged. Null if the entity is stale.
        void* (*add)(World&, Entity) = nullptr;
        // Null if the entity is stale or has no T.
        void* (*get)(World&, Entity) = nullptr;
        const void* (*get_const)(const World&, Entity) = nullptr;
        // False if the entity is stale or has no T.
        bool (*remove)(World&, Entity) = nullptr;
    };

    namespace detail {
        // Appends the type unless one with the same info is already listed.
        void add_component_type(const ComponentType& type);
    }  // namespace detail

    // Idempotent; the options of the first registration stay.
    template <typename T>
    TypeBuilder<T> register_component(std::string_view name, ComponentOptions options = {}) {
        TypeBuilder<T> builder = reflect<T>(name);
        detail::add_component_type(ComponentType{
            .info = type_info<T>(),
            .removable = options.removable,
            .add = [](World& world, Entity entity) -> void* {
                T* existing = world.get<T>(entity);
                return existing != nullptr ? existing : world.add<T>(entity);
            },
            .get = [](World& world, Entity entity) -> void* { return world.get<T>(entity); },
            .get_const = [](const World& world, Entity entity) -> const void* { return world.get<T>(entity); },
            .remove = [](World& world, Entity entity) { return world.remove<T>(entity); },
        });
        return builder;
    }

    // In registration order. The span is valid until the next registration.
    std::span<const ComponentType> component_types();
    // Null if there is none. The pointer is valid until the next registration.
    const ComponentType* find_component_type(std::string_view name);
}  // namespace ge::scene
