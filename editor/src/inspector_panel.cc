#include "inspector_panel.hh"

#include <imgui.h>
#include <imgui_stdlib.h>

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <optional>
#include <utility>
#include <variant>

#include "gengine/core/field_value.hh"
#include "gengine/core/math/common.hh"
#include "gengine/scene/components.hh"

namespace ge::editor {
    using scene::Entity;

    namespace {
        constexpr f32 kDragSpeed = 0.02f;
        constexpr f32 kDragDegrees = 0.5f;

        // Shows an asset by its source. Returns the newly chosen one, if any.
        std::optional<Guid> asset_dropdown(const Guid& current, assets::AssetType type,
                                           std::span<const assets::ManifestEntry> entries) {
            std::string preview = "None";
            if (current.valid()) {
                const auto found = std::ranges::find_if(
                    entries, [&](const assets::ManifestEntry& e) { return e.guid == current && e.type == type; });
                preview = found != entries.end() ? found->source : "missing " + to_string(current);
            }
            std::optional<Guid> chosen;
            if (ImGui::BeginCombo("##value", preview.c_str())) {
                if (ImGui::Selectable("None", !current.valid())) {
                    chosen = Guid{};
                }
                int index = 0;
                for (const AssetChoice& choice : asset_choices(entries, type)) {
                    ImGui::PushID(index++);
                    if (ImGui::Selectable(choice.label.c_str(), choice.guid == current)) {
                        chosen = choice.guid;
                    }
                    ImGui::PopID();
                }
                ImGui::EndCombo();
            }
            return chosen;
        }

        // Draws the widget for one field value and returns the new value if the user changed it.
        struct FieldWidget {
            const FieldInfo& field;
            Entity entity;
            RotationEditor& rotation;
            std::span<const assets::ManifestEntry> assets;

            std::optional<FieldValue> operator()(f32 value) const {
                if (field.hint == "unit_interval") {
                    if (ImGui::SliderFloat("##value", &value, 0.0f, 1.0f, "%.3f", ImGuiSliderFlags_AlwaysClamp)) {
                        return value;
                    }
                    return std::nullopt;
                }
                if (field.hint == "radians") {
                    f32 shown = degrees(value);
                    return ImGui::DragFloat("##value", &shown, kDragDegrees, 0.0f, 0.0f, "%.2f°")
                               ? std::optional<FieldValue>(radians(shown))
                               : std::nullopt;
                }
                return changed(ImGui::DragFloat("##value", &value, kDragSpeed), value);
            }
            std::optional<FieldValue> operator()(u32 value) const {
                return changed(ImGui::DragScalar("##value", ImGuiDataType_U32, &value), value);
            }
            std::optional<FieldValue> operator()(bool value) const {
                return changed(ImGui::Checkbox("##value", &value), value);
            }
            std::optional<FieldValue> operator()(Vec3 value) const {
                return changed(ImGui::DragFloat3("##value", &value.x, kDragSpeed), value);
            }
            std::optional<FieldValue> operator()(Vec4 value) const {
                if (field.hint == "color") {
                    constexpr ImGuiColorEditFlags kFlags =
                        ImGuiColorEditFlags_Float | ImGuiColorEditFlags_AlphaPreviewHalf;
                    return changed(ImGui::ColorEdit4("##value", &value.x, kFlags), value);
                }
                return changed(ImGui::DragFloat4("##value", &value.x, kDragSpeed), value);
            }
            std::optional<FieldValue> operator()(const Quat& value) const {
                Vec3 shown = rotation.degrees_for(entity, value);
                if (!ImGui::DragFloat3("##value", &shown.x, kDragDegrees, 0.0f, 0.0f, "%.2f°")) {
                    return std::nullopt;
                }
                return rotation.edited(entity, shown);
            }
            std::optional<FieldValue> operator()(std::string value) const {
                ImGui::InputText("##value", &value);
                // Once, when typing ends. Until then ImGui keeps the text.
                return changed(ImGui::IsItemDeactivatedAfterEdit(), std::move(value));
            }
            std::optional<FieldValue> operator()(const Guid& value) const {
                const auto type = asset_type_of_hint(field.hint);
                if (!type) {
                    ImGui::TextUnformatted(to_string(value).c_str());
                    return std::nullopt;
                }
                if (const auto chosen = asset_dropdown(value, *type, assets)) {
                    return *chosen;
                }
                return std::nullopt;
            }

        private:
            template <typename T>
            static std::optional<FieldValue> changed(bool is_changed, T&& value) {
                return is_changed ? std::optional<FieldValue>(std::forward<T>(value)) : std::nullopt;
            }
        };

