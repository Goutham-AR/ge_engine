#include "gengine/core/reflect.hh"

#include <algorithm>

#include "gengine/core/assert.hh"

namespace ge {
    namespace {
        struct Entry {
            const void* key = nullptr;
            std::unique_ptr<TypeInfo> info;
        };

        // Function-local static: safe to use from other translation units' static initialisers.
        std::vector<Entry>& registry() {
            static std::vector<Entry> entries;
            return entries;
        }
    }  // namespace

    const FieldInfo* TypeInfo::find_field(std::string_view field_name) const {
        const auto it = std::ranges::find(fields, field_name, &FieldInfo::name);
        return it == fields.end() ? nullptr : &*it;
    }

    namespace detail {
        TypeInfo* register_type(const void* key, std::string_view name, std::size_t size) {
            auto& entries = registry();
            const auto it = std::ranges::find(entries, key, &Entry::key);
            if (it != entries.end()) {
                GE_ASSERT(it->info->name == name);  // one type, one name
                return it->info.get();
            }
            GE_ASSERT(find_type(name) == nullptr);  // two types must not share a name
            auto info = std::make_unique<TypeInfo>();
            info->name = std::string{name};
            info->size = size;
            TypeInfo* raw = info.get();
            entries.push_back(Entry{.key = key, .info = std::move(info)});
            return raw;
        }

        const TypeInfo* lookup_type(const void* key) {
            const auto& entries = registry();
            const auto it = std::ranges::find(entries, key, &Entry::key);
            return it == entries.end() ? nullptr : it->info.get();
        }

        void add_field(TypeInfo& type, std::string_view name, FieldKind kind, std::size_t offset,
                       std::string_view hint) {
            if (type.find_field(name) != nullptr) {
                return;
            }
            type.fields.push_back(
                FieldInfo{.name = std::string{name}, .kind = kind, .offset = offset, .hint = std::string{hint}});
        }
    }  // namespace detail

    const TypeInfo* find_type(std::string_view name) {
        const auto& entries = registry();
        const auto it = std::ranges::find_if(entries, [&](const Entry& e) { return e.info->name == name; });
        return it == entries.end() ? nullptr : it->info.get();
    }
}  // namespace ge
