#pragma once

#include <imgui.h>
#include <imgui_internal.h>  // the log buffer

#include <string>
#include <vector>

#include "delete_prompt.hh"
#include "edit_queue.hh"
#include "edit_session.hh"
#include "gengine/assets/manifest.hh"
#include "hierarchy_panel.hh"
#include "imgui_test_context.hh"
#include "inspector_panel.hh"
#include "session_helpers.hh"
#include "status_bar.hh"

namespace ge::editor {
    // All panels over one session, driven by a simulated mouse and keyboard. The hierarchy covers x = 0..400 and the
    // inspector x = 400..1000.
    struct PanelFixture {
        static constexpr f32 kHierarchyX = 250.0f;
        static constexpr f32 kInspectorX = 800.0f;  // over the values, right of the field names

        ImGuiTestContext context;
        EditSession session;
        DeletePrompt prompt;
        EditQueue queue;
        HierarchyPanel hierarchy;
        InspectorPanel inspector;
        StatusBar status;
        std::vector<assets::ManifestEntry> assets;
        std::vector<Error> errors;  // from the last frame's edits
        std::string text;           // everything the last frame wrote

        void frame() {
            context.frame([&] {
                ImGui::LogToBuffer(0);
                status.draw(session);
                window("Hierarchy", 0.0f, 400.0f, [&] { hierarchy.draw(session, queue); });
                window("Inspector", 400.0f, 600.0f, [&] { inspector.draw(session, queue, assets); });
                draw_deletion(session, queue, prompt);
                text = ImGui::GetCurrentContext()->LogBuffer.c_str();
                ImGui::LogFinish();
            });
            errors = queue.apply(session);
        }

        void frames(int count) {
            for (int i = 0; i < count; ++i) {
                frame();
            }
        }

        void move(f32 x, f32 y) {
            ImGui::GetIO().AddMousePosEvent(x, y);
            frame();
        }

        void button(bool down) {
            ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Left, down);
            frame();
        }

        void click(f32 x, f32 y) {
            move(x, y);
            button(true);
            button(false);
        }

        void press(ImGuiKey key) {
            ImGui::GetIO().AddKeyEvent(key, true);
            frame();
            ImGui::GetIO().AddKeyEvent(key, false);
            frame();
        }

        void type(const char* characters) {
            ImGui::GetIO().AddInputCharactersUTF8(characters);
            frame();
        }

        // Clicks down the hierarchy until the entity is selected; returns the height of its row, or -1.
        f32 click_row(scene::Entity entity) {
            session.select({});
            for (int step = 0; step < 80; ++step) {
                const f32 y = 30.0f + (8.0f * static_cast<f32>(step));
                click(kHierarchyX, y);
                if (session.selection() == entity) {
                    frames(30);  // so that a later click is not a double click
                    return y;
                }
            }
            return -1.0f;
        }

        void start_rename(scene::Entity entity) {
            const f32 y = click_row(entity);
            REQUIRE(y > 0.0f);
            click(kHierarchyX, y);
            click(kHierarchyX, y);
            frames(3);
            REQUIRE(ImGui::GetIO().WantTextInput);
        }

        const std::string& name_of(scene::Entity entity) const {
            return session.world().get<scene::Name>(entity)->value;
        }

    private:
        template <typename Fn>
        static void window(const char* title, f32 x, f32 width, Fn&& contents) {
            ImGui::SetNextWindowPos({x, 0.0f});
            ImGui::SetNextWindowSize({width, 760.0f});
            ImGui::Begin(title, nullptr, ImGuiWindowFlags_NoMove);
            contents();
            ImGui::End();
        }
    };
}  // namespace ge::editor
