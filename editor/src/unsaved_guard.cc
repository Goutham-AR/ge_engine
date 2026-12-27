#include "unsaved_guard.hh"

#include <utility>

namespace ge::editor {
    std::optional<FileAction> UnsavedGuard::request(FileAction action, bool unsaved) {
        if (waiting_) {
            return std::nullopt;
        }
        if (unsaved) {
            waiting_ = action;
            return std::nullopt;
        }
        return action;
    }

    std::optional<FileAction> UnsavedGuard::choose(UnsavedChoice choice, bool save_succeeded) {
        const auto action = std::exchange(waiting_, std::nullopt);
        const bool run = choice == UnsavedChoice::DontSave || (choice == UnsavedChoice::Save && save_succeeded);
        return run ? action : std::nullopt;
    }
}  // namespace ge::editor
