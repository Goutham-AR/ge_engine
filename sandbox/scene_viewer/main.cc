// Render a cooked glTF scene through the ECS or a procedural material grid with --materials.
// Exits 1 on any asset/render error or if Vulkan validation reported errors.

#include <algorithm>
#include <array>
#include <filesystem>
#include <memory>
#include <optional>
#include <string_view>

#include "gengine/assets/formats.hh"
#include "gengine/assets/loader.hh"
#include "gengine/core/error.hh"
#include "gengine/core/log.hh"
#include "gengine/core/math/bounds.hh"
#include "gengine/core/math/common.hh"
#include "gengine/core/math/mat4.hh"
#include "gengine/core/math/quat.hh"
#include "gengine/core/math/transform.hh"
#include "gengine/platform/input.hh"
#include "gengine/renderer/renderer.hh"
#include "gengine/rhi/device.hh"
#include "gengine/rhi_vulkan/vulkan_device.hh"
#include "gengine/runtime/application.hh"
#include "gengine/runtime/render_assets.hh"
#include "gengine/runtime/render_extraction.hh"
#include "gengine/scene/components.hh"
#include "gengine/scene/hierarchy.hh"
#include "gengine/scene/instantiate.hh"
#include "gengine/scene/world.hh"
#include "material_grid.hh"

namespace {
    constexpr const char* kScene = "CesiumMilkTruck.gltf";
    constexpr ge::f32 kSpinRadiansPerSecond = 0.5f;
    constexpr ge::f32 kCameraDistanceInRadii = 2.5f;

    class SceneViewer : public ge::Application {
    public:
        explicit SceneViewer(bool materials) : ge::Application(make_config(materials)), materials_(materials) {}

        [[nodiscard]] int exit_code() const { return failed_ || validation_errors_ > 0 ? 1 : 0; }

    private:
        ge::Result<void> load_truck() {
            auto loader = ge::assets::AssetLoader::open(GE_COOKED_DIR);
            if (!loader) {
                return std::unexpected(loader.error());
            }
            loader_.emplace(std::move(*loader));
            auto scene_guid = loader_->find(kScene, ge::assets::AssetType::Scene);
            if (!scene_guid) {
                return std::unexpected(scene_guid.error());
            }
            auto scene = loader_->load_scene(*scene_guid);
            if (!scene) {
                return std::unexpected(scene.error());
            }
            ge::scene::register_components();
            root_ = world_.create();
            world_.add<ge::scene::Name>(root_, "root");
            world_.add<ge::scene::Transform>(root_);
            const auto entities = ge::scene::instantiate(world_, *scene, root_);
            ge::Log::info("instantiated {} entities from {}", entities.size(), kScene);
            ge::scene::update_world_transforms(world_);
            return place_camera();
        }

    protected:
        ge::Result<void> on_init() override {
            if (materials_) {
                render_world_ = material_grid::scene();
            } else if (auto loaded = load_truck(); !loaded) {
                return loaded;
            }

            auto surface = window().native_surface();
            if (!surface) {
                return std::unexpected(surface.error());
            }
            const auto size = window().framebuffer_size();
            auto device = ge::rhi::vulkan::create_device({.surface = *surface,
                                                          .width = static_cast<ge::u32>(size.width),
                                                          .height = static_cast<ge::u32>(size.height)});
            if (!device) {
                return std::unexpected(device.error());
            }
            device_ = std::move(*device);
            ge::Log::info("Resize, minimize and restore the window; press Esc to quit");
            return {};
        }

        void on_update(double dt) override {
            const float step = kSpinRadiansPerSecond * static_cast<ge::f32>(dt);
            if (materials_) {
                if (window().input().is_down(ge::Key::A)) angle_ -= step;
                if (window().input().is_down(ge::Key::D)) angle_ += step;
                angle_ = std::clamp(angle_, -material_grid::kMaxOrbit, material_grid::kMaxOrbit);
            } else if (auto* t = world_.get<ge::scene::Transform>(root_); t != nullptr) {
                angle_ += step;
                t->rotation = ge::from_axis_angle({0, 1, 0}, angle_);
            }
            if (window().input().was_pressed(ge::Key::Escape)) {
                quit();
            }
        }

