#pragma once

#include <optional>

#include "gengine/core/types.hh"

namespace ge::editor {
    // What would lose unsaved changes.
    enum class FileAction : u8 { New, Open, Quit };
    enum class UnsavedChoice : u8 { Save, DontSave, Cancel };

    // Holds back an action until the user has decided about unsaved changes. The UI shows the question while waiting().
    class UnsavedGuard {
    public:
        // Returns the action if it can run now. Otherwise the user has to choose first; until then, further requests
        // are ignored.
        std::optional<FileAction> request(FileAction action, bool unsaved);
        [[nodiscard]] bool waiting() const { return waiting_.has_value(); }
        // Ends the wait and returns the action to run now, if any. For Save, save first and pass the result: a failed
        // save drops the action.
        std::optional<FileAction> choose(UnsavedChoice choice, bool save_succeeded = false);

    private:
        std::optional<FileAction> waiting_;
    };
}  // namespace ge::editor
