#include "gengine/scene/world.hh"

#include "archetype.hh"
#include "gengine/core/assert.hh"

namespace ge::scene {
    using detail::Archetype;

    World::World() { find_or_create_archetype(ComponentMask{}); }  // archetype 0: no components
    World::~World() = default;
    World::World(World&&) noexcept = default;
    World& World::operator=(World&&) noexcept = default;

    Entity World::create() {
        GE_ASSERT(!iterating());
        u32 index = 0;
        if (!free_.empty()) {
            index = free_.back();
            free_.pop_back();
        } else {
            index = static_cast<u32>(records_.size());
            records_.emplace_back();
        }
        Record& rec = records_[index];
        const Entity entity{.index = index, .generation = rec.generation};
        Archetype& empty = *archetypes_[0];
        rec.alive = true;
        rec.archetype = 0;
        rec.row = empty.count();
        empty.entities().push_back(entity);
        ++live_count_;
        return entity;
    }

    bool World::destroy(Entity entity) {
        GE_ASSERT(!iterating());
        if (record(entity) == nullptr) {
            return false;
        }
        Record& rec = records_[entity.index];
        remove_row(rec.archetype, rec.row);
        rec.alive = false;
        rec.generation = rec.generation == ~0U ? 1 : rec.generation + 1;
        free_.push_back(entity.index);
        --live_count_;
        return true;
    }

    bool World::alive(Entity entity) const { return record(entity) != nullptr; }

    const World::Record* World::record(Entity entity) const {
        if (!entity.valid() || entity.index >= records_.size()) {
            return nullptr;
        }
        const Record& rec = records_[entity.index];
        return rec.alive && rec.generation == entity.generation ? &rec : nullptr;
    }

    void* World::get_raw(Entity entity, u32 id) const {
        const Record* rec = record(entity);
        if (rec == nullptr) {
            return nullptr;
        }
        detail::Column* column = archetypes_[rec->archetype]->column(id);
        return column == nullptr ? nullptr : column->at(rec->row);
    }

    void* World::add_raw(Entity entity, u32 id, void* value) {
        GE_ASSERT(!iterating());
        const Record* rec = record(entity);
        if (rec == nullptr) {
            return nullptr;
        }
        ComponentMask mask = archetypes_[rec->archetype]->mask();
        mask.set(id);
        const u32 to = find_or_create_archetype(mask);
        move_entity(entity, to, id, value);
        return get_raw(entity, id);
    }

    bool World::remove_raw(Entity entity, u32 id) {
        GE_ASSERT(!iterating());
        const Record* rec = record(entity);
        if (rec == nullptr || !archetypes_[rec->archetype]->mask().test(id)) {
            return false;
        }
        ComponentMask mask = archetypes_[rec->archetype]->mask();
        mask.reset(id);
        move_entity(entity, find_or_create_archetype(mask), kMaxComponentTypes, nullptr);
        return true;
    }

    u32 World::find_or_create_archetype(const ComponentMask& mask) {
        const u64 key = mask.to_ullong();
        if (const auto it = archetype_by_mask_.find(key); it != archetype_by_mask_.end()) {
            return it->second;
        }
        const auto index = static_cast<u32>(archetypes_.size());
        archetypes_.push_back(std::make_unique<Archetype>(mask));
        archetype_by_mask_.emplace(key, index);
        return index;
    }

    void World::move_entity(Entity entity, u32 to_archetype, u32 added_id, void* added_value) {
        Record& rec = records_[entity.index];
        Archetype& from = *archetypes_[rec.archetype];
        Archetype& to = *archetypes_[to_archetype];
        const u32 from_row = rec.row;
        for (detail::Column& column : to.columns()) {
            const detail::ComponentInfo& info = detail::component_info(column.id());
            void* slot = column.push_uninitialized();
            if (column.id() == added_id) {
                info.move_construct(slot, added_value);
            } else {
                detail::Column* source = from.column(column.id());
                GE_ASSERT(source != nullptr);  // the destination only adds added_id
                info.move_construct(slot, source->at(from_row));
            }
        }
        const u32 to_row = to.count();
        to.entities().push_back(entity);
        remove_row(rec.archetype, from_row);  // destroys the moved-from originals
        rec.archetype = to_archetype;
        rec.row = to_row;
    }

    void World::remove_row(u32 archetype, u32 row) {
        Archetype& arch = *archetypes_[archetype];
        for (detail::Column& column : arch.columns()) {
            column.swap_remove(row);
        }
        auto& entities = arch.entities();
        const u32 last = static_cast<u32>(entities.size() - 1);
        if (row != last) {
            entities[row] = entities[last];
            records_[entities[row].index].row = row;  // the former last row now lives at row
        }
        entities.pop_back();
    }

    void World::for_each_archetype_raw(std::span<const u32> ids, void* context,
                                       void (*visit)(void*, const detail::ArchetypeView&)) const {
        ComponentMask required;
        for (const u32 id : ids) {
            required.set(id);
        }
        std::vector<void*> columns(ids.size());
        for (const auto& arch : archetypes_) {
            if ((arch->mask() & required) != required || arch->count() == 0) {
                continue;
            }
            for (std::size_t i = 0; i < ids.size(); ++i) {
                columns[i] = arch->column(ids[i])->data();
            }
            visit(context, detail::ArchetypeView{
                               .entities = arch->entities().data(), .count = arch->count(), .columns = columns.data()});
        }
    }
}  // namespace ge::scene
