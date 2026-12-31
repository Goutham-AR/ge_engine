#include "editor_app.hh"

#include <imgui_internal.h>  // DockBuilder

#include <cmath>
#include <cstdlib>
#include <memory>
#include <system_error>
#include <utility>

#include "gengine/core/log.hh"
#include "gengine/platform/file_dialog.hh"
#include "gengine/rhi_vulkan/vulkan_device.hh"
#include "gengine/runtime/render_extraction.hh"
#include "save_path.hh"

namespace ge::editor {
    namespace {
        constexpr const char* kAppName = "g_engine editor";
        constexpr const char* kUnsavedDialog = "Unsaved changes";
        constexpr const char* kHierarchy = "Hierarchy";
        constexpr const char* kViewport = "Viewport";
        constexpr const char* kInspector = "Inspector";

        ApplicationConfig make_config() {
            ApplicationConfig config;
            config.window.title = kAppName;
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

    EditorApp::EditorApp(std::filesystem::path shader_dir, EditorOptions options)
        : Application(make_config()), shader_dir_(std::move(shader_dir)), options_(std::move(options)) {}

    Result<void> EditorApp::on_init() {
        auto loader = assets::AssetLoader::open(options_.assets_dir);
        if (!loader) {
            return std::unexpected(std::move(loader.error()));
        }
        loader_ = std::make_unique<assets::AssetLoader>(std::move(*loader));
        if (!options_.module.empty()) {
            auto module = runtime::load_game_module(options_.module);
            if (!module) {
                return std::unexpected(std::move(module.error()));
            }
            module_ = std::move(*module);
        }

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
        auto viewport = Viewport::create(*device_, shader_dir_);
        if (!viewport) {
            return std::unexpected(std::move(viewport.error()));
        }
        viewport_ = std::move(*viewport);

        imgui_.emplace();
        layout_file_ = layout_file();
        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = layout_file_.empty() ? nullptr : layout_file_.c_str();
        io.LogFilename = nullptr;
        io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
        declare_renderer_support(io);
        platform_ = std::make_unique<ImGuiPlatform>(window());

        if (options_.scene) {
            open_scene(*options_.scene);
        }
        return {};
    }

    void EditorApp::on_update(double dt) {
        for (const Error& error : edits_.apply(session_)) {
            report(error.message);
        }
        run_file_commands();
        session_.update_transforms();
        if (std::string title = scene_title(session_) + " - " + kAppName; title != window_title_) {
            window().set_title(title);
            window_title_ = std::move(title);
        }
        platform_->new_frame(dt);
        ImGui::NewFrame();
        build_ui();
        ImGui::Render();
    }

    bool EditorApp::on_close_requested() {
        if (quitting_ || failed_) {
            return true;
        }
        request(FileCommand::Quit);
        return false;
    }

    void EditorApp::request(FileCommand command) {
        ImGui::ClearActiveID();
        command_ = command;
        command_delay_ = 2;
    }

    void EditorApp::run_file_commands() {
        if (const auto choice = std::exchange(unsaved_choice_, std::nullopt)) {
            const bool saved = *choice == UnsavedChoice::Save && save_scene(false);
            if (const auto action = unsaved_guard_.choose(*choice, saved)) {
                execute(*action);
            }
        }
        if (command_ && --command_delay_ <= 0) {
            const FileCommand command = *command_;
            command_.reset();
            execute(command);
        }
    }

    void EditorApp::execute(FileCommand command) {
        const auto guarded = [&](FileAction action) {
            delete_prompt_.cancel();  // it may be about a scene that is about to go, and only one dialog can be open
            if (const auto now = unsaved_guard_.request(action, session_.unsaved())) {
                execute(*now);
            }
        };
        switch (command) {
            case FileCommand::New:
                guarded(FileAction::New);
                break;
            case FileCommand::Open:
                guarded(FileAction::Open);
                break;
            case FileCommand::Quit:
                guarded(FileAction::Quit);
                break;
            case FileCommand::Save:
                save_scene(false);
                break;
            case FileCommand::SaveAs:
                save_scene(true);
                break;
        }
    }

    void EditorApp::execute(FileAction action) {
        switch (action) {
            case FileAction::New:
                session_.new_scene();
                asset_sync_.reset();
                break;
            case FileAction::Open:
                if (const auto path = open_file_dialog({.title = "Open a scene",
                                                        .extension = "scene",
                                                        .directory = session_.path().value_or("").parent_path()})) {
                    open_scene(*path);
                }
                break;
            case FileAction::Quit:
                quitting_ = true;
                quit();
                break;
        }
    }

    void EditorApp::open_scene(const std::filesystem::path& path) {
        if (auto opened = session_.open(path); !opened) {
            report(opened.error().message);
            return;
        }
        asset_sync_.reset();
    }

    bool EditorApp::save_scene(bool ask_for_path) {
        const auto path = choose_save_path(session_.path(), ask_for_path, [&] {
            const std::filesystem::path current = session_.path().value_or("Untitled.scene");
            return save_file_dialog({.title = "Save the scene",
                                     .extension = "scene",
                                     .directory = current.parent_path(),
                                     .default_name = current.filename().string()});
        });
        if (!path) {
            report(path.error().message);
            return false;
        }
        const std::optional<std::filesystem::path>& target = *path;
        if (!target) {
            return false;  // cancelled
        }
        if (auto saved = session_.save(*target); !saved) {
            report(saved.error().message);
            return false;
        }
        return true;
    }

    void EditorApp::build_menus() {
        // ImGui swaps Cmd and Ctrl on macOS: this is Cmd. Cmd+Q comes from the system as a close request.
        const auto shortcut = [&](ImGuiKeyChord keys, FileCommand command) {
            if (ImGui::GetTopMostPopupModal() == nullptr &&
                ImGui::Shortcut(ImGuiMod_Ctrl | keys, ImGuiInputFlags_RouteGlobal)) {
                request(command);
            }
        };
        shortcut(ImGuiKey_N, FileCommand::New);
        shortcut(ImGuiKey_O, FileCommand::Open);
        shortcut(ImGuiKey_S, FileCommand::Save);
        shortcut(ImGuiMod_Shift | ImGuiKey_S, FileCommand::SaveAs);

        if (!ImGui::BeginMainMenuBar()) {
            return;
        }
        if (ImGui::BeginMenu("File")) {
            const auto item = [&](const char* label, const char* keys, FileCommand command) {
                if (ImGui::MenuItem(label, keys)) {
                    request(command);
                }
            };
            item("New", "Cmd+N", FileCommand::New);
            item("Open...", "Cmd+O", FileCommand::Open);
            item("Save", "Cmd+S", FileCommand::Save);
            item("Save As...", "Cmd+Shift+S", FileCommand::SaveAs);
            ImGui::Separator();
            item("Quit", "Cmd+Q", FileCommand::Quit);
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Scene")) {
            const scene::Entity selection = session_.selection();
            if (ImGui::MenuItem("Create Entity")) {
                edits_.push(
                    [selection](EditSession& s) { return s.create_entity(selection).transform([](scene::Entity) {}); });
            }
            if (ImGui::MenuItem("Delete", "Del", false, selection.valid())) {
                edits_.push([this, selection](EditSession& s) { return delete_prompt_.request(s, selection); });
            }
            if (ImGui::BeginMenu("Add Cooked Scene")) {
                const auto scenes = asset_choices(loader_->entries(), assets::AssetType::Scene);
                for (const AssetChoice& choice : scenes) {
                    if (ImGui::MenuItem(choice.label.c_str())) {
                        edits_.push([this, picked = choice](EditSession& s) {
                            return loader_->load_scene(picked.guid)
                                .and_then([&](const assets::SceneData& scene) {
                                    return s.add_cooked_scene(scene, picked.label);
                                })
                                .transform([](scene::Entity) {});
                        });
                    }
                }
                if (scenes.empty()) {
                    ImGui::TextDisabled("The assets folder has no scenes");
                }
                ImGui::EndMenu();
            }
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("View")) {
            ImGui::MenuItem(kHierarchy, nullptr, &show_hierarchy_);
            ImGui::MenuItem(kViewport, nullptr, &show_viewport_);
            ImGui::MenuItem(kInspector, nullptr, &show_inspector_);
            ImGui::Separator();
            reset_layout_ |= ImGui::MenuItem("Reset Layout");
            ImGui::EndMenu();
        }
        ImGui::EndMainMenuBar();
    }

    void EditorApp::build_unsaved_dialog() {
        if (unsaved_guard_.waiting() && !unsaved_choice_ && !ImGui::IsPopupOpen(kUnsavedDialog)) {
            ImGui::OpenPopup(kUnsavedDialog);
        }
        ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, {0.5f, 0.5f});
        if (!ImGui::BeginPopupModal(kUnsavedDialog, nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            return;
        }
        const auto& path = session_.path();
        ImGui::Text("Save the changes to %s?", path ? path->filename().c_str() : "this new scene");
        const auto choose = [&](UnsavedChoice choice) {
            unsaved_choice_ = choice;
            ImGui::CloseCurrentPopup();
        };
        if (ImGui::Button("Save")) {
            choose(UnsavedChoice::Save);
        }
        ImGui::SameLine();
        if (ImGui::Button("Don't Save")) {
            choose(UnsavedChoice::DontSave);
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel") || ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
            choose(UnsavedChoice::Cancel);
        }
        ImGui::EndPopup();
    }

    void EditorApp::build_ui() {
        build_menus();
        status_.draw(session_);

        const ImGuiID dockspace = ImGui::GetID("editor dockspace");
        // On the first run the layout file has no dockspace yet.
        if (std::exchange(reset_layout_, false) || ImGui::DockBuilderGetNode(dockspace) == nullptr) {
            build_default_layout(dockspace);
            show_hierarchy_ = show_viewport_ = show_inspector_ = true;
        }
        ImGui::DockSpaceOverViewport(dockspace, ImGui::GetMainViewport());

        // The hierarchy comes before the inspector: see InspectorPanel::draw.
        if (show_hierarchy_) {
            if (ImGui::Begin(kHierarchy, &show_hierarchy_)) {
                hierarchy_.draw(session_, edits_);
            }
            ImGui::End();
        }
        if (show_inspector_) {
            if (ImGui::Begin(kInspector, &show_inspector_)) {
                inspector_.draw(session_, edits_, loader_->entries());
            }
            ImGui::End();
        }
        build_viewport_panel();
        draw_deletion(session_, edits_, delete_prompt_);
        build_unsaved_dialog();
    }

    void EditorApp::build_viewport_panel() {
        if (!show_viewport_) {
            viewport_shown_ = false;
            update_camera(false, ImGui::GetIO().DeltaTime);
            return;
        }
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2{0.0f, 0.0f});
        constexpr ImGuiWindowFlags kFlags = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;
        viewport_shown_ = ImGui::Begin(kViewport, &show_viewport_, kFlags);
        ImGui::PopStyleVar();
        bool hovered = false;
        if (viewport_shown_) {
            const ImGuiIO& io = ImGui::GetIO();
            const ImVec2 size = ImGui::GetContentRegionAvail();
            const auto pixels = [](f32 points, f32 scale) {
                return points > 0.0f ? static_cast<u32>(std::lround(points * scale)) : 0U;
            };
            // Before Image(), which records the texture that is drawn this frame.
            if (auto resized = viewport_->resize(pixels(size.x, io.DisplayFramebufferScale.x),
                                                 pixels(size.y, io.DisplayFramebufferScale.y));
                !resized) {
                fail("resizing the viewport", resized.error());
            }
            if (viewport_->texture().valid()) {
                ImGui::Image(to_texture_id(viewport_->texture()), size);
                hovered = ImGui::IsItemHovered();
            }
        }
        update_camera(hovered, ImGui::GetIO().DeltaTime);
        ImGui::End();
    }

