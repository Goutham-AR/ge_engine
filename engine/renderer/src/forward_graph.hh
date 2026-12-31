#pragma once

#include "gengine/renderer/render_graph.hh"

namespace ge::renderer {
    // Texture slots match the color and depth bindings in Renderer::render.
    inline Result<RenderGraph> compile_forward_graph(GraphTexture color) {
        using State = rhi::TextureState;
        return RenderGraph::compile(
            {.textures = {color, {}},
             .passes = {{.name = "Forward", .uses = {{0, State::ColorAttachment}, {1, State::DepthAttachment}}}}});
    }
}  // namespace ge::renderer
