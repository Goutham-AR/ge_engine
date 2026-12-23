#include <doctest/doctest.h>

#include "gengine/rhi/handle_pool.hh"

namespace {
    struct TestTag {};
    using TestPool = ge::rhi::HandlePool<int, TestTag>;
}  // namespace

TEST_CASE("insert then get returns the value") {
    TestPool pool;
    auto h = pool.insert(42);
    REQUIRE(pool.get(h) != nullptr);
    CHECK(*pool.get(h) == 42);
    CHECK(pool.size() == 1);
}

TEST_CASE("removed handle is stale; slot reuse bumps generation") {
    TestPool pool;
    auto a = pool.insert(1);
    CHECK(pool.remove(a) == 1);
    auto b = pool.insert(2);
    CHECK(b.index == a.index);
    CHECK(b.generation == a.generation + 1);
    CHECK(pool.get(a) == nullptr);
    REQUIRE(pool.get(b) != nullptr);
    CHECK(*pool.get(b) == 2);
    CHECK_FALSE(pool.remove(a).has_value());
    CHECK(pool.size() == 1);
}

TEST_CASE("default handle is invalid") {
    TestPool pool;
    pool.insert(7);
    const ge::rhi::Handle<TestTag> none;
    CHECK_FALSE(none.valid());
    CHECK(pool.get(none) == nullptr);
}

TEST_CASE("out-of-range handle is rejected") {
    TestPool pool;
    CHECK(pool.get(ge::rhi::Handle<TestTag>{.index = 99, .generation = 1}) == nullptr);
}

TEST_CASE("const lookup sees live values and rejects stale handles") {
    TestPool pool;
    auto a = pool.insert(3);
    const TestPool& view = pool;
    REQUIRE(view.get(a) != nullptr);
    CHECK(*view.get(a) == 3);
    pool.remove(a);
    CHECK(view.get(a) == nullptr);
}

TEST_CASE("drain visits every live value and empties the pool") {
    TestPool pool;
    auto a = pool.insert(1);
    auto b = pool.insert(2);
    pool.insert(3);
    pool.remove(b);
    int sum = 0;
    pool.drain([&](int&& value) { sum += value; });
    CHECK(sum == 4);
    CHECK(pool.size() == 0);
    CHECK(pool.get(a) == nullptr);
}
