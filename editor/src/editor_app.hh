#pragma once

#include <filesystem>
#include <memory>
#include <optional>
#include <string>

#include "delete_prompt.hh"
#include "edit_queue.hh"
#include "edit_session.hh"
#include "editor_camera.hh"
#include "gengine/assets/loader.hh"
#include "gengine/core/error.hh"
#include "gengine/renderer/render_world.hh"
#include "gengine/rhi/device.hh"
#include "gengine/runtime/application.hh"
#include "gengine/runtime/render_assets.hh"
#include "hierarchy_panel.hh"
#include "imgui_platform.hh"
#include "imgui_renderer.hh"
#include "inspector_panel.hh"
#include "status_bar.hh"
#include "viewport.hh"

namespace ge::editor {
    // Owns the ImGui context, so it outlives everything that uses it.
    class ImGuiOwner {
    public:
        ImGuiOwner() { ImGui::CreateContext(); }
        ~ImGuiOwner() { ImGui::DestroyContext(); }
        ImGuiOwner(const ImGuiOwner&) = delete;
        ImGuiOwner& operator=(const ImGuiOwner&) = delete;
        ImGuiOwner(ImGuiOwner&&) = delete;
        ImGuiOwner& operator=(ImGuiOwner&&) = delete;
    };

    // The editor window: creates the device and ImGui, lays out the panels and draws every frame.
    class EditorApp : public Application {
    public:
        EditorApp(std::filesystem::path shader_dir, std::filesystem::path assets_dir);

        // 1 after a fatal error or if Vulkan validation reported errors.
        [[nodiscard]] int exit_code() const { return failed_ || validation_errors_ > 0 ? 1 : 0; }

    protected:
        Result<void> on_init() override;
        void on_update(double dt) override;
        void on_render() override;
        void on_shutdown() override;

    private:
        void build_ui();
        void build_viewport_panel();
        // While the right button is held after a press on the viewport, the mouse and keyboard steer the camera.
        void update_camera(bool hovered, f32 dt);
        // Draws the scene into the viewport's texture.
        void render_scene(rhi::CommandList& cmd);
        // The renderer follows the swapchain format, which is known only once a frame exists.
        Result<void> prepare_imgui_renderer(rhi::Format format);
        // Logs an error and shows it in the status bar. The editor keeps running.
        void report(const std::string& message);
        // A fatal error: logs it and ends the editor with exit code 1.
        void fail(const char* what, const Error& error);

        std::filesystem::path shader_dir_;
        std::filesystem::path assets_dir_;
        std::string layout_file_;  // empty: the layout is not saved. ImGui keeps a pointer to it.
        std::unique_ptr<rhi::Device> device_;
        std::optional<ImGuiOwner> imgui_;
        std::unique_ptr<ImGuiPlatform> platform_;
        std::unique_ptr<ImGuiRenderer> imgui_renderer_;
        rhi::Format imgui_format_ = rhi::Format::Undefined;

        std::unique_ptr<assets::AssetLoader> loader_;
        EditSession session_;
        DeletePrompt delete_prompt_;
        EditQueue edits_;
        HierarchyPanel hierarchy_;
        InspectorPanel inspector_;
        StatusBar status_;
        runtime::RenderAssetSync asset_sync_;
        std::unique_ptr<Viewport> viewport_;
        renderer::RenderWorld render_world_;
        bool viewport_shown_ = false;  // this frame: false if its panel is hidden behind another tab
        EditorCamera camera_;
        bool camera_active_ = false;
        double last_mouse_x_ = 0.0;
        double last_mouse_y_ = 0.0;

        bool failed_ = false;
        u32 validation_errors_ = 0;
    };
}  // namespace ge::editor
