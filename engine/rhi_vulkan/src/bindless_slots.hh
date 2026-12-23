#pragma once

// Private to rhi_vulkan: hands out indices into one binding of the global bindless descriptor set.

#include <optional>
#include <vector>

#include "gengine/core/types.hh"

namespace ge::rhi::vulkan {
    class BindlessSlots {
    public:
        BindlessSlots() = default;
        explicit BindlessSlots(u32 capacity) : capacity_(capacity) {}

        // nullopt when every slot is in use.
        [[nodiscard]] std::optional<u32> allocate() {
            if (!free_.empty()) {
                const u32 slot = free_.back();
                free_.pop_back();
                return slot;
            }
            if (next_ < capacity_) {
                return next_++;
            }
            return std::nullopt;
        }

        // Only call once the GPU can no longer read the slot (i.e. from a deferred deletion).
        void release(u32 slot) { free_.push_back(slot); }

    private:
        u32 capacity_ = 0;
        u32 next_ = 0;
        std::vector<u32> free_;
    };
}  // namespace ge::rhi::vulkan
