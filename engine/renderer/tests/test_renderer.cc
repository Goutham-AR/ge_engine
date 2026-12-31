#include <doctest/doctest.h>

#include <cstddef>
#include <filesystem>
#include <memory>
#include <span>
#include <vector>

#include "gengine/assets/formats.hh"
#include "gengine/core/math/common.hh"
#include "gengine/core/math/mat4.hh"
#include "gengine/renderer/renderer.hh"
#include "gengine/rhi/command_list.hh"
#include "gengine/rhi_vulkan/vulkan_device.hh"

// GPU tests (label "gpu"): a headless device renders into an offscreen target that is read back.
using namespace ge;
using namespace ge::renderer;

namespace {
    constexpr u32 kSize = 64;

    std::filesystem::path shader_dir() { return GE_TEST_SHADER_DIR; }

    assets::MeshData quad() {
        assets::MeshData mesh;
        for (const Vec2 p : {Vec2{-0.5f, -0.5f}, Vec2{0.5f, -0.5f}, Vec2{0.5f, 0.5f}, Vec2{-0.5f, 0.5f}}) {
            mesh.vertices.push_back(assets::MeshVertex{.position = {p.x, p.y, 0}, .normal = {0, 0, 1}, .uv = {0, 0}});
        }
        mesh.indices = {0, 1, 2, 0, 2, 3};  // counter-clockwise seen from +Z
        mesh.bounds = Aabb{.min = {-0.5f, -0.5f, 0}, .max = {0.5f, 0.5f, 0}};
        return mesh;
    }

    struct Fixture {
        std::unique_ptr<rhi::Device> device;
        std::unique_ptr<Renderer> renderer;
        RenderTarget target;
        rhi::BufferHandle readback;

        Fixture() {
            auto created = rhi::vulkan::create_device({.enable_validation = true});
            REQUIRE_MESSAGE(created.has_value(), (created ? "" : created.error().message));
            device = std::move(*created);
            auto r = Renderer::create(*device, shader_dir(), rhi::Format::RGBA8Unorm,
                                      {.final_state = rhi::TextureState::TransferSrc});
            REQUIRE_MESSAGE(r.has_value(), (r ? "" : r.error().message));
            renderer = std::move(*r);
            auto color =
                device->create_texture({.width = kSize,
                                        .height = kSize,
                                        .format = rhi::Format::RGBA8Unorm,
                                        .usage = rhi::TextureUsage::ColorAttachment | rhi::TextureUsage::TransferSrc,
                                        .debug_name = "test color"});
            auto depth = device->create_texture({.width = kSize,
                                                 .height = kSize,
                                                 .format = rhi::Format::D32Float,
                                                 .usage = rhi::TextureUsage::DepthAttachment,
                                                 .debug_name = "test depth"});
            auto buffer = device->create_buffer({.size = u64{kSize} * kSize * 4,
                                                 .usage = rhi::BufferUsage::TransferDst,
                                                 .memory = rhi::MemoryUsage::GpuToCpu,
                                                 .debug_name = "test readback"});
            REQUIRE((color && depth && buffer));
            target = RenderTarget{.color = *color, .depth = *depth, .width = kSize, .height = kSize};
            readback = *buffer;
        }

        ~Fixture() {
            renderer.reset();
            device->destroy(target.color);
            device->destroy(target.depth);
            device->destroy(readback);
            device->wait_idle();
            CHECK(device->validation_error_count() == 0);
        }

        Fixture(const Fixture&) = delete;
        Fixture& operator=(const Fixture&) = delete;
        Fixture(Fixture&&) = delete;
        Fixture& operator=(Fixture&&) = delete;

        RenderStats draw(const RenderWorld& world) {
            RenderStats stats;
            auto submitted = device->submit_immediate([&](rhi::CommandList& cmd) {
                stats = renderer->render(cmd, target, world);
                cmd.copy_texture_to_buffer(target.color, readback);
            });
            REQUIRE(submitted.has_value());
            return stats;
        }

