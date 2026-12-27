#pragma once

#include <filesystem>
#include <memory>
#include <optional>
#include <string>

#include "gengine/core/error.hh"
#include "gengine/rhi/device.hh"
#include "gengine/runtime/application.hh"
#include "imgui_platform.hh"
#include "imgui_renderer.hh"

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
        explicit EditorApp(std::filesystem::path shader_dir);

        // 1 after a fatal error or if Vulkan validation reported errors.
        [[nodiscard]] int exit_code() const { return failed_ || validation_errors_ > 0 ? 1 : 0; }

    protected:
        Result<void> on_init() override;
        void on_update(double dt) override;
        void on_render() override;
        void on_shutdown() override;

    private:
        void build_ui();
        // The renderer follows the swapchain format, which is known only once a frame exists.
        Result<void> prepare_imgui_renderer(rhi::Format format);
        // A fatal error: logs it and ends the editor with exit code 1.
        void fail(const char* what, const Error& error);

        std::filesystem::path shader_dir_;
        std::string layout_file_;  // empty: the layout is not saved. ImGui keeps a pointer to it.
        std::unique_ptr<rhi::Device> device_;
        std::optional<ImGuiOwner> imgui_;
        std::unique_ptr<ImGuiPlatform> platform_;
        std::unique_ptr<ImGuiRenderer> imgui_renderer_;
        rhi::Format imgui_format_ = rhi::Format::Undefined;
        bool failed_ = false;
        u32 validation_errors_ = 0;
    };
}  // namespace ge::editor
