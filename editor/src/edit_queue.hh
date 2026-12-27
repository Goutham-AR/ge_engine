#pragma once

#include <functional>
#include <utility>
#include <vector>

#include "edit_session.hh"

namespace ge::editor {
    // Edits requested while the UI is drawn. The ECS forbids structural changes during a query, and a panel must not
    // see the world change halfway through, so they are applied between frames.
    class EditQueue {
    public:
        void push(std::function<Result<void>(EditSession&)> edit) { edits_.push_back(std::move(edit)); }

        // Runs the edits in order and empties the queue. A failed one does not stop the rest; returns the failures.
        std::vector<Error> apply(EditSession& session) {
            std::vector<Error> errors;
            for (const auto& edit : std::exchange(edits_, {})) {
                if (auto done = edit(session); !done) {
                    errors.push_back(std::move(done.error()));
                }
            }
            return errors;
        }

    private:
        std::vector<std::function<Result<void>(EditSession&)>> edits_;
    };
}  // namespace ge::editor
