#include <doctest/doctest.h>

#include <vector>

#include "gengine/rhi/deferred_deletion.hh"

TEST_CASE("deferred deletion waits for the frame") {
    ge::rhi::DeferredDeletionQueue queue;
    bool destroyed = false;
    queue.push(5, [&] { destroyed = true; });

    queue.collect(4);
    CHECK_FALSE(destroyed);
    CHECK(queue.size() == 1);

    queue.collect(5);
    CHECK(destroyed);
    CHECK(queue.size() == 0);
}

TEST_CASE("collect runs entries in push order") {
    ge::rhi::DeferredDeletionQueue queue;
    std::vector<int> order;
    queue.push(1, [&] { order.push_back(1); });
    queue.push(1, [&] { order.push_back(2); });
    queue.push(2, [&] { order.push_back(3); });
    queue.collect(2);
    CHECK(order == std::vector<int>{1, 2, 3});
}

TEST_CASE("collect keeps entries from later frames") {
    ge::rhi::DeferredDeletionQueue queue;
    int runs = 0;
    queue.push(3, [&] { ++runs; });
    queue.push(1, [&] { ++runs; });
    queue.collect(2);
    CHECK(runs == 1);
    CHECK(queue.size() == 1);
}

TEST_CASE("flush runs everything") {
    ge::rhi::DeferredDeletionQueue queue;
    int runs = 0;
    queue.push(100, [&] { ++runs; });
    queue.push(200, [&] { ++runs; });
    queue.flush();
    CHECK(runs == 2);
    CHECK(queue.size() == 0);
}

TEST_CASE("an entry pushed by a callback during collect is kept, not lost") {
    ge::rhi::DeferredDeletionQueue queue;
    bool child_destroyed = false;
    // A destroy callback that releases a dependent resource by queueing it (plausible for parent/child objects).
    queue.push(1, [&] { queue.push(2, [&] { child_destroyed = true; }); });
    queue.collect(1);
    CHECK_FALSE(child_destroyed);
    CHECK(queue.size() == 1);
    queue.collect(2);
    CHECK(child_destroyed);
    CHECK(queue.size() == 0);
}

TEST_CASE("flush also runs entries pushed by its callbacks") {
    ge::rhi::DeferredDeletionQueue queue;
    bool child_destroyed = false;
    queue.push(1, [&] { queue.push(5, [&] { child_destroyed = true; }); });
    queue.flush();
    CHECK(child_destroyed);
    CHECK(queue.size() == 0);
}

TEST_CASE("collect preserves push order across different frames") {
    ge::rhi::DeferredDeletionQueue queue;
    std::vector<int> order;
    queue.push(2, [&] { order.push_back(2); });
    queue.push(1, [&] { order.push_back(1); });
    queue.collect(2);
    CHECK(order == std::vector<int>{2, 1});
}
