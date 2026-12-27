#include "delete_prompt.hh"

#include <format>
#include <utility>

#include "gengine/scene/components.hh"

namespace ge::editor {
    Result<void> DeletePrompt::request(EditSession& session, scene::Entity entity) {
        cancel();
        const u32 count = session.descendant_count(entity);
        if (count == 0) {
            return session.destroy(entity);  // also reports a stale entity
        }
        entity_ = entity;
        message_ = std::format("Delete {} and its {} {}?", session.world().get<scene::Name>(entity)->value, count,
                               count == 1 ? "descendant" : "descendants");
        return {};
    }

    Result<void> DeletePrompt::confirm(EditSession& session) {
        return session.destroy(std::exchange(entity_, scene::Entity{}));
    }
}  // namespace ge::editor
