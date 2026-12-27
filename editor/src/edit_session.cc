#include "edit_session.hh"

#include <algorithm>
#include <format>
#include <span>
#include <utility>

#include "gengine/assets/scene_text.hh"
#include "gengine/core/file_io.hh"
#include "gengine/core/math/transform.hh"
#include "gengine/scene/component_registry.hh"
#include "gengine/scene/components.hh"
#include "gengine/scene/hierarchy.hh"
#include "gengine/scene/instantiate.hh"
#include "gengine/scene/scene_text_io.hh"

namespace ge::editor {
    using scene::ComponentType;
    using scene::Entity;

    namespace {
        Result<void> check_alive(const scene::World& world, Entity entity) {
            if (!world.alive(entity)) {
                return make_error(ErrorCode::NotFound, "the entity no longer exists");
            }
            return {};
        }

        // Every entity of a session has a Name: it cannot be removed, and scenes without one do not load.
        const std::string& name_of(const scene::World& world, Entity entity) {
            return world.get<scene::Name>(entity)->value;
        }

        Result<const ComponentType*> find_type(std::string_view name) {
            const ComponentType* type = scene::find_component_type(name);
            if (type == nullptr) {
                return make_error(ErrorCode::InvalidArgument, "there is no component called {}", name);
            }
            return type;
        }

        Result<void> check_text_length(std::string_view text) {
            if (text.size() > assets::kMaxNameLength) {
                return make_error(ErrorCode::InvalidArgument, "the text is longer than {} bytes",
                                  assets::kMaxNameLength);
            }
            return {};
        }

        // The transform that puts something at `world` when it is a child of `parent`. Null if either has a zero scale.
        std::optional<Trs> relative_to(const Mat4& parent, const Mat4& world) {
            const auto axis_length = [](const Mat4& m, int axis) {
                return length(Vec3{m[axis].x, m[axis].y, m[axis].z});
            };
            for (int axis = 0; axis < 3; ++axis) {
                if (axis_length(parent, axis) == 0.0f || axis_length(world, axis) == 0.0f) {
                    return std::nullopt;
                }
            }
            // inverse() refuses small determinants, and a parent in millimetres has one of 1e-9. So the axes are
            // brought to length 1 before inverting, and the scale is undone afterwards.
            const Mat4 unscale =
                scaling({1.0f / axis_length(parent, 0), 1.0f / axis_length(parent, 1), 1.0f / axis_length(parent, 2)});
            const auto to_parent = inverse(parent * unscale);
            if (!to_parent) {
                return std::nullopt;
            }
            const Trs local = decompose(unscale * *to_parent * world);
            if (!is_finite(local.translation) || !is_finite(local.rotation) || !is_finite(local.scale)) {
                return std::nullopt;
            }
            return local;
        }
    }  // namespace

    EditSession::EditSession() {
        scene::register_components();
        new_scene();
    }

    void EditSession::select(Entity entity) { selection_ = world_.alive(entity) ? entity : Entity{}; }

    void EditSession::update_transforms() { scene::update_world_transforms(world_); }

    Entity EditSession::add_entity(std::string_view name, Entity parent) {
        const Entity entity = world_.create();
        world_.add<scene::Name>(entity, std::string{name});
        world_.add<scene::Transform>(entity);
        if (parent.valid()) {
            world_.add<scene::Parent>(entity, parent);
        }
        scene::assign_persistent_ids(world_);
        return entity;
    }

    Result<Entity> EditSession::create_entity(Entity parent) {
        if (parent.valid()) {
            if (auto ok = check_alive(world_, parent); !ok) {
                return std::unexpected(std::move(ok.error()));
            }
        }
        const Entity entity = add_entity("Entity", parent);
        selection_ = entity;
        unsaved_ = true;
        return entity;
    }

    u32 EditSession::descendant_count(Entity entity) const {
        return static_cast<u32>(scene::descendants(world_, entity).size());
    }

    Result<void> EditSession::destroy(Entity entity) {
        if (auto ok = check_alive(world_, entity); !ok) {
            return ok;
        }
        scene::destroy_hierarchy(world_, entity);
        select(selection_);  // clears it if it was destroyed
        unsaved_ = true;
        return {};
    }

    Result<void> EditSession::rename(Entity entity, std::string name) {
        return set_field(entity, "Name", "value", std::move(name));
    }

