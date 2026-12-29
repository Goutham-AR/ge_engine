#pragma once

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "edit_queue.hh"
#include "edit_session.hh"
#include "gengine/assets/manifest.hh"
#include "gengine/core/math/quat.hh"
#include "gengine/core/math/vec.hh"
#include "gengine/scene/component_registry.hh"

namespace ge::editor {
    struct AssetChoice {
        Guid guid;
        std::string label;  // the source, such as "truck.gltf#mesh0"
    };

    // The assets of one type, sorted by source.
    std::vector<AssetChoice> asset_choices(std::span<const assets::ManifestEntry> entries, assets::AssetType type);

    // What a Guid field with this reflection hint refers to; nullopt if the inspector cannot offer such assets.
    std::optional<assets::AssetType> asset_type_of_hint(std::string_view hint);

    // Shows a rotation as Euler angles in degrees. Many angles describe the same rotation, so converting back every
    // frame would make typed numbers jump; this keeps them until something else changes the rotation.
    class RotationEditor {
    public:
        // The angles to show for the entity's current rotation.
        Vec3 degrees_for(scene::Entity entity, const Quat& current);
        // The rotation for angles the user entered, which are then remembered.
        Quat edited(scene::Entity entity, const Vec3& degrees);

    private:
        scene::Entity entity_;
        Quat rotation_;
        Vec3 degrees_;
    };

    // The selected entity's components. Fields are drawn by kind and hint, so a new component needs no code here.
    class InspectorPanel {
    public:
        // Draws into the current ImGui window. `assets` fills the asset lists.
        //
        // Draw it after the hierarchy panel: clicking another entity ends typing here, and the typed text is applied
        // only if the old entity's field is drawn once more in that frame, before the selection changes.
        void draw(const EditSession& session, EditQueue& queue, std::span<const assets::ManifestEntry> assets);

    private:
        void draw_component(const EditSession& session, const scene::ComponentType& type, EditQueue& queue,
                            std::span<const assets::ManifestEntry> assets);

        RotationEditor rotation_;
    };
}  // namespace ge::editor
