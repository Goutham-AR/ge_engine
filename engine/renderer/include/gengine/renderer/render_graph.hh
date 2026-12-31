#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "gengine/core/error.hh"
#include "gengine/rhi/command_list.hh"

namespace ge::renderer {
    // Textures belong to the caller. Undefined discards the old contents. An absent final state leaves the
    // texture in the state of its last use.
    struct GraphTexture {
        rhi::TextureState initial = rhi::TextureState::Undefined;
        std::optional<rhi::TextureState> final_state;
    };

    struct TextureUse {
        std::size_t texture;  // index in GraphDesc::textures
        rhi::TextureState state;
    };

    struct GraphPass {
        std::string name;
        std::vector<TextureUse> uses;
    };

    struct GraphDesc {
        std::vector<GraphTexture> textures;
        std::vector<GraphPass> passes;
    };

    // One producer per texture. Attachment and transfer destination uses write, shader and transfer source
    // uses read. Readers see the producer's output regardless of declaration order, or the imported contents
    // if there is no producer. Use distinct textures for successive versions of an image.
    class RenderGraph {
    public:
        struct Lifetime {
            std::size_t first;  // inclusive positions in execution order
            std::size_t last;
        };

        static Result<RenderGraph> compile(const GraphDesc& desc);
        [[nodiscard]] std::span<const Lifetime> lifetimes() const { return lifetimes_; }

        // Bind distinct, live handles in declaration order each frame. record(pass index) records just that
        // pass's commands on cmd, ending any rendering scope before returning. No graph allocation per frame.
        template <typename Record>
        Result<void> execute(rhi::CommandList& cmd, std::span<const rhi::TextureHandle> textures,
                             Record&& record) const {
            if (auto valid = validate(textures); !valid) return valid;
            const auto transition = [&](const std::vector<Barrier>& barriers) {
                for (const auto& barrier : barriers) {
                    cmd.texture_barrier(textures[barrier.texture], barrier.from, barrier.to);
                }
            };
            for (const auto& step : steps_) {
                transition(step.before);
                record(step.pass);
            }
            transition(final_);
            return {};
        }

    private:
        struct Barrier {
            std::size_t texture;
            rhi::TextureState from;
            rhi::TextureState to;
        };
        struct Step {
            std::size_t pass;
            std::vector<Barrier> before;
        };

        [[nodiscard]] Result<void> validate(std::span<const rhi::TextureHandle> textures) const;
        std::vector<Step> steps_;
        std::vector<Barrier> final_;
        std::vector<Lifetime> lifetimes_;
    };
}  // namespace ge::renderer
