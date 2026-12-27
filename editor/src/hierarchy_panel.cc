#include "hierarchy_panel.hh"

#include <imgui.h>
#include <imgui_stdlib.h>

#include <algorithm>
#include <cfloat>
#include <cstring>
#include <unordered_map>
#include <utility>

#include "gengine/scene/components.hh"

namespace ge::editor {
    using scene::Entity;

    namespace {
        constexpr const char* kDragType = "entity";
        constexpr const char* kDeleteDialog = "Delete entities?";

        // Null for a root, including a child whose parent was destroyed.
        Entity parent_of(const scene::World& world, Entity entity) {
            const auto* parent = world.get<scene::Parent>(entity);
            return parent != nullptr && world.alive(parent->entity) ? parent->entity : Entity{};
        }

        std::string label_of(const scene::Name& name) {
            if (name.value.empty()) {
                return "(unnamed)";
            }
            std::string label = name.value;
            std::ranges::replace_if(label, [](char c) { return static_cast<unsigned char>(c) < 0x20; }, ' ');
            return label;
        }

        bool is_ancestor(const scene::World& world, Entity ancestor, Entity entity) {
            for (Entity e = parent_of(world, entity); e.valid(); e = parent_of(world, e)) {
                if (e == ancestor) {
                    return true;
                }
            }
            return false;
        }

        // Makes the item drawn last a place to drop a row on. A null target makes the dropped entity a root.
        void accept_drop(Entity target, EditQueue& queue) {
            if (!ImGui::BeginDragDropTarget()) {
                return;
            }
            if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(kDragType); payload != nullptr) {
                Entity dragged;
                std::memcpy(&dragged, payload->Data, sizeof(dragged));
                queue.push([dragged, target](EditSession& s) { return s.reparent(dragged, target); });
            }
            ImGui::EndDragDropTarget();
        }

