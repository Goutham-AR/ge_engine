#pragma once

#include <cstddef>
#include <span>

#include "gengine/core/types.hh"
#include "gengine/rhi/types.hh"

namespace ge::rhi {
    inline constexpr u32 kMaxPushConstantBytes = 128;

    // Records GPU work for one frame (or one immediate submission). Backends implement it.
    class CommandList {
    public:
        CommandList() = default;
        virtual ~CommandList() = default;
        CommandList(const CommandList&) = delete;
        CommandList& operator=(const CommandList&) = delete;
        CommandList(CommandList&&) = delete;
        CommandList& operator=(CommandList&&) = delete;

        // Whole-texture transition outside a rendering scope. Undefined discards the old contents.
        virtual void texture_barrier(TextureHandle texture, TextureState from, TextureState to) = 0;

        // Copies `size` bytes from the start of src to the start of dst (TransferSrc / TransferDst usage). The copy is
        // ordered before every command recorded after it, so no explicit buffer barrier is needed.
        virtual void copy_buffer(BufferHandle src, BufferHandle dst, u64 size) = 0;
        // Copies mip 0 of a texture (which must be in TransferSrc and have TextureUsage::TransferSrc) into a buffer,
        // tightly packed rows. Like copy_buffer it orders itself before everything recorded after it.
        virtual void copy_texture_to_buffer(TextureHandle src, BufferHandle dst) = 0;

        virtual void begin_rendering(const RenderingDesc& desc) = 0;
        virtual void end_rendering() = 0;

        // Limits drawing to `rect` until the next set_scissor or begin_rendering, which resets it to the full render
        // area. Call it between begin_rendering and end_rendering; x and y must not be negative.
        virtual void set_scissor(const Rect& rect) = 0;

        virtual void bind_pipeline(PipelineHandle pipeline) = 0;
        // At most kMaxPushConstantBytes, visible to all shader stages.
        virtual void push_constants(std::span<const std::byte> data) = 0;
        virtual void bind_index_buffer(BufferHandle buffer, IndexType type) = 0;

        virtual void draw(u32 vertex_count, u32 instance_count = 1, u32 first_vertex = 0) = 0;
        virtual void draw_indexed(u32 index_count, u32 first_index = 0, i32 vertex_offset = 0) = 0;
    };
}  // namespace ge::rhi
