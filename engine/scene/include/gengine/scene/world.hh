#pragma once

// Archetype ECS: entities with the same set of component types share an archetype, which stores
// each component type in its own contiguous column. Queries walk those columns directly.

#include <array>
#include <bitset>
#include <cstddef>
#include <memory>
#include <new>
#include <span>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

#include "gengine/core/type_key.hh"
#include "gengine/core/types.hh"
#include "gengine/scene/entity.hh"

namespace ge::scene {
    inline constexpr u32 kMaxComponentTypes = 64;
    using ComponentMask = std::bitset<kMaxComponentTypes>;

    namespace detail {
        struct ComponentInfo {
            std::size_t size = 0;
            std::size_t align = 0;
            void (*move_construct)(void* dst, void* src) noexcept = nullptr;
            void (*destroy)(void* object) noexcept = nullptr;
        };

        // The type's id: the next free one (asserting there are at most kMaxComponentTypes), or the one it already has
        // from another library in the process. Thread-safe.
        u32 register_component(const TypeKey& key, const ComponentInfo& info);
        const ComponentInfo& component_info(u32 id);

        class Archetype;

        // One archetype's rows as seen by a query: entity ids plus one column base per requested component.
        struct ArchetypeView {
            const Entity* entities = nullptr;
            u32 count = 0;
            void* const* columns = nullptr;
        };
    }  // namespace detail

    template <typename T>
    u32 component_id_unqualified();

    // Process-wide id for component type T (cv/ref qualifiers ignored), assigned on first use.
    template <typename T>
    u32 component_id() {
        if constexpr (!std::is_same_v<T, std::remove_cvref_t<T>>) {
            return component_id<std::remove_cvref_t<T>>();  // const A and A are one component
        } else {
            return component_id_unqualified<T>();
        }
    }

    template <typename T>
    u32 component_id_unqualified() {
        static_assert(std::is_nothrow_move_constructible_v<T>, "components must be nothrow-movable");
        static const u32 id = detail::register_component(
            type_key<T>(),
            detail::ComponentInfo{
                .size = sizeof(T),
                .align = alignof(T),
                .move_construct = [](void* dst,
                                     void* src) noexcept { ::new (dst) T(std::move(*static_cast<T*>(src))); },
                .destroy = [](void* object) noexcept { static_cast<T*>(object)->~T(); },
            });
        return id;
    }

    class World {
    public:
        World();
        ~World();
        World(const World&) = delete;
        World& operator=(const World&) = delete;
        World(World&&) noexcept;
        World& operator=(World&&) noexcept;

        Entity create();
        // False if the entity is stale. Destroys its components.
        bool destroy(Entity entity);
        [[nodiscard]] bool alive(Entity entity) const;
        // Number of live entities.
        [[nodiscard]] u32 size() const { return live_count_; }
        // True while inside each(); structural changes (create/destroy/add/remove) are then forbidden.
        [[nodiscard]] bool iterating() const { return iterating_ > 0; }

        // Adds T (or replaces an existing T). Null if the entity is stale. args brace-initialise T, so an aggregate
        // component may be given only its leading fields; the rest keep their default member initialisers.
        template <typename T, typename... Args>
        T* add(Entity entity, Args&&... args) {
            const u32 id = component_id<T>();
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"  // trailing fields have defaults (see above)
            if (T* existing = static_cast<T*>(get_raw(entity, id)); existing != nullptr) {
                *existing = T{std::forward<Args>(args)...};
                return existing;
            }
            T value{std::forward<Args>(args)...};  // built first: args may refer to the entity's other components
#pragma GCC diagnostic pop
            return static_cast<T*>(add_raw(entity, id, &value));
        }

        // False if the entity is stale or has no T.
        template <typename T>
        bool remove(Entity entity) {
            return remove_raw(entity, component_id<T>());
        }

        template <typename T>
        [[nodiscard]] T* get(Entity entity) {
            return static_cast<T*>(get_raw(entity, component_id<T>()));
        }
        template <typename T>
        [[nodiscard]] const T* get(Entity entity) const {
            return static_cast<const T*>(get_raw(entity, component_id<T>()));
        }
        template <typename T>
        [[nodiscard]] bool has(Entity entity) const {
            return get_raw(entity, component_id<T>()) != nullptr;
        }

        // Calls fn(Entity, Ts&...) for every entity that has all of Ts.
        template <typename... Ts, typename F>
        void each(F&& fn) {
            each_impl<Ts...>(fn);
        }
        // Const overload: fn(Entity, const Ts&...).
        template <typename... Ts, typename F>
        void each(F&& fn) const {
            each_impl<Ts...>(
                [&](Entity entity, Ts&... components) { fn(entity, static_cast<const Ts&>(components)...); });
        }

    private:
        struct Record {
            u32 generation = 1;
            u32 archetype = 0;
            u32 row = 0;
            bool alive = false;
        };

        template <typename... Ts, typename F>
        void each_impl(F&& fn) const {
            static_assert(sizeof...(Ts) > 0, "each needs at least one component type");
            const std::array<u32, sizeof...(Ts)> ids{component_id<Ts>()...};
            ++iterating_;
            for_each_archetype(ids, [&](const detail::ArchetypeView& view) {
                // view.columns is in the order of Ts.
                [&]<std::size_t... I>(std::index_sequence<I...>) {
                    for (u32 row = 0; row < view.count; ++row) {
                        fn(view.entities[row], static_cast<Ts*>(view.columns[I])[row]...);
                    }
                }(std::index_sequence_for<Ts...>{});
            });
            --iterating_;
        }

        // Calls visit once per archetype holding every id, with columns in the order of ids.
        template <typename Visit>
        void for_each_archetype(std::span<const u32> ids, Visit&& visit) const {
            for_each_archetype_raw(ids, &visit, [](void* context, const detail::ArchetypeView& view) {
                (*static_cast<std::remove_reference_t<Visit>*>(context))(view);
            });
        }
        void for_each_archetype_raw(std::span<const u32> ids, void* context,
                                    void (*visit)(void*, const detail::ArchetypeView&)) const;

        [[nodiscard]] const Record* record(Entity entity) const;
        [[nodiscard]] void* get_raw(Entity entity, u32 id) const;
        void* add_raw(Entity entity, u32 id, void* value);
        bool remove_raw(Entity entity, u32 id);
        u32 find_or_create_archetype(const ComponentMask& mask);
        // Moves the entity's row into another archetype; the components only in the destination are left
        // unconstructed except `added`, which is move-constructed from added_value.
        void move_entity(Entity entity, u32 to_archetype, u32 added_id, void* added_value);
        void remove_row(u32 archetype, u32 row);

        std::vector<Record> records_;
        std::vector<u32> free_;
        std::vector<std::unique_ptr<detail::Archetype>> archetypes_;
        std::unordered_map<u64, u32> archetype_by_mask_;
        u32 live_count_ = 0;
        mutable u32 iterating_ = 0;  // mutable: const each() also marks iteration
    };
}  // namespace ge::scene