        void draw_add_component(const EditSession& session, EditQueue& queue) {
            if (ImGui::Button("+ Add component")) {
                ImGui::OpenPopup("add component");
            }
            if (!ImGui::BeginPopup("add component")) {
                return;
            }
            const Entity entity = session.selection();
            bool any = false;
            for (const scene::ComponentType& type : scene::component_types()) {
                if (type.get_const(session.world(), entity) != nullptr) {
                    continue;
                }
                any = true;
                if (ImGui::MenuItem(type.info->name.c_str())) {
                    queue.push(
                        [entity, name = type.info->name](EditSession& s) { return s.add_component(entity, name); });
                }
            }
            if (!any) {
                ImGui::TextDisabled("It has every component");
            }
            ImGui::EndPopup();
        }
    }  // namespace

    std::optional<assets::AssetType> asset_type_of_hint(std::string_view hint) {
        if (hint == "asset:mesh") {
            return assets::AssetType::Mesh;
        }
        if (hint == "asset:texture") {
            return assets::AssetType::Texture;
        }
        if (hint == "asset:script") {
            return assets::AssetType::Script;
        }
        return std::nullopt;
    }

    std::vector<AssetChoice> asset_choices(std::span<const assets::ManifestEntry> entries, assets::AssetType type) {
        std::vector<AssetChoice> choices;
        for (const assets::ManifestEntry& entry : entries) {
            if (entry.type == type) {
                choices.push_back({.guid = entry.guid, .label = entry.source});
            }
        }
        std::ranges::sort(choices, {}, &AssetChoice::label);
        return choices;
    }

    Vec3 RotationEditor::degrees_for(Entity entity, const Quat& current) {
        if (entity != entity_ || !(current == rotation_)) {
            const Vec3 angles = to_euler(current);
            entity_ = entity;
            rotation_ = current;
            // Conversion noise would show as -0.00.
            const auto shown = [](f32 radians) {
                const f32 value = degrees(radians);
                return std::abs(value) < 5e-4f ? 0.0f : value;
            };
            degrees_ = {shown(angles.x), shown(angles.y), shown(angles.z)};
        }
        return degrees_;
    }

    Quat RotationEditor::edited(Entity entity, const Vec3& degrees) {
        entity_ = entity;
        degrees_ = degrees;
        rotation_ = from_euler({radians(degrees.x), radians(degrees.y), radians(degrees.z)});
        return rotation_;
    }

    void InspectorPanel::draw(const EditSession& session, EditQueue& queue,
                              std::span<const assets::ManifestEntry> assets) {
        const Entity entity = session.selection();
        if (!entity.valid()) {
            ImGui::TextDisabled("Nothing selected");
            return;
        }
        // Different IDs per entity, so a widget being edited does not carry over to the next selection.
        ImGui::PushID(static_cast<int>(entity.index));
        ImGui::PushID(static_cast<int>(entity.generation));
        for (const scene::ComponentType& type : scene::component_types()) {
            if (type.get_const(session.world(), entity) != nullptr) {
                draw_component(session, type, queue, assets);
            }
        }
        ImGui::Spacing();
        draw_add_component(session, queue);
        ImGui::PopID();
        ImGui::PopID();
    }

    void InspectorPanel::draw_component(const EditSession& session, const scene::ComponentType& type, EditQueue& queue,
                                        std::span<const assets::ManifestEntry> assets) {
        const Entity entity = session.selection();
        const std::string& name = type.info->name;
        ImGui::PushID(name.c_str());
        const f32 menu_x = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - ImGui::CalcTextSize("...").x -
                           (2.0f * ImGui::GetStyle().FramePadding.x);
        const bool open =
            ImGui::CollapsingHeader(name.c_str(), ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_AllowOverlap);
        if (type.removable) {
            ImGui::SameLine(menu_x);
            if (ImGui::SmallButton("...")) {
                ImGui::OpenPopup("component menu");
            }
            if (ImGui::BeginPopup("component menu")) {
                if (ImGui::MenuItem("Remove component")) {
                    queue.push(
                        [entity, type_name = name](EditSession& s) { return s.remove_component(entity, type_name); });
                }
                ImGui::EndPopup();
            }
        }
        if (open && ImGui::BeginTable("fields", 2, ImGuiTableFlags_SizingStretchProp)) {
            ImGui::TableSetupColumn("name", ImGuiTableColumnFlags_WidthStretch, 0.35f);
            ImGui::TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch, 0.65f);
            const void* component = type.get_const(session.world(), entity);
            for (const FieldInfo& field : type.info->fields) {
                ImGui::PushID(field.name.c_str());
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::AlignTextToFramePadding();
                ImGui::TextUnformatted(field.name.c_str());
                ImGui::TableNextColumn();
                ImGui::SetNextItemWidth(-FLT_MIN);
                const FieldWidget widget{.field = field, .entity = entity, .rotation = rotation_, .assets = assets};
                if (auto edited = std::visit(widget, get_field(component, field))) {
                    queue.push([entity, type_name = name, field_name = field.name, value = std::move(*edited)](
                                   EditSession& s) { return s.set_field(entity, type_name, field_name, value); });
                }
                ImGui::PopID();
            }
            ImGui::EndTable();
        }
        ImGui::PopID();
    }
}  // namespace ge::editor
