#pragma once

#include <optional>
#include <utility>
#include <vector>

#include "gengine/core/types.hh"
#include "gengine/rhi/handle.hh"

namespace ge::rhi {
    // Dense slot storage addressed by generational handles. Removing a value bumps its slot's generation, so
    // every handle issued for the old value becomes stale and get() returns nullptr instead of the new value.
    template <typename T, typename Tag>
    class HandlePool {
    public:
        using HandleType = Handle<Tag>;

        HandleType insert(T value) {
            if (!free_.empty()) {
                const u32 index = free_.back();
                free_.pop_back();
                Slot& slot = slots_[index];
                slot.value = std::move(value);
                ++live_;
                return HandleType{.index = index, .generation = slot.generation};
            }
            slots_.push_back(Slot{.value = std::move(value), .generation = 1});
            ++live_;
            return HandleType{.index = static_cast<u32>(slots_.size() - 1), .generation = 1};
        }

        // Removes every live value, passing each to fn as an rvalue (used to release leftovers at shutdown).
        template <typename Fn>
        void drain(Fn&& fn) {
            for (u32 index = 0; index < static_cast<u32>(slots_.size()); ++index) {
                if (slots_[index].value.has_value()) {
                    auto value = remove(HandleType{.index = index, .generation = slots_[index].generation});
                    if (value.has_value()) {
                        fn(*std::move(value));
                    }
                }
            }
        }

        [[nodiscard]] T* get(HandleType handle) {
            Slot* slot = find(handle);
            return (slot != nullptr && slot->value.has_value()) ? &slot->value.value() : nullptr;
        }

        [[nodiscard]] const T* get(HandleType handle) const {
            const Slot* slot = find_slot(slots_, handle);
            return (slot != nullptr && slot->value.has_value()) ? &slot->value.value() : nullptr;
        }

        // Returns the removed value, or nullopt if the handle was invalid or stale.
        std::optional<T> remove(HandleType handle) {
            Slot* slot = find(handle);
            if (slot == nullptr) {
                return std::nullopt;
            }
            std::optional<T> out = std::move(slot->value);
            slot->value.reset();
            // Generation 0 means "invalid handle", so the counter skips it on wrap-around.
            if (++slot->generation == 0) {
                slot->generation = 1;
            }
            free_.push_back(handle.index);
            --live_;
            return out;
        }

        [[nodiscard]] u32 size() const { return live_; }

    private:
        struct Slot {
            std::optional<T> value;
            u32 generation = 1;
        };

        Slot* find(HandleType handle) { return find_slot(slots_, handle); }

        // Shared by the const and non-const lookups; Slots is std::vector<Slot> with or without const.
        template <typename Slots>
        static auto find_slot(Slots& slots, HandleType handle) -> decltype(&slots[0]) {
            if (!handle.valid() || handle.index >= slots.size()) {
                return nullptr;
            }
            auto& slot = slots[handle.index];
            return (slot.generation == handle.generation && slot.value.has_value()) ? &slot : nullptr;
        }

        std::vector<Slot> slots_;
        std::vector<u32> free_;
        u32 live_ = 0;
    };
}  // namespace ge::rhi