        void on_render() override {
            const auto size = window().framebuffer_size();
            auto frame = device_->begin_frame(static_cast<ge::u32>(size.width), static_cast<ge::u32>(size.height));
            if (!frame) {
                fail("begin_frame", frame.error());
                return;
            }
            if (!frame->has_value()) {
                return;  // minimized
            }
            const ge::rhi::Frame& f = **frame;
            if (auto ready = prepare_targets(f); !ready) {
                fail("prepare_targets", ready.error());
                return;
            }

            const ge::f32 aspect = static_cast<ge::f32>(f.width) / static_cast<ge::f32>(f.height);
            if (!loader_) {
                material_grid::set_camera(render_world_, aspect, angle_);
            } else {
                const auto& loader = *loader_;
                ge::scene::update_world_transforms(world_);
                if (!ge::runtime::extract_render_world(world_, aspect, render_world_)) {
                    fail("extract_render_world", ge::Error{ge::ErrorCode::NotFound, "the scene has no camera"});
                }
                if (auto synced = ge::runtime::sync_render_assets(world_, loader, *renderer_); !synced) {
                    fail("sync_render_assets", synced.error());
                } else if (*synced > 0) {
                    ge::Log::info("uploaded {} assets", *synced);
                }
            }
            stats_ = renderer_->render(
                *f.cmd, {.color = f.backbuffer, .depth = depth_, .width = f.width, .height = f.height}, render_world_);
            if (auto ended = device_->end_frame(); !ended) {
                fail("end_frame", ended.error());
            }
        }

        void on_shutdown() override {
            if (!device_) {
                return;
            }
            device_->wait_idle();
            renderer_.reset();
            device_->destroy(depth_);
            device_->wait_idle();
            validation_errors_ = device_->validation_error_count();
            ge::Log::info("last frame: {} drawn, {} skipped", stats_.drawn, stats_.skipped);
            ge::Log::info("{} validation errors", validation_errors_);
            device_.reset();
        }

    private:
        static ge::ApplicationConfig make_config(bool materials) {
            ge::ApplicationConfig config;
            config.window.title =
                materials ? "PBR | Roughness increases right, metallic increases up | A/D to orbit" : "scene_viewer";
            return config;
        }

        // The world AABB of every mesh (cooked bounds through its world matrix) frames the camera.
        ge::Result<void> place_camera() {
            std::optional<ge::Aabb> bounds;
            std::optional<ge::Error> error;
            world_.each<ge::scene::WorldTransform, ge::scene::MeshRenderer>(
                [&](ge::scene::Entity, const ge::scene::WorldTransform& t, const ge::scene::MeshRenderer& m) {
                    auto mesh = loader_->load_mesh(m.mesh);
                    if (!mesh) {
                        error = mesh.error();
                        return;
                    }
                    const ge::Aabb& b = mesh->bounds;
                    for (ge::u32 corner = 0; corner < 8; ++corner) {
                        const ge::Vec3 p = ge::transform_point(
                            t.matrix, {(corner & 1U) != 0 ? b.max.x : b.min.x, (corner & 2U) != 0 ? b.max.y : b.min.y,
                                       (corner & 4U) != 0 ? b.max.z : b.min.z});
                        bounds = bounds ? ge::Aabb{.min = ge::min(bounds->min, p), .max = ge::max(bounds->max, p)}
                                        : ge::Aabb{.min = p, .max = p};
                    }
                });
            if (error) {
                return std::unexpected(*error);
            }
            if (!bounds) {
                return ge::make_error(ge::ErrorCode::InvalidArgument, "{} has no meshes", kScene);
            }
            const ge::Vec3 centre = (bounds->min + bounds->max) * 0.5f;
            const ge::f32 radius = std::max(ge::length(bounds->max - centre), 0.01f);
            const ge::Vec3 eye =
                centre + ge::normalize(ge::Vec3{0.0f, 0.45f, 1.0f}) * (radius * kCameraDistanceInRadii);
            const auto camera_world = ge::inverse(ge::look_at(eye, centre, {0, 1, 0}));
            if (!camera_world) {
                return ge::make_error(ge::ErrorCode::InvalidArgument, "cannot place the scene camera");
            }
            const ge::Trs trs = ge::decompose(*camera_world);
            const ge::scene::Entity camera = world_.create();
            world_.add<ge::scene::Name>(camera, "camera");
            world_.add<ge::scene::Transform>(camera, trs.translation, trs.rotation, ge::Vec3{1, 1, 1});
            world_.add<ge::scene::Camera>(camera, ge::radians(50.0f), std::max(radius * 0.01f, 0.01f),
                                          radius * kCameraDistanceInRadii * 4.0f);
            ge::scene::update_world_transforms(world_);
            ge::Log::info("scene radius {:.2f}, camera at ({:.2f}, {:.2f}, {:.2f})", radius, eye.x, eye.y, eye.z);
            return {};
        }

