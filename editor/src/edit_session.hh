#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

#include "gengine/assets/formats.hh"
#include "gengine/core/error.hh"
#include "gengine/core/field_value.hh"
#include "gengine/scene/world.hh"

namespace ge::editor {
    // The open scene and every way to change it. The UI reads world() and edits only through these functions, so the
    // rules and the unsaved flag live in one place, and undo (M8) has one place to record.
    //
    // A refused edit changes nothing: a stale entity gives NotFound, anything else InvalidArgument. An edit that would
    // change nothing succeeds without marking the scene unsaved.
    class EditSession {
    public:
        // Starts with new_scene(). Registers the engine's components.
        EditSession();

        [[nodiscard]] const scene::World& world() const { return world_; }
        // Null when nothing is selected; never stale.
        [[nodiscard]] scene::Entity selection() const { return selection_; }
        // Not an edit. A stale or null entity clears the selection.
        void select(scene::Entity entity);
        [[nodiscard]] bool unsaved() const { return unsaved_; }
        // Where the scene was opened from or last saved to.
        [[nodiscard]] const std::optional<std::filesystem::path>& path() const { return path_; }
        // Brings every WorldTransform up to date. Not an edit.
        void update_transforms();

        // Adds "Entity" below parent (null: as a root) and selects it.
        Result<scene::Entity> create_entity(scene::Entity parent = {});
        // How many entities destroy() would take along; 0 for a stale entity.
        [[nodiscard]] u32 descendant_count(scene::Entity entity) const;
        // Also destroys every descendant. Never asks; see DeletePrompt.
        Result<void> destroy(scene::Entity entity);
        Result<void> rename(scene::Entity entity, std::string name);
        // Null new_parent: makes it a root. Keeps the entity's place in the world, exactly unless the new parent
        // combines a rotation with a non-uniform scale (that can need shear, which Transform cannot hold). Refused if
        // new_parent is the entity or below it, or if either has a scale of zero.
        Result<void> reparent(scene::Entity entity, scene::Entity new_parent);
        Result<void> add_component(scene::Entity entity, std::string_view type);
        Result<void> remove_component(scene::Entity entity, std::string_view type);
        Result<void> set_field(scene::Entity entity, std::string_view type, std::string_view field,
                               const FieldValue& value);
        // Adds the scene's entities below one new root and selects the root.
        Result<scene::Entity> add_cooked_scene(const assets::SceneData& scene, std::string_view root_name);

        // Replaces the scene with one camera. There is nothing to save yet, so it is not unsaved.
        void new_scene();
        // On failure the current scene stays.
        Result<void> open(const std::filesystem::path& path);
        // On failure the old file, path() and unsaved() stay.
        Result<void> save(const std::filesystem::path& path);

    private:
        // An entity with a Name, a default Transform and a persistent id.
        scene::Entity add_entity(std::string_view name, scene::Entity parent);

        scene::World world_;
        scene::Entity selection_;
        std::optional<std::filesystem::path> path_;
        bool unsaved_ = false;
    };
}  // namespace ge::editor
