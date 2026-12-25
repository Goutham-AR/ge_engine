#pragma once

#include <cstddef>
#include <vector>

#include "gengine/scene/world.hh"

namespace ge::scene::detail {
    // Type-erased, growable array of one component type. Elements are relocated with the type's
    // move constructor (never memcpy), so non-trivial components such as std::string are safe.
    class Column {
    public:
        explicit Column(u32 id);
        ~Column();
        Column(const Column&) = delete;
        Column& operator=(const Column&) = delete;
        Column(Column&& other) noexcept;
        Column& operator=(Column&&) = delete;

        [[nodiscard]] u32 id() const { return id_; }
        [[nodiscard]] void* data() const { return data_; }
        [[nodiscard]] void* at(u32 row) const;
        // Grows if needed and returns the uninitialised slot at the end; the caller constructs into it.
        void* push_uninitialized();
        // Destroys the element at row and fills the hole with the last element.
        void swap_remove(u32 row);

    private:
        void grow();

        u32 id_;
        const ComponentInfo* info_;
        std::byte* data_ = nullptr;
        u32 size_ = 0;
        u32 capacity_ = 0;
    };

    class Archetype {
    public:
        explicit Archetype(const ComponentMask& mask);

        [[nodiscard]] const ComponentMask& mask() const { return mask_; }
        // Null if this archetype does not hold the component.
        [[nodiscard]] Column* column(u32 id);
        [[nodiscard]] std::vector<Column>& columns() { return columns_; }
        [[nodiscard]] std::vector<Entity>& entities() { return entities_; }
        [[nodiscard]] u32 count() const { return static_cast<u32>(entities_.size()); }

    private:
        ComponentMask mask_;
        std::vector<Column> columns_;  // sorted by component id
        std::vector<Entity> entities_;
    };
}  // namespace ge::scene::detail
