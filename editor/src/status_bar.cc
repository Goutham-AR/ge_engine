#include "status_bar.hh"

#include <imgui.h>
#include <imgui_internal.h>  // viewport side bars

#include <format>

namespace ge::editor {
    std::string scene_title(const EditSession& session) {
        std::string title = session.path() ? session.path()->filename().string() : "Untitled";
        if (session.unsaved()) {
            title += '*';
        }
        return title;
    }

    void StatusBar::draw(const EditSession& session) {
        constexpr ImGuiWindowFlags kFlags =
            ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDocking;
        const float height = ImGui::GetFrameHeight() + ImGui::GetStyle().WindowPadding.y;
        if (ImGui::BeginViewportSideBar("##status", ImGui::GetMainViewport(), ImGuiDir_Down, height, kFlags)) {
            const std::size_t count = session.world().size();
            std::string line =
                std::format("{}   {} {}", scene_title(session), count, count == 1 ? "entity" : "entities");
            if (!error_.empty()) {
                line += "   Last error: " + error_;
            }
            ImGui::TextUnformatted(line.c_str());
        }
        ImGui::End();
    }
}  // namespace ge::editor
