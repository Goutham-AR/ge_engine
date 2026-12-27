#pragma once

#include <doctest/doctest.h>

#include <filesystem>
#include <string>
#include <string_view>
#include <system_error>

#include "edit_session.hh"
#include "gengine/assets/scene_text.hh"
#include "gengine/core/guid.hh"
#include "gengine/scene/components.hh"
#include "gengine/scene/scene_text_io.hh"

namespace ge::editor {
    // Everything a save would write, to compare a scene before and after.
    inline std::string text_of(const EditSession& session) {
        const auto scene = scene::to_scene_text(session.world());
        REQUIRE_MESSAGE(scene.has_value(), scene.error().message);
        return assets::write_scene_text(*scene);
    }

    inline scene::Entity add_named(EditSession& session, std::string_view name, scene::Entity parent = {}) {
        const auto entity = session.create_entity(parent);
        REQUIRE(entity.has_value());
        REQUIRE(session.world().alive(*entity));
        REQUIRE(session.rename(*entity, std::string{name}).has_value());
        return *entity;
    }

    inline scene::Entity find_named(const EditSession& session, std::string_view name) {
        scene::Entity found;
        session.world().each<scene::Name>([&](scene::Entity entity, const scene::Name& n) {
            if (n.value == name) {
                found = entity;
            }
        });
        return found;
    }

    // A folder under the system's temporary one, removed at the end of the test.
    class TempFolder {
    public:
        TempFolder() : path_(std::filesystem::temp_directory_path() / ("ge_editor_" + to_string(Guid::generate()))) {
            std::filesystem::create_directories(path_);
        }
        ~TempFolder() {
            std::error_code ec;
            std::filesystem::permissions(path_, std::filesystem::perms::owner_all, ec);
            std::filesystem::remove_all(path_, ec);
        }
        TempFolder(const TempFolder&) = delete;
        TempFolder& operator=(const TempFolder&) = delete;
        TempFolder(TempFolder&&) = delete;
        TempFolder& operator=(TempFolder&&) = delete;
        [[nodiscard]] const std::filesystem::path& path() const { return path_; }

    private:
        std::filesystem::path path_;
    };
}  // namespace ge::editor
