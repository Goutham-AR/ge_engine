#include <doctest/doctest.h>

#include "gengine/core/assert.hh"
#include "gengine/core/types.hh"

TEST_CASE("GE_ASSERT with a true condition does nothing") {
    GE_ASSERT(1 + 1 == 2);
    GE_ASSERT(1 + 1 == 2, "arithmetic still works: {}", 2);
    CHECK(true);  // reaching this line means no abort happened
}

TEST_CASE("fixed-width type aliases have the expected sizes") {
    static_assert(sizeof(ge::i8) == 1 && sizeof(ge::u8) == 1);
    static_assert(sizeof(ge::i16) == 2 && sizeof(ge::u16) == 2);
    static_assert(sizeof(ge::i32) == 4 && sizeof(ge::u32) == 4);
    static_assert(sizeof(ge::i64) == 8 && sizeof(ge::u64) == 8);
    static_assert(sizeof(ge::f32) == 4 && sizeof(ge::f64) == 8);
    CHECK(true);
}
