#pragma once

#include <string>

#include "edit_session.hh"

namespace ge::editor {
    // Deleting an entity takes its descendants along, so that is confirmed first. This holds the question; the UI shows
    // message() while waiting().
    class DeletePrompt {
    public:
        // Without descendants the entity is deleted at once. Replaces an earlier unanswered request.
        Result<void> request(EditSession& session, scene::Entity entity);
        [[nodiscard]] bool waiting() const { return entity_.valid(); }
        // "Delete truck and its 5 descendants?"
        [[nodiscard]] const std::string& message() const { return message_; }
        // NotFound if the entity is gone by now.
        Result<void> confirm(EditSession& session);
        void cancel() { entity_ = {}; }

    private:
        scene::Entity entity_;
        std::string message_;
    };
}  // namespace ge::editor
