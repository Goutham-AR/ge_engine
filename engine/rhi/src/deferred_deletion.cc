#include "gengine/rhi/deferred_deletion.hh"

#include <utility>

namespace ge::rhi {
    void DeferredDeletionQueue::push(u64 frame, std::function<void()> destroy) {
        entries_.push_back(Entry{.frame = frame, .destroy = std::move(destroy)});
    }

    // Callbacks may push new entries (e.g. a parent releasing a child). The pending list is taken out of the
    // queue before any callback runs, so pushes land in an untouched entries_ and nothing is invalidated or lost.
    void DeferredDeletionQueue::collect(u64 completed_frame) {
        if (entries_.empty()) {
            return;
        }
        std::vector<Entry> pending = std::exchange(entries_, {});
        std::vector<Entry> kept;
        for (Entry& entry : pending) {
            if (entry.frame <= completed_frame) {
                entry.destroy();
            } else {
                kept.push_back(std::move(entry));
            }
        }
        // Surviving older entries go before anything the callbacks pushed, preserving push order.
        for (Entry& entry : entries_) {
            kept.push_back(std::move(entry));
        }
        entries_ = std::move(kept);
    }

    void DeferredDeletionQueue::flush() {
        while (!entries_.empty()) {
            std::vector<Entry> pending = std::exchange(entries_, {});
            for (Entry& entry : pending) {
                entry.destroy();
            }
        }
    }
}  // namespace ge::rhi
