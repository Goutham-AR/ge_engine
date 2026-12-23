#pragma once

#include "gengine/core/types.hh"

namespace ge::rhi {
    // A generational reference to a device-owned resource. Generation 0 means "no resource"; a handle whose
    // generation no longer matches its slot is stale (the resource was destroyed and the slot reused).
    template <typename Tag>
    struct Handle {
        u32 index = 0;
        u32 generation = 0;

        [[nodiscard]] constexpr bool valid() const { return generation != 0; }
        friend constexpr bool operator==(Handle, Handle) = default;
    };

    using BufferHandle = Handle<struct BufferTag>;
    using TextureHandle = Handle<struct TextureTag>;
    using SamplerHandle = Handle<struct SamplerTag>;
    using PipelineHandle = Handle<struct PipelineTag>;
}  // namespace ge::rhi
