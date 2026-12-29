#include "gengine/scene/scene_text_io.hh"

#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "gengine/core/field_value.hh"
#include "gengine/scene/component_registry.hh"
#include "gengine/scene/components.hh"

namespace ge::scene {
    namespace {
        Result<void> read_component(World& world, Entity entity, const assets::SceneTextComponent& text) {
            const ComponentType* type = find_component_type(text.type);
            if (type == nullptr) {
                return make_error(ErrorCode::InvalidArgument,
                                  "line {}: unknown component {} (is its game module loaded?)", text.line, text.type);
            }
            void* component = type->add(world, entity);
            for (const assets::SceneTextField& field : text.fields) {
                const FieldInfo* info = type->info->find_field(field.name);
                if (info == nullptr) {
                    return make_error(ErrorCode::InvalidArgument, "line {}: {} has no field {}", field.line, text.type,
                                      field.name);
                }
                const auto value = assets::parse_value(info->kind, field.value);
                if (!value) {
                    return make_error(ErrorCode::InvalidArgument, "line {}: {}.{}: {}", field.line, text.type,
                                      field.name, value.error().message);
                }
                set_field(component, *info, *value);
            }
            return {};
        }

        // The id of the parent that a scene file can name, or 0.
        u64 parent_id(const World& world, Entity entity) {
            const auto* parent = world.get<Parent>(entity);
            if (parent == nullptr || !world.has<Transform>(parent->entity)) {
                return 0;
            }
            const auto* id = world.get<PersistentId>(parent->entity);
            return id != nullptr ? id->value : 0;
        }

        Result<assets::SceneTextEntity> write_entity(const World& world, Entity entity) {
            const auto* id = world.get<PersistentId>(entity);
            if (id == nullptr || id->value == 0) {
                return make_error(ErrorCode::InvalidArgument, "entity {} has no persistent id", entity.index);
            }
            const auto* name = world.get<Name>(entity);
            const std::string label = name != nullptr ? name->value : std::format("entity {}", entity.index);

            assets::SceneTextEntity out{.id = id->value, .parent = parent_id(world, entity)};
            for (const ComponentType& type : component_types()) {
                const void* component = type.get_const(world, entity);
                if (component == nullptr) {
                    if (!type.removable) {
                        return make_error(ErrorCode::InvalidArgument, "{} has no {}", label, type.info->name);
                    }
                    continue;
                }
                assets::SceneTextComponent& written = out.components.emplace_back();
                written.type = type.info->name;
                for (const FieldInfo& field : type.info->fields) {
                    const FieldValue value = get_field(component, field);
                    if (!is_finite(value)) {
                        return make_error(ErrorCode::InvalidArgument, "{}: {}.{} is not a finite number", label,
                                          type.info->name, field.name);
                    }
                    written.fields.push_back({.name = field.name, .value = assets::format_value(value)});
                }
            }
            return out;
        }
    }  // namespace

    u32 assign_persistent_ids(World& world) {
        std::unordered_set<u64> used{0};
        world.each<PersistentId>([&](Entity, const PersistentId& id) { used.insert(id.value); });
        std::vector<Entity> missing;
        world.each<Transform>([&](Entity entity, const Transform&) {
            const auto* id = world.get<PersistentId>(entity);
            if (id == nullptr || id->value == 0) {
                missing.push_back(entity);
            }
        });
        for (const Entity entity : missing) {
            u64 id = 0;
            while (!used.insert(id).second) {
                id = Guid::generate().lo;
            }
            world.add<PersistentId>(entity, id);
        }
        return static_cast<u32>(missing.size());
    }

    Result<assets::SceneText> to_scene_text(const World& world) {
        std::vector<Entity> entities;
        world.each<Transform>([&](Entity entity, const Transform&) { entities.push_back(entity); });
        assets::SceneText scene;
        std::unordered_set<u64> ids;
        for (const Entity entity : entities) {
            auto written = write_entity(world, entity);
            if (!written) {
                return std::unexpected(std::move(written.error()));
            }
            if (!ids.insert(written->id).second) {
                return make_error(ErrorCode::InvalidArgument, "two entities have the persistent id {:016x}",
                                  written->id);
            }
            scene.entities.push_back(std::move(*written));
        }
        return scene;
    }

    Result<World> from_scene_text(const assets::SceneText& scene) {
        World world;
        std::unordered_map<u64, Entity> by_id;
        for (const assets::SceneTextEntity& text : scene.entities) {
            const Entity entity = world.create();
            by_id.emplace(text.id, entity);
            world.add<PersistentId>(entity, text.id);
            for (const assets::SceneTextComponent& component : text.components) {
                if (auto ok = read_component(world, entity, component); !ok) {
                    return std::unexpected(std::move(ok.error()));
                }
            }
            for (const ComponentType& type : component_types()) {
                if (!type.removable && type.get_const(world, entity) == nullptr) {
                    return make_error(ErrorCode::InvalidArgument, "line {}: the entity has no {}", text.line,
                                      type.info->name);
                }
            }
        }
        // Parents second: entities are in the order of their ids, so a parent may come after its children.
        for (const assets::SceneTextEntity& text : scene.entities) {
            if (text.parent == 0) {
                continue;
            }
            const auto parent = by_id.find(text.parent);
            if (parent == by_id.end()) {
                return make_error(ErrorCode::InvalidArgument, "line {}: parent {:016x} is not in the scene", text.line,
                                  text.parent);
            }
            world.add<Parent>(by_id.at(text.id), parent->second);
        }
        return world;
    }
}  // namespace ge::scene