        void select(Entity entity, EditQueue& queue) {
            queue.push([entity](EditSession& s) -> Result<void> {
                s.select(entity);
                return {};
            });
        }
    }  // namespace

    std::vector<TreeRow> tree_rows(const scene::World& world) {
        struct Node {
            Entity entity;
            u64 id = 0;
            std::string label;
        };
        std::unordered_map<u32, std::vector<Node>> children;  // by the parent's index
        std::vector<Node> roots;
        // Every entity of a session has a Name (see EditSession).
        world.each<scene::Name>([&](Entity entity, const scene::Name& name) {
            const auto* id = world.get<scene::PersistentId>(entity);
            Node node{.entity = entity, .id = id != nullptr ? id->value : 0, .label = label_of(name)};
            const Entity parent = parent_of(world, entity);
            (parent.valid() ? children[parent.index] : roots).push_back(std::move(node));
        });

        // Depth first with an explicit stack, last sibling pushed first.
        std::vector<TreeRow> rows;
        std::vector<std::pair<Node, u32>> stack;
        const auto push = [&](std::vector<Node>& siblings, u32 depth) {
            std::ranges::sort(siblings, [](const Node& a, const Node& b) {
                return a.label != b.label ? a.label > b.label : a.id > b.id;
            });
            for (Node& node : siblings) {
                stack.emplace_back(std::move(node), depth);
            }
        };
        push(roots, 0);
        while (!stack.empty()) {
            auto [node, depth] = std::move(stack.back());
            stack.pop_back();
            const auto below = children.find(node.entity.index);
            rows.push_back({.entity = node.entity,
                            .depth = depth,
                            .has_children = below != children.end(),
                            .label = std::move(node.label)});
            if (below != children.end()) {
                push(below->second, depth + 1);
            }
        }
        return rows;
    }

    void HierarchyPanel::draw(const EditSession& session, EditQueue& queue) {
        const scene::World& world = session.world();
        const Entity selection = session.selection();
        if (renaming_.valid() && !world.alive(renaming_)) {
            renaming_ = {};
        }
        if (renaming_.valid() && !focus_rename_ && rename_frame_ < ImGui::GetFrameCount() - 1) {
            commit_rename(queue);  // the field was not drawn last frame, so it could not see typing end
        }

        if (ImGui::Button("+ Entity")) {
            queue.push([selection](EditSession& s) { return s.create_entity(selection).transform([](Entity) {}); });
        }

        const bool reveal = selection.valid() && selection != last_selection_;
        last_selection_ = selection;
        if (ImGui::BeginChild("rows")) {
            u32 closed_depth = ~0U;  // rows deeper than this are inside a closed one
            for (const TreeRow& row : tree_rows(world)) {
                if (row.depth > closed_depth) {
                    continue;
                }
                closed_depth = ~0U;
                if (reveal && is_ancestor(world, row.entity, selection)) {
                    ImGui::SetNextItemOpen(true);
                }
                bool open = false;
                draw_row(row, row.entity == selection, reveal && row.entity == selection, open, queue);
                if (!open) {
                    closed_depth = row.depth;
                }
            }

            // The space below the rows.
            const ImVec2 left = ImGui::GetContentRegionAvail();
            if (ImGui::InvisibleButton("empty space",
                                       {std::max(left.x, 1.0f), std::max(left.y, ImGui::GetFrameHeight())})) {
                select({}, queue);
            }
            accept_drop({}, queue);
        }
        ImGui::EndChild();
    }

    void HierarchyPanel::draw_row(const TreeRow& row, bool selected, bool reveal, bool& open, EditQueue& queue) {
        const bool renaming = row.entity == renaming_;
        ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth |
                                   ImGuiTreeNodeFlags_NoTreePushOnOpen | ImGuiTreeNodeFlags_AllowOverlap;
        flags |= selected ? ImGuiTreeNodeFlags_Selected : 0;
        flags |= row.has_children ? 0 : ImGuiTreeNodeFlags_Leaf;

        ImGui::PushID(static_cast<int>(row.entity.index));
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (static_cast<f32>(row.depth) * ImGui::GetStyle().IndentSpacing));
        // The label goes through "%s" with a separate ID, so "##" in a name is drawn like any other text.
        open = ImGui::TreeNodeEx("row", flags, "%s", renaming ? "" : row.label.c_str());
        if (reveal && !ImGui::IsItemVisible()) {
            ImGui::SetScrollHereY();
        }
        if (renaming) {
            draw_rename_field(queue);
        } else {
            if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen()) {
                select(row.entity, queue);
            }
            if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) &&
                !ImGui::IsItemToggledOpen()) {
                const Entity entity = row.entity;
                queue.push([this, entity](EditSession& s) -> Result<void> {
                    if (const auto* name = s.world().get<scene::Name>(entity); name != nullptr) {
                        renaming_ = entity;
                        rename_text_ = name->value;
                        focus_rename_ = true;
                    }
                    return {};
                });
            }
            if (ImGui::BeginDragDropSource()) {
                ImGui::SetDragDropPayload(kDragType, &row.entity, sizeof(row.entity));
                ImGui::TextUnformatted(row.label.c_str());
                ImGui::EndDragDropSource();
            }
            accept_drop(row.entity, queue);
        }
        ImGui::PopID();
    }

    void HierarchyPanel::draw_rename_field(EditQueue& queue) {
        ImGui::SameLine();
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (focus_rename_) {
            ImGui::SetKeyboardFocusHere();
            focus_rename_ = false;
        }
        ImGui::InputText("##name", &rename_text_, ImGuiInputTextFlags_AutoSelectAll);
        rename_frame_ = ImGui::GetFrameCount();
        if (ImGui::IsItemDeactivated()) {
            commit_rename(queue);  // Escape has put the old name back, and renaming to that changes nothing
        }
    }

    void HierarchyPanel::commit_rename(EditQueue& queue) {
        const Entity entity = std::exchange(renaming_, Entity{});
        queue.push([entity, name = rename_text_](EditSession& s) { return s.rename(entity, name); });
    }

    void draw_deletion(const EditSession& session, EditQueue& queue, DeletePrompt& prompt) {
        constexpr ImGuiPopupFlags kAnyPopup = ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel;
        const Entity selection = session.selection();
        if (selection.valid() && !ImGui::GetIO().WantTextInput && !ImGui::IsPopupOpen(nullptr, kAnyPopup) &&
            (ImGui::IsKeyPressed(ImGuiKey_Delete, false) || ImGui::IsKeyPressed(ImGuiKey_Backspace, false))) {
            queue.push([&prompt, selection](EditSession& s) { return prompt.request(s, selection); });
        }

        if (prompt.waiting() && !ImGui::IsPopupOpen(kDeleteDialog)) {
            ImGui::OpenPopup(kDeleteDialog);
        }
        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(viewport->GetCenter(), ImGuiCond_Appearing, {0.5f, 0.5f});
        ImGui::SetNextWindowSizeConstraints({0.0f, 0.0f}, viewport->WorkSize);
        if (ImGui::BeginPopupModal(kDeleteDialog, nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::PushTextWrapPos(ImGui::GetFontSize() * 30.0f);
            ImGui::TextUnformatted(prompt.message().c_str());
            ImGui::PopTextWrapPos();
            if (ImGui::Button("Delete")) {
                queue.push([&prompt](EditSession& s) { return prompt.confirm(s); });
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel") || ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
                prompt.cancel();
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }
    }
}  // namespace ge::editor