        // The renderer follows the swapchain format and the depth buffer the backbuffer size; both are known only
        // once a frame exists. Old objects are destroyed deferred, so the in-flight frame keeps using them.
        ge::Result<void> prepare_targets(const ge::rhi::Frame& f) {
            if (renderer_format_ != f.backbuffer_format) {
                // Recreating the renderer drops its uploaded assets; sync_render_assets uploads them again.
                renderer_.reset();
                auto renderer = ge::renderer::Renderer::create(*device_, GE_SHADER_DIR, f.backbuffer_format,
                                                               {.final_state = ge::rhi::TextureState::Present});
                if (!renderer) {
                    return std::unexpected(renderer.error());
                }
                renderer_ = std::move(*renderer);
                if (materials_) {
                    if (auto uploaded = renderer_->upload_mesh(material_grid::kSphere, material_grid::sphere());
                        !uploaded) {
                        return uploaded;
                    }
                }
                renderer_format_ = f.backbuffer_format;
            }
            if (depth_width_ != f.width || depth_height_ != f.height) {
                device_->destroy(depth_);
                depth_ = {};
                auto depth = device_->create_texture({.width = f.width,
                                                      .height = f.height,
                                                      .format = ge::rhi::Format::D32Float,
                                                      .usage = ge::rhi::TextureUsage::DepthAttachment,
                                                      .debug_name = "scene depth"});
                if (!depth) {
                    return std::unexpected(depth.error());
                }
                depth_ = *depth;
                depth_width_ = f.width;
                depth_height_ = f.height;
            }
            return {};
        }

        void fail(const char* what, const ge::Error& error) {
            ge::Log::error("{}: {}", what, error.message);
            failed_ = true;
            quit();
        }

        bool materials_;
        std::optional<ge::assets::AssetLoader> loader_;
        ge::scene::World world_;
        ge::scene::Entity root_;
        std::unique_ptr<ge::rhi::Device> device_;
        std::unique_ptr<ge::renderer::Renderer> renderer_;
        ge::rhi::Format renderer_format_ = ge::rhi::Format::Undefined;
        ge::renderer::RenderWorld render_world_;
        ge::renderer::RenderStats stats_;
        ge::rhi::TextureHandle depth_;
        ge::u32 depth_width_ = 0;
        ge::u32 depth_height_ = 0;
        ge::f32 angle_ = 0.0f;
        bool failed_ = false;
        ge::u32 validation_errors_ = 0;
    };
}  // namespace

int main(int argc, char** argv) {  // NOLINT(bugprone-exception-escape)
    const bool materials = argc == 2 && std::string_view{argv[1]} == "--materials";
    if (argc > 1 && !materials) {
        ge::Log::error("usage: scene_viewer [--materials]");
        return 1;
    }
    SceneViewer app{materials};
    const int code = app.run();
    if (code != 0) {
        return code;
    }
    return app.exit_code();
}
