#pragma once

#include <algorithm>
#include <cmath>

#include "gengine/assets/formats.hh"
#include "gengine/core/math/common.hh"
#include "gengine/core/math/mat4.hh"
#include "gengine/renderer/render_world.hh"

namespace material_grid {
    inline constexpr ge::Guid kSphere{0, 1};
    inline constexpr int kRows = 5;
    inline constexpr int kColumns = 9;
    inline constexpr float kSpacing = 2.4f;
    inline constexpr float kMaxOrbit = 0.4f;

    // One shared unit sphere. The poles need only one triangle per longitude.
    inline ge::assets::MeshData sphere() {
        constexpr ge::u32 kRings = 64;
        constexpr ge::u32 kSlices = 128;
        ge::assets::MeshData mesh;
        mesh.bounds = {.min = {-1, -1, -1}, .max = {1, 1, 1}};
        for (ge::u32 ring = 0; ring <= kRings; ++ring) {
            const float phi = ge::kPi * static_cast<float>(ring) / kRings;
            const float radius = ring == kRings ? 0.0f : std::sin(phi);
            for (ge::u32 slice = 0; slice < kSlices; ++slice) {
                const float theta = 2 * ge::kPi * static_cast<float>(slice) / kSlices;
                const ge::Vec3 n{radius * std::cos(theta), std::cos(phi), radius * std::sin(theta)};
                mesh.vertices.push_back({.position = n, .normal = n});
                if (ring == kRings) continue;
                const ge::u32 a = ring * kSlices + slice;
                const ge::u32 b = ring * kSlices + (slice + 1) % kSlices;
                if (ring > 0) mesh.indices.insert(mesh.indices.end(), {a, b, a + kSlices});
                if (ring + 1 < kRings) mesh.indices.insert(mesh.indices.end(), {b, b + kSlices, a + kSlices});
            }
        }
        return mesh;
    }

    inline ge::renderer::RenderWorld scene() {
        ge::renderer::RenderWorld world;
        world.clear_color = {0.012f, 0.017f, 0.027f, 1};
        world.to_light = {-0.45f, 0.65f, 0.8f};
        for (int row = 0; row < kRows; ++row) {
            for (int column = 0; column < kColumns; ++column) {
                const float x = kSpacing * static_cast<float>(column - kColumns / 2);
                const float y = kSpacing * static_cast<float>(row - kRows / 2);
                world.objects.push_back({.world = ge::translation({x, y, 0}),
                                         .mesh = kSphere,
                                         .base_color = {0.85f, 0.32f, 0.12f, 1},
                                         .metallic = static_cast<float>(row) / (kRows - 1),
                                         .roughness = static_cast<float>(column) / (kColumns - 1)});
            }
        }
        return world;
    }

    inline void set_camera(ge::renderer::RenderWorld& world, float aspect, float angle) {
        // Fit the nearer edge when orbiting. A narrow field of view keeps the end columns comparable.
        constexpr float kFov = ge::radians(24.0f);
        constexpr float kHalfWidth = kSpacing * (kColumns / 2);
        constexpr float kHalfHeight = kSpacing * (kRows / 2);
        const float extent = std::max(kHalfHeight + 1.6f, (kHalfWidth + 1.6f) / aspect);
        const float distance = extent / std::tan(kFov / 2) + kHalfWidth * std::abs(std::sin(angle));
        world.camera_position = {distance * std::sin(angle), 0, distance * std::cos(angle)};
        world.view = ge::look_at(world.camera_position, {}, {0, 1, 0});
        world.projection = ge::perspective_reverse_z(kFov, aspect, 0.1f, distance + 20);
    }
}  // namespace material_grid