        std::span<const std::byte> pixel(u32 x, u32 y) {
            auto bytes = device->mapped(readback);
            REQUIRE(bytes.has_value());
            return bytes->subspan((static_cast<std::size_t>(y) * kSize + x) * 4, 4);
        }
    };

    RenderWorld camera_world() {
        RenderWorld world;
        world.camera_position = {0, 0, 2};
        world.view = look_at(world.camera_position, {0, 0, 0}, {0, 1, 0});
        world.projection = perspective_reverse_z(radians(60.0f), 1.0f, 0.1f, 100.0f);
        world.clear_color = Vec4{0, 0, 1, 1};
        return world;
    }

    const Guid kQuad{0x51, 0x1};
}  // namespace

TEST_CASE("renderer draws an uploaded mesh into the target") {
    Fixture f;
    REQUIRE(f.renderer->upload_mesh(kQuad, quad()).has_value());
    CHECK(f.renderer->has_mesh(kQuad));
    RenderWorld world = camera_world();
    world.objects.push_back(RenderObject{.world = Mat4::identity(), .mesh = kQuad, .base_color = {0, 1, 0, 1}});
    const RenderStats stats = f.draw(world);
    CHECK(stats.drawn == 1);
    CHECK(stats.skipped == 0);
    const auto centre = f.pixel(kSize / 2, kSize / 2);
    CHECK(static_cast<u32>(centre[1]) > 10);  // lit green
    CHECK(centre[0] < std::byte{8});          // dielectric specular can add a small neutral contribution
    CHECK(centre[2] < std::byte{8});
    const auto corner = f.pixel(0, 0);
    CHECK(corner[0] == std::byte{0});
    CHECK(corner[1] == std::byte{0});
    CHECK(corner[2] == std::byte{255});
}

TEST_CASE("an uploaded texture modulates the base colour") {
    Fixture f;
    const Guid tex{0x7e, 0x1};
    assets::TextureData red{.width = 1, .height = 1, .srgb = false, .rgba8 = {}};
    for (u8 b : {u8{255}, u8{0}, u8{0}, u8{255}}) {
        red.rgba8.push_back(std::byte{b});
    }
    REQUIRE(f.renderer->upload_mesh(kQuad, quad()).has_value());
    REQUIRE(f.renderer->upload_texture(tex, red).has_value());
    CHECK(f.renderer->has_texture(tex));
    RenderWorld world = camera_world();
    world.objects.push_back(RenderObject{.world = Mat4::identity(), .mesh = kQuad, .texture = tex});
    f.draw(world);
    const auto centre = f.pixel(kSize / 2, kSize / 2);
    CHECK(static_cast<u32>(centre[0]) > 10);
    CHECK(centre[1] < std::byte{8});
    CHECK(centre[2] < std::byte{8});
}

TEST_CASE("roughness changes highlight width and the reflection follows the camera") {
    Fixture f;
    REQUIRE(f.renderer->upload_mesh(kQuad, quad()).has_value());
    RenderWorld world = camera_world();
    world.to_light = {0, 0, 1};
    world.light_intensity = 0.5f;
    world.objects.push_back(RenderObject{.mesh = kQuad, .base_color = {0, 0, 0, 1}, .roughness = 0.25f});
    const auto red = [&](u32 x) { return static_cast<u32>(f.pixel(x, kSize / 2)[0]); };
    f.draw(world);
    const u32 smooth_peak = red(32);
    const u32 smooth_edge = red(44);
    CHECK(smooth_peak > 50);
    CHECK(smooth_edge * 4 < smooth_peak);

    world.objects.front().roughness = 0.5f;
    f.draw(world);
    const u32 rough_peak = red(32);
    CHECK(rough_peak > 3);
    CHECK(rough_peak * 4 < smooth_peak);
    CHECK(red(44) * 2 > rough_peak);

    world.objects.front().roughness = 0.25f;
    world.camera_position = {1, 0, 2};
    world.view = look_at(world.camera_position, {}, {0, 1, 0});
    f.draw(world);
    CHECK(red(32) * 8 < smooth_peak);
}

