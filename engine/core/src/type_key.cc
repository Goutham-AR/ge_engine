#include "gengine/core/type_key.hh"

namespace ge {
    namespace {
        // Itanium name mangling: a function's local type starts with Z, an unnamed namespace is called _GLOBAL__N_1.
        bool is_shareable(const std::string& name) { return !name.starts_with('Z') && !name.contains("_GLOBAL__N_"); }
    }  // namespace

    bool TypeKey::equals(const TypeKey& other) const {
        return tag == other.tag || (name == other.name && is_shareable(name));
    }
}  // namespace ge
