#pragma once

#include <string>
#include <utility>

#include "edit_session.hh"

namespace ge::editor {
    // "level1.scene*" (Untitled without a file; * when unsaved).
    std::string scene_title(const EditSession& session);

    // One line along the bottom of the window: the scene, its entity count and the latest error.
    class StatusBar {
    public:
        void set_error(std::string message) { error_ = std::move(message); }
        // Call it before the dockspace, which takes the space that is left.
        void draw(const EditSession& session);

    private:
        std::string error_;
    };
}  // namespace ge::editor
