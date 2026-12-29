#include "archetype.hh"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <mutex>
#include <new>

#include "gengine/core/assert.hh"
#include "gengine/core/log.hh"

namespace ge::scene::detail {
    namespace {
        // Fixed storage: references handed out by component_info() can never move.
        struct ComponentRegistry {
            std::mutex mutex;
            std::array<ComponentInfo, kMaxComponentTypes> infos{};
            std::array<TypeKey, kMaxComponentTypes> keys;
            u32 count = 0;
        };

        ComponentRegistry& component_registry() {
            static ComponentRegistry registry;
            return registry;
        }
    }  // namespace

    u32 register_component(const TypeKey& key, const ComponentInfo& info) {
        auto& registry = component_registry();
        const std::scoped_lock lock{registry.mutex};
        for (u32 id = 0; id < registry.count; ++id) {
            if (registry.keys[id] == key) {
                GE_ASSERT(registry.infos[id].size == info.size);  // the libraries disagree about the type
                return id;
            }
        }
        if (registry.count == kMaxComponentTypes) {
            // Checked in every build type: the ComponentMask cannot represent another type.
            Log::error("scene: more than {} component types registered", kMaxComponentTypes);
            std::abort();
        }
        registry.keys[registry.count] = key;
        registry.infos[registry.count] = info;
        return registry.count++;
    }

    const ComponentInfo& component_info(u32 id) {
        auto& registry = component_registry();
        const std::scoped_lock lock{registry.mutex};
        GE_ASSERT(id < registry.count);
        return registry.infos[id];
    }

    Column::Column(u32 id) : id_(id), info_(&component_info(id)) {}

    Column::~Column() {
        for (u32 row = 0; row < size_; ++row) {
            info_->destroy(data_ + static_cast<std::size_t>(row) *
                                       info_->size);  // not at(): keep the destructor free of asserts
        }
        ::operator delete(data_, std::align_val_t{info_->align});
    }

    Column::Column(Column&& other) noexcept
        : id_(other.id_), info_(other.info_), data_(other.data_), size_(other.size_), capacity_(other.capacity_) {
        other.data_ = nullptr;
        other.size_ = 0;
        other.capacity_ = 0;
    }

    void* Column::at(u32 row) const {
        GE_ASSERT(row < size_);
        return data_ + static_cast<std::size_t>(row) * info_->size;
    }

    void* Column::push_uninitialized() {
        if (size_ == capacity_) {
            grow();
        }
        return data_ + static_cast<std::size_t>(size_++) * info_->size;
    }

    void Column::swap_remove(u32 row) {
        GE_ASSERT(row < size_);
        const u32 last = size_ - 1;
        info_->destroy(at(row));
        if (row != last) {
            info_->move_construct(at(row), at(last));
            info_->destroy(at(last));
        }
        --size_;
    }

    void Column::grow() {
        const u32 new_capacity = std::max<u32>(8, capacity_ * 2);
        auto* fresh = static_cast<std::byte*>(
            ::operator new(static_cast<std::size_t>(new_capacity) * info_->size, std::align_val_t{info_->align}));
        for (u32 row = 0; row < size_; ++row) {
            void* src = at(row);
            info_->move_construct(fresh + static_cast<std::size_t>(row) * info_->size, src);
            info_->destroy(src);
        }
        ::operator delete(data_, std::align_val_t{info_->align});
        data_ = fresh;
        capacity_ = new_capacity;
    }

    Archetype::Archetype(const ComponentMask& mask) : mask_(mask) {
        for (u32 id = 0; id < kMaxComponentTypes; ++id) {
            if (mask.test(id)) {
                columns_.emplace_back(id);
            }
        }
    }

    Column* Archetype::column(u32 id) {
        if (id >= kMaxComponentTypes || !mask_.test(id)) {
            return nullptr;
        }
        const auto it = std::ranges::lower_bound(columns_, id, {}, &Column::id);
        return &*it;
    }
}  // namespace ge::scene::detail
