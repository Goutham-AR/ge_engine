#include <doctest/doctest.h>

#include <optional>

#include "../src/bindless_slots.hh"

TEST_CASE("bindless slots are unique until released, then reused") {
    using Slot = std::optional<ge::u32>;
    ge::rhi::vulkan::BindlessSlots slots(2);
    CHECK(slots.allocate() == Slot{0});
    CHECK(slots.allocate() == Slot{1});
    CHECK(slots.allocate() == std::nullopt);  // capacity reached
    slots.release(0);
    CHECK(slots.allocate() == Slot{0});  // released slot is reused
    CHECK(slots.allocate() == std::nullopt);
}