    void EditorApp::update_camera(bool hovered, f32 dt) {
        const InputState& input = window().input();
        CameraInput camera;
        if (!camera_active_ && hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) {
            camera_active_ = true;
            last_mouse_x_ = input.mouse_x();
            last_mouse_y_ = input.mouse_y();
            platform_->set_mouse_captured(true);
            ImGui::SetWindowFocus();  // ends typing in another panel, so the keys only steer
        }
        if (camera_active_ && !input.is_down(MouseButton::Right)) {
            camera_active_ = false;
            platform_->set_mouse_captured(false);
        }
        if (camera_active_) {
            const auto axis = [&](Key positive, Key negative) {
                return (input.is_down(positive) ? 1.0f : 0.0f) - (input.is_down(negative) ? 1.0f : 0.0f);
            };
            camera.active = true;
            camera.move = {axis(Key::D, Key::A), axis(Key::E, Key::Q), axis(Key::W, Key::S)};
            camera.look_x = static_cast<f32>(input.mouse_x() - last_mouse_x_);
            camera.look_y = static_cast<f32>(input.mouse_y() - last_mouse_y_);
            last_mouse_x_ = input.mouse_x();
            last_mouse_y_ = input.mouse_y();
        }
        camera.fast = input.is_down(Key::LeftShift) || input.is_down(Key::RightShift);
        if (hovered || camera_active_) {
            camera.scroll = ImGui::GetIO().MouseWheel;
        }
        camera_.update(camera, dt);
    }

    void EditorApp::render_scene(rhi::CommandList& cmd) {
        const auto synced = asset_sync_.update(session_.world(), *loader_, viewport_->renderer());
        for (const auto& failure : synced.failures) {
            report(failure.error.message);  // it names the asset
        }
        runtime::extract_render_objects(session_.world(), render_world_);
        render_world_.view = camera_.view();
        render_world_.camera_position = camera_.position();
        render_world_.projection =
            camera_.projection(static_cast<f32>(viewport_->width()) / static_cast<f32>(viewport_->height()));
        viewport_->render(cmd, render_world_);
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

        if (viewport_shown_ && viewport_->texture().valid()) {
            render_scene(*f.cmd);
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
        viewport_.reset();
        imgui_renderer_.reset();
        platform_.reset();
        imgui_.reset();
        device_->wait_idle();
        validation_errors_ = device_->validation_error_count();
        Log::info("{} validation errors", validation_errors_);
        device_.reset();
    }

    void EditorApp::report(const std::string& message) {
        Log::error("{}", message);
        status_.set_error(message);
    }

    void EditorApp::fail(const char* what, const Error& error) {
        Log::error("{}: {}", what, error.message);
        failed_ = true;
        quit();
    }
}  // namespace ge::editor
