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
#include "gengine/runtime/game_module.hh"
#include "gengine/runtime/render_assets.hh"
#include "hierarchy_panel.hh"
#include "imgui_platform.hh"
#include "imgui_renderer.hh"
#include "inspector_panel.hh"
#include "options.hh"
#include "status_bar.hh"
#include "unsaved_guard.hh"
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
        // Opens the scene in the options, if there is one.
        EditorApp(std::filesystem::path shader_dir, EditorOptions options);

        // 1 after a fatal error or if Vulkan validation reported errors.
        [[nodiscard]] int exit_code() const { return failed_ || validation_errors_ > 0 ? 1 : 0; }

    protected:
        Result<void> on_init() override;
        void on_update(double dt) override;
        void on_render() override;
        bool on_close_requested() override;
        void on_shutdown() override;

    private:
        enum class FileCommand : u8 { New, Open, Save, SaveAs, Quit };

        // Runs the command after the next frame. The delay lets a text field that is being typed in end its edit
        // first, so that the edit is saved, or asked about, too.
        void request(FileCommand command);
        // Runs what the menus and the unsaved-changes dialog asked for. Between frames, because file dialogs block.
        void run_file_commands();
        void execute(FileCommand command);
        void execute(FileAction action);
        void open_scene(const std::filesystem::path& path);
        // False if saving failed or the user cancelled the dialog.
        bool save_scene(bool ask_for_path);

        void build_ui();
        void build_menus();
        void build_unsaved_dialog();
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
        EditorOptions options_;
        std::string layout_file_;  // empty: the layout is not saved. ImGui keeps a pointer to it.
        std::unique_ptr<rhi::Device> device_;
        std::optional<ImGuiOwner> imgui_;
        std::unique_ptr<ImGuiPlatform> platform_;
        std::unique_ptr<ImGuiRenderer> imgui_renderer_;
        rhi::Format imgui_format_ = rhi::Format::Undefined;

        std::unique_ptr<assets::AssetLoader> loader_;
        std::unique_ptr<runtime::GameModule> module_;  // only for its components: the game does not run here
        EditSession session_;
        DeletePrompt delete_prompt_;
        EditQueue edits_;
        HierarchyPanel hierarchy_;
        InspectorPanel inspector_;
        StatusBar status_;

        UnsavedGuard unsaved_guard_;
        std::optional<FileCommand> command_;
        int command_delay_ = 0;  // frames until command_ runs
        std::optional<UnsavedChoice> unsaved_choice_;
        bool quitting_ = false;
        std::string window_title_;

        bool show_hierarchy_ = true;
        bool show_viewport_ = true;
        bool show_inspector_ = true;
        bool reset_layout_ = false;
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
