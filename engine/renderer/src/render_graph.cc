#include "gengine/renderer/render_graph.hh"

#include <algorithm>
#include <utility>

namespace ge::renderer {
    namespace {
        using State = rhi::TextureState;

        bool writes(State state) {
            return state == State::ColorAttachment || state == State::DepthAttachment || state == State::TransferDst;
        }

        struct Resource {
            State state;
            std::optional<std::size_t> writer;
            std::vector<std::size_t> readers;
        };
    }  // namespace

    Result<RenderGraph> RenderGraph::compile(const GraphDesc& desc) {
        std::vector<Resource> resources;
        resources.reserve(desc.textures.size());
        for (const auto& texture : desc.textures) {
            if (texture.final_state == State::Undefined) {
                return make_error(ErrorCode::InvalidArgument, "texture {} cannot end in Undefined", resources.size());
            }
            resources.push_back({.state = texture.initial});
        }

        for (std::size_t i = 0; i < desc.passes.size(); ++i) {
            const auto& pass = desc.passes[i];
            for (const auto& [texture, state] : pass.uses) {
                if (texture >= resources.size()) {
                    return make_error(ErrorCode::InvalidArgument, "{}: unknown texture {}", pass.name, texture);
                }
                auto& resource = resources[texture];
                if (resource.writer == i || (!resource.readers.empty() && resource.readers.back() == i)) {
                    return make_error(ErrorCode::InvalidArgument, "{}: repeated texture {}", pass.name, texture);
                }
                if (writes(state)) {
                    if (resource.writer) {
                        return make_error(ErrorCode::InvalidArgument, "{} and {} both write texture {}",
                                          desc.passes[*resource.writer].name, pass.name, texture);
                    }
                    resource.writer = i;
                } else if (state == State::ShaderRead || state == State::TransferSrc) {
                    resource.readers.push_back(i);
                } else {
                    return make_error(ErrorCode::InvalidArgument, "{}: invalid pass state for texture {}", pass.name,
                                      texture);
                }
            }
        }

        // Each produced texture contributes one dependency to each reader. Count and release those edges
        // separately even when two passes share several textures.
        std::vector<std::size_t> pending(desc.passes.size());
        for (std::size_t i = 0; i < resources.size(); ++i) {
            const auto& resource = resources[i];
            if (resource.writer) {
                for (const auto reader : resource.readers) ++pending[reader];
            } else if (resource.readers.empty()) {
                return make_error(ErrorCode::InvalidArgument, "unused texture {}", i);
            } else if (resource.state == State::Undefined) {
                return make_error(ErrorCode::InvalidArgument, "{} reads uninitialized texture {}",
                                  desc.passes[resource.readers.front()].name, i);
            }
        }

        RenderGraph graph;
        graph.steps_.reserve(desc.passes.size());
        graph.lifetimes_.resize(resources.size(), {.first = desc.passes.size(), .last = 0});
        // Pick the first ready pass in declaration order for a deterministic schedule.
        std::vector<bool> scheduled(desc.passes.size());
        while (graph.steps_.size() < desc.passes.size()) {
            std::size_t pass = 0;
            while (pass < pending.size() && (scheduled[pass] || pending[pass] != 0)) ++pass;
            if (pass == pending.size()) {
                return make_error(ErrorCode::InvalidArgument, "render graph contains a dependency cycle");
            }
            scheduled[pass] = true;
            Step step{.pass = pass};
            for (const auto& [texture, state] : desc.passes[pass].uses) {
                auto& lifetime = graph.lifetimes_[texture];
                lifetime.first = std::min(lifetime.first, graph.steps_.size());
                lifetime.last = graph.steps_.size();
                auto& resource = resources[texture];
                if (resource.state != state) {
                    step.before.push_back({texture, resource.state, state});
                    resource.state = state;
                }
                if (resource.writer == pass) {
                    for (const auto reader : resource.readers) --pending[reader];
                }
            }
            graph.steps_.push_back(std::move(step));
        }
        for (std::size_t i = 0; i < resources.size(); ++i) {
            const auto final_state = desc.textures[i].final_state;
            if (final_state && *final_state != resources[i].state) {
                graph.final_.push_back({i, resources[i].state, *final_state});
            }
        }
        return graph;
    }

    Result<void> RenderGraph::validate(std::span<const rhi::TextureHandle> textures) const {
        if (textures.size() != lifetimes_.size()) {
            return make_error(ErrorCode::InvalidArgument, "expected {} textures, got {}", lifetimes_.size(),
                              textures.size());
        }
        for (std::size_t i = 0; i < textures.size(); ++i) {
            if (!textures[i].valid()) {
                return make_error(ErrorCode::InvalidArgument, "invalid texture at slot {}", i);
            }
            for (std::size_t j = 0; j < i; ++j) {
                if (textures[i] == textures[j]) {
                    return make_error(ErrorCode::InvalidArgument, "texture slots {} and {} alias", i, j);
                }
            }
        }
        return {};
    }
}  // namespace ge::renderer
