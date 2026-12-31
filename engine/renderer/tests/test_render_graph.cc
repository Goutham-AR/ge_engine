#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <string_view>
#include <vector>

#include "../src/forward_graph.hh"
#include "gengine/renderer/render_graph.hh"

using namespace ge;
using namespace ge::renderer;

namespace {
    using State = rhi::TextureState;
    constexpr rhi::TextureHandle kColor{1, 1};
    constexpr rhi::TextureHandle kDepth{2, 1};

    struct Transition {
        rhi::TextureHandle texture;
        State from;
        State to;

        friend bool operator==(const Transition&, const Transition&) = default;
    };

    class Recorder final : public rhi::CommandList {
    public:
        std::vector<Transition> transitions;

        void texture_barrier(rhi::TextureHandle texture, State from, State to) override {
            transitions.push_back({texture, from, to});
        }
        void copy_buffer(rhi::BufferHandle, rhi::BufferHandle, u64) override {}
        void copy_texture_to_buffer(rhi::TextureHandle, rhi::BufferHandle) override {}
        void begin_rendering(const rhi::RenderingDesc&) override {}
        void end_rendering() override {}
        void set_scissor(const rhi::Rect&) override {}
        void bind_pipeline(rhi::PipelineHandle) override {}
        void push_constants(std::span<const std::byte>) override {}
        void bind_index_buffer(rhi::BufferHandle, rhi::IndexType) override {}
        void draw(u32, u32, u32) override {}
        void draw_indexed(u32, u32, i32) override {}
    };
}  // namespace

TEST_CASE("forward rendering transitions color and depth before drawing and exports color afterwards") {
    for (const auto output : {State::Present, State::ShaderRead, State::TransferSrc}) {
        const auto graph = compile_forward_graph({.final_state = output});
        REQUIRE(graph.has_value());
        // Reuse the compiled plan after a resize, even when the device reuses the same slots.
        for (const u32 generation : {1U, 2U}) {
            const rhi::TextureHandle color{1, generation};
            const rhi::TextureHandle depth{2, generation};
            Recorder cmd;
            int calls = 0;
            const auto result = graph->execute(cmd, std::array{color, depth}, [&](std::size_t pass) {
                ++calls;
                CHECK(pass == 0);
                REQUIRE(cmd.transitions.size() == 2);
                CHECK(cmd.transitions[0] == Transition{color, State::Undefined, State::ColorAttachment});
                CHECK(cmd.transitions[1] == Transition{depth, State::Undefined, State::DepthAttachment});
            });
            REQUIRE(result.has_value());
            CHECK(calls == 1);
            REQUIRE(cmd.transitions.size() == 3);
            CHECK(cmd.transitions.back() == Transition{color, State::ColorAttachment, output});
        }
    }
}

TEST_CASE("an already prepared color attachment stays in that state") {
    const auto graph = compile_forward_graph({.initial = State::ColorAttachment});
    REQUIRE(graph.has_value());
    Recorder cmd;
    REQUIRE(graph->execute(cmd, std::array{kColor, kDepth}, [](std::size_t) {}).has_value());
    REQUIRE(cmd.transitions.size() == 1);
    CHECK(cmd.transitions.front() == Transition{kDepth, State::Undefined, State::DepthAttachment});
}

TEST_CASE("a producer runs before all readers and repeated reads share a transition") {
    const auto graph =
        RenderGraph::compile({.textures = {{}, {}, {.initial = State::ShaderRead}},
                              .passes = {
                                  {"Light", {{0, State::ShaderRead}, {1, State::ShaderRead}, {2, State::ShaderRead}}},
                                  {"Debug", {{0, State::ShaderRead}}},
                                  {"Geometry", {{0, State::ColorAttachment}, {1, State::DepthAttachment}}},
                                  {"Readback", {{0, State::TransferSrc}}},
                              }});
    REQUIRE(graph.has_value());
    const auto lifetimes = graph->lifetimes();
    REQUIRE(lifetimes.size() == 3);
    CHECK(lifetimes[0].first == 0);
    CHECK(lifetimes[0].last == 3);
    CHECK(lifetimes[1].last == 1);
    CHECK(lifetimes[2].first == 1);
    CHECK(lifetimes[2].last == 1);

    Recorder cmd;
    std::vector<std::size_t> order;
    std::vector<std::size_t> counts;
    const std::array textures{kColor, kDepth, rhi::TextureHandle{3, 1}};
    REQUIRE(graph
                ->execute(cmd, textures,
                          [&](std::size_t pass) {
                              order.push_back(pass);
                              counts.push_back(cmd.transitions.size());
                          })
                .has_value());
    CHECK(order == std::vector<std::size_t>{2, 0, 1, 3});
    CHECK(counts == std::vector<std::size_t>{2, 4, 4, 5});
    REQUIRE(cmd.transitions.size() == 5);
    CHECK(cmd.transitions[2] == Transition{kColor, State::ColorAttachment, State::ShaderRead});
    CHECK(cmd.transitions[3] == Transition{kDepth, State::DepthAttachment, State::ShaderRead});
    CHECK(cmd.transitions[4] == Transition{kColor, State::ShaderRead, State::TransferSrc});
}

TEST_CASE("cycles, ambiguous producers and invalid resource uses fail at compile time") {
    const auto rejected = [](const GraphDesc& desc, std::string_view reason) {
        const auto graph = RenderGraph::compile(desc);
        REQUIRE_FALSE(graph.has_value());
        CHECK(graph.error().code == ErrorCode::InvalidArgument);
        CHECK(graph.error().message.contains(reason));
    };
    rejected({{{}, {}},
              {{"A", {{0, State::ColorAttachment}, {1, State::ShaderRead}}},
               {"B", {{1, State::ColorAttachment}, {0, State::ShaderRead}}}}},
             "cycle");
    rejected({{{}}, {{"A", {{0, State::ColorAttachment}}}, {"B", {{0, State::TransferDst}}}}}, "both write");
    rejected({{{}}, {{"A", {{0, State::ShaderRead}, {0, State::ColorAttachment}}}}}, "repeated");
    rejected({{{}}, {{"A", {{0, State::ShaderRead}}}}}, "uninitialized");
    rejected({{{}}, {{"A", {{1, State::TransferDst}}}}}, "unknown texture");
    rejected({{{}}, {{"A", {{0, State::Present}}}}}, "invalid pass state");
    rejected({{{.final_state = State::Undefined}}, {}}, "cannot end");
    rejected({{{}}, {}}, "unused");
}

TEST_CASE("invalid bindings fail before any command or callback") {
    const auto graph = compile_forward_graph({.final_state = State::Present});
    REQUIRE(graph.has_value());
    Recorder cmd;
    const auto record = [](std::size_t) { FAIL("unexpected callback"); };
    CHECK_FALSE(graph->execute(cmd, std::array{kColor}, record).has_value());
    CHECK_FALSE(graph->execute(cmd, std::array{kColor, kColor}, record).has_value());
    CHECK_FALSE(graph->execute(cmd, std::array{kColor, rhi::TextureHandle{}}, record).has_value());
    CHECK(cmd.transitions.empty());
}
