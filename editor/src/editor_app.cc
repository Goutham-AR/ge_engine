#include "editor_app.hh"

#include <imgui_internal.h>  // DockBuilder and viewport side bars

#include <cstdlib>
#include <memory>
#include <system_error>
#include <utility>

#include "gengine/core/log.hh"
#include "gengine/rhi_vulkan/vulkan_device.hh"

namespace ge::editor {
    namespace {
        constexpr const char* kHierarchy = "Hierarchy";
        constexpr const char* kViewport = "Viewport";
        constexpr const char* kInspector = "Inspector";

        ApplicationConfig make_config() {
            ApplicationConfig config;
            config.window.title = "g_engine editor";
            config.window.width = 1440;
            config.window.height = 900;
            return config;
        }

        // Where ImGui keeps the panel layout. Empty if there is no home directory or it cannot be written.
        std::string layout_file() {
            const char* home = std::getenv("HOME");  // NOLINT(concurrency-mt-unsafe)
            if (home == nullptr || *home == '\0') {
                Log::warn("HOME is not set: the panel layout will not be saved");
                return {};
            }
            const std::filesystem::path dir = std::filesystem::path(home) / "Library/Application Support/g_engine";
            std::error_code error;
            std::filesystem::create_directories(dir, error);
            if (error) {
                Log::warn("cannot create {}: {}; the panel layout will not be saved", dir.string(), error.message());
                return {};
            }
            return (dir / "editor.ini").string();
        }

        void build_default_layout(ImGuiID dockspace) {
            ImGui::DockBuilderRemoveNode(dockspace);
            ImGui::DockBuilderAddNode(dockspace, ImGuiDockNodeFlags_DockSpace);
            ImGui::DockBuilderSetNodeSize(dockspace, ImGui::GetMainViewport()->WorkSize);
            ImGuiID centre = dockspace;
            const ImGuiID left = ImGui::DockBuilderSplitNode(centre, ImGuiDir_Left, 0.2f, nullptr, &centre);
            const ImGuiID right = ImGui::DockBuilderSplitNode(centre, ImGuiDir_Right, 0.3f, nullptr, &centre);
            ImGui::DockBuilderDockWindow(kHierarchy, left);
            ImGui::DockBuilderDockWindow(kInspector, right);
            ImGui::DockBuilderDockWindow(kViewport, centre);
            ImGui::DockBuilderFinish(dockspace);
        }
    }  // namespace

    EditorApp::EditorApp(std::filesystem::path shader_dir)
        : Application(make_config()), shader_dir_(std::move(shader_dir)) {}

    Result<void> EditorApp::on_init() {
        auto surface = window().native_surface();
        if (!surface) {
            return std::unexpected(surface.error());
        }
        const auto size = window().framebuffer_size();
        auto device = rhi::vulkan::create_device(
            {.surface = *surface, .width = static_cast<u32>(size.width), .height = static_cast<u32>(size.height)});
        if (!device) {
            return std::unexpected(device.error());
        }
        device_ = std::move(*device);

        imgui_.emplace();
        layout_file_ = layout_file();
        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = layout_file_.empty() ? nullptr : layout_file_.c_str();
        io.LogFilename = nullptr;
        io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
        declare_renderer_support(io);
        platform_ = std::make_unique<ImGuiPlatform>(window());
        return {};
    }

    void EditorApp::on_update(double dt) {
        platform_->new_frame(dt);
        ImGui::NewFrame();
        build_ui();
        ImGui::Render();
    }

    void EditorApp::build_ui() {
        ImGuiViewport* viewport = ImGui::GetMainViewport();
        constexpr ImGuiWindowFlags kBarFlags =
            ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDocking;
        const float bar_height = ImGui::GetFrameHeight() + ImGui::GetStyle().WindowPadding.y;
        if (ImGui::BeginViewportSideBar("##status", viewport, ImGuiDir_Down, bar_height, kBarFlags)) {
            ImGui::TextUnformatted("No scene");
        }
        ImGui::End();

        const ImGuiID dockspace = ImGui::GetID("editor dockspace");
        if (ImGui::DockBuilderGetNode(dockspace) == nullptr) {
            build_default_layout(dockspace);  // first run: the layout file has no dockspace yet
        }
        ImGui::DockSpaceOverViewport(dockspace, viewport);

        for (const char* panel : {kHierarchy, kViewport, kInspector}) {
            ImGui::Begin(panel);
            ImGui::End();
        }
    }

    Result<void> EditorApp::prepare_imgui_renderer(rhi::Format format) {
        if (imgui_renderer_ != nullptr && imgui_format_ == format) {
            return {};
        }
        imgui_renderer_.reset();
        auto renderer = ImGuiRenderer::create(*device_, shader_dir_, format);
        if (!renderer) {
            return std::unexpected(std::move(renderer.error()));
        }
        imgui_renderer_ = std::move(*renderer);
        imgui_format_ = format;
        return {};
    }

    void EditorApp::on_render() {
        const auto size = window().framebuffer_size();
        auto frame = device_->begin_frame(static_cast<u32>(size.width), static_cast<u32>(size.height));
        if (!frame) {
            fail("begin_frame", frame.error());
            return;
        }
        if (!frame->has_value()) {
            return;  // minimised
        }
        const rhi::Frame& f = **frame;
        ImDrawData& data = *ImGui::GetDrawData();
        Result<void> ready = prepare_imgui_renderer(f.backbuffer_format);
        if (ready) {
            ready = imgui_renderer_->update_textures(data);
        }

        f.cmd->texture_barrier(f.backbuffer, rhi::TextureState::Undefined, rhi::TextureState::ColorAttachment);
        f.cmd->begin_rendering({.color = {.texture = f.backbuffer}, .width = f.width, .height = f.height});
        if (ready) {
            ready = imgui_renderer_->render(*f.cmd, data);
        }
        f.cmd->end_rendering();
        f.cmd->texture_barrier(f.backbuffer, rhi::TextureState::ColorAttachment, rhi::TextureState::Present);
        if (!ready) {
            fail("drawing the UI", ready.error());
        }
        if (auto ended = device_->end_frame(); !ended) {
            fail("end_frame", ended.error());
        }
    }

    void EditorApp::on_shutdown() {
        device_->wait_idle();
        imgui_renderer_.reset();
        platform_.reset();
        imgui_.reset();
        device_->wait_idle();
        validation_errors_ = device_->validation_error_count();
        Log::info("{} validation errors", validation_errors_);
        device_.reset();
    }

    void EditorApp::fail(const char* what, const Error& error) {
        Log::error("{}: {}", what, error.message);
        failed_ = true;
        quit();
    }
}  // namespace ge::editor
