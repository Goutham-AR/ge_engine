#pragma once

#include <imgui.h>

#include "imgui_renderer.hh"

namespace ge::editor {
    // A Dear ImGui context without a window or a renderer: 1280x800, no layout file.
    struct ImGuiTestContext {
        ImGuiTestContext() {
            ImGui::CreateContext();
            ImGuiIO& io = ImGui::GetIO();
            io.IniFilename = nullptr;
            io.LogFilename = nullptr;
            io.DisplaySize = {1280.0f, 800.0f};
            io.DeltaTime = 1.0f / 60.0f;
            io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
            declare_renderer_support(io);
            io.ConfigInputTrickleEventQueue = false;  // every queued event is applied by the next frame
        }
        ~ImGuiTestContext() { ImGui::DestroyContext(); }
        ImGuiTestContext(const ImGuiTestContext&) = delete;
        ImGuiTestContext& operator=(const ImGuiTestContext&) = delete;
        ImGuiTestContext(ImGuiTestContext&&) = delete;
        ImGuiTestContext& operator=(ImGuiTestContext&&) = delete;

        // Runs one whole frame and answers ImGui's texture requests the way a renderer would.
        template <typename Fn>
        void frame(Fn&& ui) {
            ImGui::NewFrame();
            ui();
            ImGui::Render();
            for (ImTextureData* texture : ImGui::GetPlatformIO().Textures) {
                if (texture->Status == ImTextureStatus_WantDestroy) {
                    texture->SetTexID(ImTextureID_Invalid);
                    texture->SetStatus(ImTextureStatus_Destroyed);
                } else if (texture->Status != ImTextureStatus_Destroyed) {
                    texture->SetTexID(1);
                    texture->SetStatus(ImTextureStatus_OK);
                }
            }
        }
        void frame() {
            frame([] {});
        }
    };
}  // namespace ge::editor
