#include <doctest/doctest.h>

#include <type_traits>

#include "gengine/rhi/device.hh"

// The interfaces have no implementation in this module; these checks keep the headers compiling (and tidy-clean)
// and pin the contract backends rely on.
static_assert(std::is_abstract_v<ge::rhi::Device>);
static_assert(std::is_abstract_v<ge::rhi::CommandList>);
static_assert(!std::is_copy_constructible_v<ge::rhi::Device>);

TEST_CASE("usage flags combine and test") {
    using ge::rhi::BufferUsage;
    const auto usage = BufferUsage::Storage | BufferUsage::TransferDst;
    CHECK(ge::rhi::has_flag(usage, BufferUsage::Storage));
    CHECK(ge::rhi::has_flag(usage, BufferUsage::TransferDst));
    CHECK_FALSE(ge::rhi::has_flag(usage, BufferUsage::Index));
}

TEST_CASE("pipeline defaults follow reverse-Z") {
    const ge::rhi::PipelineDesc desc;
    CHECK(desc.depth_compare == ge::rhi::CompareOp::Greater);
    CHECK(ge::rhi::DepthAttachment{}.clear == 0.0f);
}
