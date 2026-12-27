#pragma once

#include <string>
#include <vector>

#include "delete_prompt.hh"
#include "edit_queue.hh"
#include "edit_session.hh"

namespace ge::editor {
    struct TreeRow {
        scene::Entity entity;
        u32 depth = 0;
        bool has_children = false;
        std::string label;  // the name on one line, or "(unnamed)"
    };

    // Every entity with a Name, parents before their children. Siblings are sorted by name, then by persistent id.
    std::vector<TreeRow> tree_rows(const scene::World& world);

    // The entity tree: select, rename (double-click), create, and reparent by dragging.
    class HierarchyPanel {
    public:
        // Draws into the current ImGui window.
        void draw(const EditSession& session, EditQueue& queue);

    private:
        void draw_row(const TreeRow& row, bool selected, bool reveal, bool& open, EditQueue& queue);
        void draw_rename_field(EditQueue& queue);
        // Applies the typed name and ends renaming.
        void commit_rename(EditQueue& queue);

        scene::Entity last_selection_;
        scene::Entity renaming_;  // null when no row is being renamed
        std::string rename_text_;
        bool focus_rename_ = false;
        int rename_frame_ = 0;  // the last ImGui frame that drew the rename field
    };

    // The Delete and Backspace keys (not while typing) and the confirmation dialog. Call it every frame outside any
    // window, so that both work while the hierarchy is hidden. The prompt must outlive the queue's next apply().
    void draw_deletion(const EditSession& session, EditQueue& queue, DeletePrompt& prompt);
}  // namespace ge::editor
