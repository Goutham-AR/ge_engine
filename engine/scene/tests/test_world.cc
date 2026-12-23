#include <doctest/doctest.h>

#include <string>
#include <vector>

#include "gengine/scene/world.hh"

using namespace ge;
using namespace ge::scene;

namespace {
    struct Position {
        f32 x = 0.0f;
        f32 y = 0.0f;
    };
    struct Velocity {
        f32 dx = 0.0f;
    };
    struct A {
        u32 value = 0;
    };
    struct B {
        u32 value = 0;
    };
    struct Label {
        std::string text;
    };
}  // namespace

TEST_CASE("created entities are alive and distinct") {
    World world;
    const Entity a = world.create();
    const Entity b = world.create();
    CHECK(a.valid());
    CHECK(b.valid());
    CHECK(a != b);
    CHECK(world.alive(a));
    CHECK(world.alive(b));
    CHECK(world.size() == 2);
    CHECK_FALSE(world.alive(Entity{}));
}

TEST_CASE("destroyed entity is stale and its slot is reused with a new generation") {
    World world;
    const Entity a = world.create();
    world.add<Position>(a, 1.0f, 2.0f);
    CHECK(world.destroy(a));
    CHECK_FALSE(world.alive(a));
    CHECK(world.get<Position>(a) == nullptr);
    CHECK_FALSE(world.has<Position>(a));
    CHECK_FALSE(world.destroy(a));
    CHECK(world.add<Velocity>(a) == nullptr);
    CHECK_FALSE(world.remove<Position>(a));
    CHECK(world.size() == 0);

    const Entity b = world.create();
    CHECK(b.index == a.index);
    CHECK(b.generation == a.generation + 1);
    CHECK_FALSE(world.has<Position>(b));
}

TEST_CASE("add, get, has and remove a component") {
    World world;
    const Entity e = world.create();
    CHECK_FALSE(world.has<Position>(e));
    auto* p = world.add<Position>(e, 3.0f, 4.0f);
    REQUIRE(p != nullptr);
    CHECK(world.has<Position>(e));
    CHECK(world.get<Position>(e)->x == 3.0f);
    CHECK(world.get<Position>(e)->y == 4.0f);

    world.add<Position>(e, 5.0f, 6.0f);  // replaces
    CHECK(world.get<Position>(e)->x == 5.0f);

    CHECK(world.remove<Position>(e));
    CHECK_FALSE(world.has<Position>(e));
    CHECK(world.get<Position>(e) == nullptr);
    CHECK_FALSE(world.remove<Position>(e));
    CHECK(world.alive(e));
}

TEST_CASE("adding a second component keeps the first component's value") {
    World world;
    const Entity e = world.create();
    const Entity other = world.create();
    world.add<Position>(other, 9.0f, 9.0f);
    world.add<Position>(e, 1.0f, 2.0f);
    world.add<Velocity>(e, 7.0f);
    REQUIRE(world.get<Position>(e) != nullptr);
    CHECK(world.get<Position>(e)->x == 1.0f);
    CHECK(world.get<Position>(e)->y == 2.0f);
    CHECK(world.get<Velocity>(e)->dx == 7.0f);
    // The entity left behind in the old archetype is untouched.
    CHECK(world.get<Position>(other)->x == 9.0f);
    world.remove<Velocity>(e);
    CHECK(world.get<Position>(e)->y == 2.0f);
}

TEST_CASE("each visits exactly the entities with all requested components") {
    World world;
    const Entity only_a = world.create();
    world.add<A>(only_a, 1u);
    const Entity both = world.create();
    world.add<A>(both, 2u);
    world.add<B>(both, 20u);
    const Entity only_b = world.create();
    world.add<B>(only_b, 30u);

    std::vector<Entity> visited;
    world.each<A, B>([&](Entity e, A& a, B& b) {
        visited.push_back(e);
        CHECK(a.value == 2u);
        CHECK(b.value == 20u);
        b.value = 21u;
    });
    REQUIRE(visited.size() == 1);
    CHECK(visited[0] == both);
    CHECK(world.get<B>(both)->value == 21u);

    u32 sum = 0;
    world.each<A>([&](Entity, A& a) { sum += a.value; });
    CHECK(sum == 3u);

    const World& view = world;
    u32 count = 0;
    view.each<B>([&](Entity, const B&) { ++count; });
    CHECK(count == 2u);
}

TEST_CASE("components with non-trivial members survive archetype moves and removal") {
    World world;
    std::vector<Entity> entities;
    for (int i = 0; i < 40; ++i) {  // enough rows to force column growth
        const Entity e = world.create();
        world.add<Label>(e, std::string(32, static_cast<char>('a' + i % 26)) + std::to_string(i));
        entities.push_back(e);
    }
    world.add<A>(entities[5], 5u);  // moves entity 5 to {Label, A}
    CHECK(world.get<Label>(entities[5])->text == std::string(32, 'f') + "5");
    world.destroy(entities[0]);  // swap-remove in the {Label} archetype
    world.destroy(entities[17]);
    for (int i = 1; i < 40; ++i) {
        if (i == 17) {
            continue;
        }
        REQUIRE(world.get<Label>(entities[static_cast<std::size_t>(i)]) != nullptr);
        CHECK(world.get<Label>(entities[static_cast<std::size_t>(i)])->text ==
              std::string(32, static_cast<char>('a' + i % 26)) + std::to_string(i));
    }
    world.remove<Label>(entities[5]);
    CHECK(world.get<A>(entities[5])->value == 5u);
}

TEST_CASE("world reports iteration so structural changes can be asserted") {
    World world;
    const Entity e = world.create();
    world.add<A>(e);
    CHECK_FALSE(world.iterating());
    bool inside = false;
    world.each<A>([&](Entity, A&) { inside = world.iterating(); });
    CHECK(inside);
    CHECK_FALSE(world.iterating());
}

TEST_CASE("world is movable") {
    World world;
    const Entity e = world.create();
    world.add<Label>(e, "moved");
    World other = std::move(world);
    CHECK(other.get<Label>(e)->text == "moved");
}

TEST_CASE("const-qualified component types name the same component") {
    World world;
    const Entity e = world.create();
    world.add<A>(e, 4u);
    CHECK(component_id<const A>() == component_id<A>());
    CHECK(world.has<const A>(e));
    REQUIRE(world.get<const A>(e) != nullptr);
    CHECK(world.get<const A>(e)->value == 4u);
    u32 sum = 0;
    world.each<const A>([&](Entity, const A& a) { sum += a.value; });
    CHECK(sum == 4u);
}

TEST_CASE("removing a component from a middle row keeps the swapped-in entity's data") {
    World world;
    std::vector<Entity> es;
    for (u32 i = 0; i < 5; ++i) {
        const Entity e = world.create();
        world.add<A>(e, i);
        world.add<B>(e, i * 10u);
        es.push_back(e);
    }
    CHECK(world.remove<B>(es[1]));  // es[4] is swapped into row 1 of {A,B}
    CHECK(world.get<B>(es[4])->value == 40u);
    CHECK(world.get<A>(es[4])->value == 4u);
    CHECK(world.get<A>(es[1])->value == 1u);
    CHECK_FALSE(world.has<B>(es[1]));
}
