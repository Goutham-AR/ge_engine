#pragma once

#include <filesystem>
#include <memory>

#include "gengine/renderer/renderer.hh"
#include "gengine/rhi/device.hh"
#include "gengine/runtime/application.hh"
#include "gengine/runtime/game.hh"
#include "gengine/runtime/render_assets.hh"

namespace ge::player {
    struct PlayerConfig {
        std::filesystem::path shaders;
        std::filesystem::path driver;  // empty: the installed Vulkan loader
        bool validate = false;
        u32 frames = 0;  // 0: until the window is closed; otherwise the window is hidden
    };

    // Runs a loaded game in a window.
    class PlayerApp final : public Application {
    public:
        PlayerApp(std::unique_ptr<runtime::Game> game, PlayerConfig config);

        // 1 after a fatal error or if Vulkan validation reported errors. With a frame count (a test run) also if a
        // script failed.
        [[nodiscard]] int exit_code() const;

    protected:
        Result<void> on_init() override;
        void on_fixed_update(double dt) override;
        void on_update(double dt) override;
        void on_render() override;
        void on_shutdown() override;

    private:
        // The renderer follows the swapchain's format, the depth buffer its size.
        Result<void> prepare_targets(const rhi::Frame& frame);
        void fail(const char* what, const Error& error);

        std::unique_ptr<runtime::Game> game_;
        PlayerConfig config_;
        std::unique_ptr<rhi::Device> device_;
        std::unique_ptr<renderer::Renderer> renderer_;
        rhi::Format renderer_format_ = rhi::Format::Undefined;
        rhi::TextureHandle depth_;
        u32 depth_width_ = 0;
        u32 depth_height_ = 0;
        runtime::RenderAssetSync asset_sync_;
        renderer::RenderWorld render_world_;
        renderer::RenderStats stats_;
        u32 frames_ = 0;
        bool had_camera_ = true;
        bool failed_ = false;
        u32 validation_errors_ = 0;
    };
}  // namespace ge::player