TEST_CASE("metallic tints the highlight and removes diffuse reflection") {
    Fixture f;
    REQUIRE(f.renderer->upload_mesh(kQuad, quad()).has_value());
    RenderWorld world = camera_world();
    world.to_light = {0, 0, 1};
    world.light_intensity = 0.5f;
    world.objects.push_back(RenderObject{.mesh = kQuad, .base_color = {0.25f, 0, 0, 0.5f}, .roughness = 0.35f});
    f.draw(world);
    const auto dielectric = f.pixel(32, 32);
    const auto dielectric_red = static_cast<u32>(dielectric[0]);
    CHECK(dielectric[1] > std::byte{10});
    CHECK(dielectric[1] == dielectric[2]);
    world.objects.front().metallic = 1.0f;
    f.draw(world);
    const auto metal = f.pixel(32, 32);
    CHECK(static_cast<u32>(metal[0]) > dielectric_red * 2);
    CHECK(metal[1] == std::byte{0});
    CHECK(metal[2] == std::byte{0});
    CHECK(metal[3] == std::byte{128});

    world.to_light = {1, 0, 0.5f};
    f.draw(world);
    const auto off_axis = static_cast<u32>(f.pixel(32, 32)[0]);
    world.objects.front().metallic = 0.0f;
    f.draw(world);
    CHECK(static_cast<u32>(f.pixel(32, 32)[0]) > off_axis + 4);
}

TEST_CASE("direct lighting respects light color and intensity, with bounded material inputs") {
    Fixture f;
    REQUIRE(f.renderer->upload_mesh(kQuad, quad()).has_value());
    RenderWorld world = camera_world();
    world.to_light = {0, 0, 1};
    world.light_color = {0, 1, 0};
    world.light_intensity = 1;
    world.objects.push_back(RenderObject{.mesh = kQuad, .metallic = -1, .roughness = 2});
    f.draw(world);
    const auto lit = f.pixel(32, 32);
    CHECK(lit[0] == lit[2]);
    // At normal incidence, white with roughness 1 gives 0.96/pi diffuse, 0.04/(4*pi)
    // specular and 0.0816 ambient. Allow for pixel position and UNORM rounding.
    CHECK(lit[1] >= std::byte{98});
    CHECK(lit[1] <= std::byte{101});
    const auto ambient = lit[0];
    world.light_intensity = 0;
    f.draw(world);
    CHECK(f.pixel(32, 32)[1] == ambient);
    world.light_intensity = 1;
    world.objects.front().roughness = 0;
    f.draw(world);
    CHECK(f.pixel(32, 32)[1] == std::byte{255});
    world.to_light = {0, 0, -1};
    f.draw(world);
    CHECK(f.pixel(32, 32)[1] == ambient);
}

TEST_CASE("non-uniform scaling uses the inverse transpose for normals, including mirrors") {
    Fixture f;
    auto mesh = quad();
    for (auto& vertex : mesh.vertices) vertex.normal = normalize(Vec3{1, 0, 1});
    REQUIRE(f.renderer->upload_mesh(kQuad, mesh).has_value());
    RenderWorld world = camera_world();
    world.to_light = {0, 0, 1};
    world.light_intensity = 2;
    world.objects.push_back(RenderObject{.mesh = kQuad});
    for (const f32 scale : {4.0f, -4.0f}) {
        world.objects.front().world = scaling({scale, 1, 1});
        f.draw(world);
        CHECK(f.pixel(32, 32)[0] > std::byte{150});
    }
}

