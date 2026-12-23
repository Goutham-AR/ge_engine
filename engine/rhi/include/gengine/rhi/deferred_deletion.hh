#pragma once

#include <functional>
#include <vector>

#include "gengine/core/types.hh"

namespace ge::rhi {
    // Holds GPU-resource destructors until the GPU has finished the frame that last used the resource.
    class DeferredDeletionQueue {
    public:
        // `frame` is the frame index during which the resource was last usable.
        void push(u64 frame, std::function<void()> destroy);

        // Runs (in push order) and drops every entry whose frame <= completed_frame.
        void collect(u64 completed_frame);

        // Runs everything; used at device shutdown after wait_idle().
        void flush();

        [[nodiscard]] u64 size() const { return entries_.size(); }

    private:
        struct Entry {
            u64 frame;
            std::function<void()> destroy;
        };
        std::vector<Entry> entries_;
    };
}  // namespace ge::rhi
