#pragma once

// Renderer-owned description of a frame. runtime fills it from the ECS each frame; the renderer never sees
// the scene.

#include <vector>

#include "gengine/core/guid.hh"
#include "gengine/core/math/mat4.hh"
#include "gengine/core/math/vec.hh"
#include "gengine/core/types.hh"
#include "gengine/rhi/handle.hh"

namespace ge::renderer {
    inline constexpr u32 kMaxRenderObjects = 4096;

    struct RenderObject {
        Mat4 world = Mat4::identity();
        Guid mesh;
        Guid texture;  // null or not uploaded: white
        Vec4 base_color{1.0f, 1.0f, 1.0f, 1.0f};
        f32 metallic = 0.0f;
        f32 roughness = 1.0f;
    };

    struct RenderWorld {
        Mat4 view = Mat4::identity();
        Mat4 projection = Mat4::identity();
        Vec3 camera_position;                // world-space eye corresponding to view
        Vec3 to_light{0.4f, 0.8f, 0.6f};     // world space; normalized by the renderer
        Vec3 light_color{1.0f, 1.0f, 1.0f};  // linear RGB
        f32 light_intensity = 3.0f;
        Vec4 clear_color{0.05f, 0.05f, 0.08f, 1.0f};
        std::vector<RenderObject> objects;
    };

    // Color follows the boundary states passed to Renderer::create. Depth is discarded and cleared each frame.
    struct RenderTarget {
        rhi::TextureHandle color;
        rhi::TextureHandle depth;  // D32Float, same size as color
        u32 width = 0;
        u32 height = 0;
    };

    struct RenderStats {
        u32 drawn = 0;
        u32 skipped = 0;  // mesh not uploaded, or beyond kMaxRenderObjects
    };
}  // namespace ge::renderer
