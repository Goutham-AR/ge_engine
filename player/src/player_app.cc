#include "player_app.hh"

#include <utility>

#include "gengine/core/log.hh"
#include "gengine/rhi_vulkan/vulkan_device.hh"
#include "gengine/runtime/render_extraction.hh"
#include "gengine/scene/hierarchy.hh"

namespace ge::player {
    PlayerApp::PlayerApp(std::unique_ptr<runtime::Game> game, PlayerConfig config)
        : Application({.window = {.title = game->config().title, .visible = config.frames == 0}}),
          game_(std::move(game)),
          config_(std::move(config)) {}

    int PlayerApp::exit_code() const {
        const bool script_failed = config_.frames > 0 && game_->script_errors() > 0;
        return failed_ || validation_errors_ > 0 || script_failed ? 1 : 0;
    }

    Result<void> PlayerApp::on_init() {
        auto surface = window().native_surface();
        if (!surface) {
            return std::unexpected(surface.error());
        }
        const auto size = window().framebuffer_size();
        auto device = rhi::vulkan::create_device({.enable_validation = config_.validate,
                                                  .surface = *surface,
                                                  .width = static_cast<u32>(size.width),
                                                  .height = static_cast<u32>(size.height)},
                                                 config_.driver);
        if (!device) {
            return std::unexpected(device.error());
        }
        device_ = std::move(*device);
        return {};
    }

    void PlayerApp::on_fixed_update(double dt) { game_->fixed_update(static_cast<f32>(dt), window().input()); }

    void PlayerApp::on_update(double dt) {
        game_->update(static_cast<f32>(dt), window().input());
        if (config_.frames > 0 && ++frames_ > config_.frames) {
            quit();
        }
    }

    void PlayerApp::on_render() {
        const auto size = window().framebuffer_size();
        auto frame = device_->begin_frame(static_cast<u32>(size.width), static_cast<u32>(size.height));
        if (!frame) {
            fail("begin_frame", frame.error());
            return;
        }
        if (!frame->has_value()) {
            return;  // minimized
        }
        const rhi::Frame& f = **frame;
        if (auto ready = prepare_targets(f); !ready) {
            fail("prepare_targets", ready.error());
            return;
        }

        scene::update_world_transforms(game_->world());
        const f32 aspect = static_cast<f32>(f.width) / static_cast<f32>(f.height);
        const bool has_camera = runtime::extract_render_world(game_->world(), aspect, render_world_);
        if (!has_camera && had_camera_) {
            Log::warn("the scene has no camera, so nothing is drawn");
        }
        had_camera_ = has_camera;
        // One missing asset should not end a running game.
        for (const auto& failure : asset_sync_.update(game_->world(), game_->assets(), *renderer_).failures) {
            Log::error("asset {}: {}", to_string(failure.guid), failure.error.message);
        }

        f.cmd->texture_barrier(f.backbuffer, rhi::TextureState::Undefined, rhi::TextureState::ColorAttachment);
        stats_ = renderer_->render(
            *f.cmd, {.color = f.backbuffer, .depth = depth_, .width = f.width, .height = f.height}, render_world_);
        f.cmd->texture_barrier(f.backbuffer, rhi::TextureState::ColorAttachment, rhi::TextureState::Present);
        if (auto ended = device_->end_frame(); !ended) {
            fail("end_frame", ended.error());
        }
    }

    void PlayerApp::on_shutdown() {
        if (!device_) {
            return;
        }
        device_->wait_idle();
        renderer_.reset();
        device_->destroy(depth_);
        device_->wait_idle();
        validation_errors_ = device_->validation_error_count();
        Log::info("last frame: {} drawn, {} skipped; {} validation errors", stats_.drawn, stats_.skipped,
                  validation_errors_);
        device_.reset();
    }

    Result<void> PlayerApp::prepare_targets(const rhi::Frame& frame) {
        if (renderer_format_ != frame.backbuffer_format) {
            // A new renderer has no assets; asset_sync_ uploads them again.
            renderer_.reset();
            auto renderer = renderer::Renderer::create(*device_, config_.shaders, frame.backbuffer_format);
            if (!renderer) {
                return std::unexpected(renderer.error());
            }
            renderer_ = std::move(*renderer);
            renderer_format_ = frame.backbuffer_format;
        }
        if (depth_width_ != frame.width || depth_height_ != frame.height) {
            device_->destroy(depth_);  // deferred: the frame in flight can still use it
            depth_ = {};
            auto depth = device_->create_texture({.width = frame.width,
                                                  .height = frame.height,
                                                  .format = rhi::Format::D32Float,
                                                  .usage = rhi::TextureUsage::DepthAttachment,
                                                  .debug_name = "scene depth"});
            if (!depth) {
                return std::unexpected(depth.error());
            }
            depth_ = *depth;
            depth_width_ = frame.width;
            depth_height_ = frame.height;
        }
        return {};
    }

    void PlayerApp::fail(const char* what, const Error& error) {
        Log::error("{}: {}", what, error.message);
        failed_ = true;
        quit();
    }
}  // namespace ge::player