TEST_CASE("objects with missing meshes are skipped and counted") {
    Fixture f;
    RenderWorld world = camera_world();
    world.objects.push_back(RenderObject{.world = Mat4::identity(), .mesh = Guid{0xdead, 1}});
    const RenderStats stats = f.draw(world);
    CHECK(stats.drawn == 0);
    CHECK(stats.skipped == 1);
    CHECK(f.pixel(kSize / 2, kSize / 2)[2] == std::byte{255});  // only the clear colour
}

TEST_CASE("more than 4096 objects are capped") {
    Fixture f;
    REQUIRE(f.renderer->upload_mesh(kQuad, quad()).has_value());
    RenderWorld world = camera_world();
    world.objects.assign(kMaxRenderObjects + 1, RenderObject{.world = Mat4::identity(), .mesh = kQuad});
    const RenderStats stats = f.draw(world);
    CHECK(stats.drawn == kMaxRenderObjects);
    CHECK(stats.skipped == 1);
}

TEST_CASE("re-uploading a mesh replaces it") {
    Fixture f;
    REQUIRE(f.renderer->upload_mesh(kQuad, quad()).has_value());
    REQUIRE(f.renderer->upload_mesh(kQuad, quad()).has_value());
    RenderWorld world = camera_world();
    world.objects.push_back(RenderObject{.world = Mat4::identity(), .mesh = kQuad});
    CHECK(f.draw(world).drawn == 1);
}

TEST_CASE("a translated object is drawn off-centre") {
    // Pins the column-major world matrix load in the shader: identity would hide a transpose bug.
    Fixture f;
    REQUIRE(f.renderer->upload_mesh(kQuad, quad()).has_value());
    RenderWorld world = camera_world();
    world.objects.push_back(
        RenderObject{.world = translation({0.6f, 0, 0}), .mesh = kQuad, .base_color = {0, 1, 0, 1}});
    f.draw(world);
    CHECK(f.pixel(kSize / 2 - 8, kSize / 2)[2] == std::byte{255});        // left of centre: clear colour
    CHECK(static_cast<u32>(f.pixel(kSize / 2 + 16, kSize / 2)[1]) > 10);  // right: the quad
}

TEST_CASE("a mesh with an out-of-range index is rejected") {
    Fixture f;
    assets::MeshData bad = quad();
    bad.indices[5] = 4;
    const auto result = f.renderer->upload_mesh(kQuad, bad);
    REQUIRE_FALSE(result.has_value());
    CHECK(result.error().code == ErrorCode::InvalidArgument);
    CHECK_FALSE(f.renderer->has_mesh(kQuad));
}

TEST_CASE("a mirrored object keeps its front faces") {
    // A negative determinant reverses the winding on screen; glTF requires the front face to follow it.
    Fixture f;
    REQUIRE(f.renderer->upload_mesh(kQuad, quad()).has_value());
    const auto centre_is_lit = [&](const std::vector<Mat4>& matrices) {
        RenderWorld world = camera_world();
        for (const Mat4& m : matrices) {
            world.objects.push_back(RenderObject{.world = m, .mesh = kQuad, .base_color = {0, 1, 0, 1}});
        }
        CHECK(f.draw(world).drawn == matrices.size());
        return static_cast<u32>(f.pixel(kSize / 2, kSize / 2)[1]) > 10;
    };
    const Mat4 off_screen = translation({100, 0, 0});
    CHECK(centre_is_lit({scaling({-1, 1, 1})}));
    CHECK(centre_is_lit({scaling({1, -1, 1})}));
    // Mirrored along the view axis, the quad faces away from the camera and must be culled.
    CHECK_FALSE(centre_is_lit({scaling({1, 1, -1})}));
    // The front face is chosen per object, whatever was drawn before it.
    CHECK(centre_is_lit({off_screen * scaling({-1, 1, 1}), Mat4::identity()}));
    CHECK(centre_is_lit({off_screen, scaling({-1, 1, 1})}));
}
