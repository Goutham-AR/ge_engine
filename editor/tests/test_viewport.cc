#include <doctest/doctest.h>

#include <array>
#include <memory>

#include "gengine/core/guid.hh"
#include "gengine/renderer/render_world.hh"
#include "gengine/rhi/device.hh"
#include "gengine/rhi_vulkan/vulkan_device.hh"
#include "viewport.hh"

using namespace ge;
using namespace ge::editor;

// GPU test (label "gpu").
TEST_CASE("the viewport renders at each size it is given") {
    auto device = rhi::vulkan::create_device({.enable_validation = true});
    REQUIRE_MESSAGE(device.has_value(), (device ? "" : device.error().message));
    {
        auto created = Viewport::create(**device, GE_TEST_SHADER_DIR);
        REQUIRE_MESSAGE(created.has_value(), (created ? "" : created.error().message));
        Viewport& viewport = **created;
        CHECK_FALSE(viewport.texture().valid());

        const Guid mesh{1, 1};
        assets::MeshData triangle;
        triangle.vertices.resize(3);
        triangle.vertices[1].position = {1, 0, 0};
        triangle.vertices[2].position = {0, 1, 0};
        triangle.indices = {0, 1, 2};
        REQUIRE(viewport.renderer().upload_mesh(mesh, triangle).has_value());
        renderer::RenderWorld world;
        world.objects.push_back({.mesh = mesh});

        const auto render = [&] {
            const auto done = (*device)->submit_immediate([&](rhi::CommandList& cmd) { viewport.render(cmd, world); });
            CHECK_MESSAGE(done.has_value(), (done ? "" : done.error().message));
        };
        rhi::TextureHandle previous;
        for (const auto& [width, height] : std::array<std::array<u32, 2>, 2>{{{64, 64}, {128, 32}}}) {
            REQUIRE(viewport.resize(width, height).has_value());
            REQUIRE(viewport.texture().valid());
            CHECK(viewport.texture() != previous);
            CHECK((*device)->bindless_index(viewport.texture()) != rhi::kNoBindlessIndex);
            render();
            render();  // the second time the texture has been left ready for sampling

            previous = viewport.texture();
            REQUIRE(viewport.resize(width, height).has_value());
            CHECK(viewport.texture() == previous);  // same size: kept
        }

        for (const auto& [width, height] : std::array<std::array<u32, 2>, 2>{{{0, 32}, {0, 0}}}) {
            REQUIRE(viewport.resize(width, height).has_value());
            CHECK_FALSE(viewport.texture().valid());
            CHECK((*device)->bindless_index(previous) == rhi::kNoBindlessIndex);  // released
            render();
        }
    }
    (*device)->wait_idle();
    CHECK((*device)->validation_error_count() == 0);
}
