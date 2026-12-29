#pragma once

#include <string>
#include <typeinfo>

namespace ge {
    // Identifies a C++ type across shared libraries. An engine program and a game module each get their own copy of
    // every template, so the address of a static alone would make one type look like two.
    struct TypeKey {
        std::string name;           // the mangled name: equal in every library built with the same compiler
        const void* tag = nullptr;  // unique per type within one library

        // By name, except for types in an unnamed namespace or a function: two files may both define one of those with
        // the same name, so they match by tag only. Such a type cannot be shared between libraries.
        friend bool operator==(const TypeKey& a, const TypeKey& b) { return a.equals(b); }

    private:
        [[nodiscard]] bool equals(const TypeKey& other) const;
    };

    template <typename T>
    const TypeKey& type_key() {
        static const char tag = 0;
        static const TypeKey key{typeid(T).name(), &tag};
        return key;
    }
}  // namespace ge
