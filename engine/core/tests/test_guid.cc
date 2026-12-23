#include <doctest/doctest.h>

#include <unordered_set>

#include "gengine/core/guid.hh"

using namespace ge;

TEST_CASE("guid round-trips through its string form") {
    const Guid g = Guid::generate();
    CHECK(parse_guid(to_string(g)) == g);
    CHECK(to_string(Guid{0x0123456789abcdef, 0xfedcba9876543210}) == "0123456789abcdeffedcba9876543210");
}

TEST_CASE("parse_guid rejects bad input") {
    CHECK_FALSE(parse_guid("0123456789abcdeffedcba987654321").has_value());    // 31 characters
    CHECK_FALSE(parse_guid("0123456789abcdeffedcba98765432100").has_value());  // 33 characters
    CHECK_FALSE(parse_guid("0123456789ABCDEFfedcba9876543210").has_value());   // uppercase
    CHECK_FALSE(parse_guid("0123456789abcdegfedcba9876543210").has_value());   // 'g'
    CHECK_FALSE(parse_guid("").has_value());
}

TEST_CASE("generated guids are valid and distinct") {
    std::unordered_set<Guid> seen;
    for (int i = 0; i < 1000; ++i) {
        const Guid g = Guid::generate();
        CHECK(g.valid());
        seen.insert(g);
    }
    CHECK(seen.size() == 1000);
    CHECK_FALSE(Guid{}.valid());
}

TEST_CASE("derive_guid is deterministic and distinguishes kind and index") {
    const Guid parent{0x1111, 0x2222};
    CHECK(derive_guid(parent, "mesh", 0) == derive_guid(parent, "mesh", 0));
    CHECK(derive_guid(parent, "mesh", 0) != derive_guid(parent, "mesh", 1));
    CHECK(derive_guid(parent, "mesh", 0) != derive_guid(parent, "image", 0));
    CHECK(derive_guid(parent, "mesh", 0) != derive_guid(Guid{0x1111, 0x2223}, "mesh", 0));
    CHECK(derive_guid(parent, "mesh", 0).valid());
}

TEST_CASE("derive_guid output is pinned") {
    // Cooked asset GUIDs depend on this hash; changing it re-keys every sub-asset. Update only deliberately.
    CHECK(to_string(derive_guid(Guid{0x1111, 0x2222}, "mesh", 0)) == "735e98fcc78e915a252b783de38b9e97");
}