    Result<void> EditSession::reparent(Entity entity, Entity new_parent) {
        if (auto ok = check_alive(world_, entity); !ok) {
            return ok;
        }
        const auto* parent = world_.get<scene::Parent>(entity);
        if (new_parent == (parent != nullptr ? parent->entity : Entity{})) {
            return {};
        }
        Mat4 parent_matrix = Mat4::identity();
        update_transforms();
        if (new_parent.valid()) {
            if (auto ok = check_alive(world_, new_parent); !ok) {
                return ok;
            }
            const auto below = scene::descendants(world_, entity);
            if (new_parent == entity || std::ranges::find(below, new_parent) != below.end()) {
                return make_error(ErrorCode::InvalidArgument, "{} cannot be moved into itself",
                                  name_of(world_, entity));
            }
            parent_matrix = world_.get<scene::WorldTransform>(new_parent)->matrix;
        }
        const auto local = relative_to(parent_matrix, world_.get<scene::WorldTransform>(entity)->matrix);
        if (!local) {
            return make_error(ErrorCode::InvalidArgument,
                              "{} cannot be moved: it or its new parent has a scale of zero", name_of(world_, entity));
        }
        *world_.get<scene::Transform>(entity) = {
            .translation = local->translation, .rotation = local->rotation, .scale = local->scale};
        if (new_parent.valid()) {
            world_.add<scene::Parent>(entity, new_parent);
        } else {
            world_.remove<scene::Parent>(entity);
        }
        unsaved_ = true;
        return {};
    }

    Result<void> EditSession::add_component(Entity entity, std::string_view type) {
        if (auto ok = check_alive(world_, entity); !ok) {
            return ok;
        }
        const auto found = find_type(type);
        if (!found) {
            return std::unexpected(found.error());
        }
        if ((*found)->get(world_, entity) != nullptr) {
            return make_error(ErrorCode::InvalidArgument, "{} already has a {}", name_of(world_, entity), type);
        }
        (*found)->add(world_, entity);
        unsaved_ = true;
        return {};
    }

    Result<void> EditSession::remove_component(Entity entity, std::string_view type) {
        if (auto ok = check_alive(world_, entity); !ok) {
            return ok;
        }
        const auto found = find_type(type);
        if (!found) {
            return std::unexpected(found.error());
        }
        if (!(*found)->removable) {
            return make_error(ErrorCode::InvalidArgument, "every entity needs a {}", type);
        }
        if (!(*found)->remove(world_, entity)) {
            return make_error(ErrorCode::InvalidArgument, "{} has no {}", name_of(world_, entity), type);
        }
        unsaved_ = true;
        return {};
    }

    Result<void> EditSession::set_field(Entity entity, std::string_view type, std::string_view field,
                                        const FieldValue& value) {
        if (auto ok = check_alive(world_, entity); !ok) {
            return ok;
        }
        const auto found = find_type(type);
        if (!found) {
            return std::unexpected(found.error());
        }
        void* component = (*found)->get(world_, entity);
        if (component == nullptr) {
            return make_error(ErrorCode::InvalidArgument, "{} has no {}", name_of(world_, entity), type);
        }
        const FieldInfo* info = (*found)->info->find_field(field);
        if (info == nullptr || info->kind != kind_of(value)) {
            return make_error(ErrorCode::InvalidArgument, "{} has no field {} of that kind", type, field);
        }
        if (!is_finite(value)) {
            return make_error(ErrorCode::InvalidArgument, "{}.{} must be a finite number", type, field);
        }
        if (const auto* text = std::get_if<std::string>(&value)) {
            if (auto ok = check_text_length(*text); !ok) {
                return ok;
            }
        }
        if (equal(get_field(component, *info), value)) {
            return {};
        }
        ge::set_field(component, *info, value);
        unsaved_ = true;
        return {};
    }

    Result<Entity> EditSession::add_cooked_scene(const assets::SceneData& scene, std::string_view root_name) {
        if (auto ok = check_text_length(root_name); !ok) {
            return std::unexpected(std::move(ok.error()));
        }
        const Entity root = add_entity(root_name, {});
        scene::instantiate(world_, scene, root);
        scene::assign_persistent_ids(world_);
        selection_ = root;
        unsaved_ = true;
        return root;
    }

    void EditSession::new_scene() {
        world_ = scene::World{};
        const Entity camera = add_entity("Camera", {});
        world_.get<scene::Transform>(camera)->translation = Vec3{0.0f, 1.5f, 6.0f};
        world_.add<scene::Camera>(camera);
        selection_ = {};
        path_.reset();
        unsaved_ = false;
    }

    Result<void> EditSession::open(const std::filesystem::path& path) {
        const auto text = read_text(path);
        if (!text) {
            return std::unexpected(text.error());
        }
        auto world = assets::parse_scene_text(*text).and_then(scene::from_scene_text);
        if (!world) {
            return make_error(world.error().code, "{}: {}", path.filename().string(), world.error().message);
        }
        world_ = std::move(*world);
        selection_ = {};
        path_ = path;
        unsaved_ = false;
        return {};
    }

    Result<void> EditSession::save(const std::filesystem::path& path) {
        const auto scene = scene::to_scene_text(world_);
        if (!scene) {
            return std::unexpected(scene.error());
        }
        const std::string text = assets::write_scene_text(*scene);
        if (auto written = write_file(path, std::as_bytes(std::span{text})); !written) {
            return written;
        }
        path_ = path;
        unsaved_ = false;
        return {};
    }
}  // namespace ge::editor
