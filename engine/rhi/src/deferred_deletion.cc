#include "gengine/rhi/deferred_deletion.hh"

#include <utility>

namespace ge::rhi {
    void DeferredDeletionQueue::push(u64 frame, std::function<void()> destroy) {
        entries_.push_back(Entry{.frame = frame, .destroy = std::move(destroy)});
    }

    void DeferredDeletionQueue::collect(u64 completed_frame) {
        std::vector<Entry> kept;
        for (Entry& entry : entries_) {
            if (entry.frame <= completed_frame) {
                entry.destroy();
            } else {
                kept.push_back(std::move(entry));
            }
        }
        entries_ = std::move(kept);
    }

    void DeferredDeletionQueue::flush() {
        for (Entry& entry : entries_) {
            entry.destroy();
        }
        entries_.clear();
    }
}  // namespace ge::rhi
