#include <doctest/doctest.h>

#include <string>

#include "delete_prompt.hh"
#include "edit_queue.hh"
#include "edit_session.hh"
#include "session_helpers.hh"

using namespace ge;
using namespace ge::editor;
using scene::Entity;

TEST_CASE("an entity without children is deleted at once") {
    EditSession session;
    const Entity crate = add_named(session, "crate");
    DeletePrompt prompt;
    REQUIRE(prompt.request(session, crate).has_value());
    CHECK_FALSE(prompt.waiting());
    CHECK_FALSE(session.world().alive(crate));
}

TEST_CASE("an entity with children waits for the answer") {
    EditSession session;
    const Entity truck = add_named(session, "truck");
    Entity parent = truck;
    for (int i = 0; i < 5; ++i) {
        parent = add_named(session, "part", parent);
    }
    DeletePrompt prompt;
    REQUIRE(prompt.request(session, truck).has_value());
    CHECK(prompt.waiting());
    CHECK(session.world().alive(truck));
    CHECK(prompt.message() == "Delete truck and its 5 descendants?");

    REQUIRE(prompt.request(session, session.world().get<scene::Parent>(parent)->entity).has_value());
    CHECK(prompt.message() == "Delete part and its 1 descendant?");
}

TEST_CASE("cancel changes nothing") {
    const TempFolder folder;
    EditSession session;
    const Entity truck = add_named(session, "truck");
    add_named(session, "wheel", truck);
    REQUIRE(session.save(folder.path() / "a.scene").has_value());
    const std::string before = text_of(session);
    DeletePrompt prompt;
    REQUIRE(prompt.request(session, truck).has_value());
    REQUIRE(prompt.waiting());
    prompt.cancel();
    CHECK_FALSE(prompt.waiting());
    CHECK(text_of(session) == before);
    CHECK_FALSE(session.unsaved());
}

TEST_CASE("confirm deletes the entity and its descendants") {
    EditSession session;
    const Entity truck = add_named(session, "truck");
    const Entity wheel = add_named(session, "wheel", truck);
    DeletePrompt prompt;
    REQUIRE(prompt.request(session, truck).has_value());
    REQUIRE(prompt.confirm(session).has_value());
    CHECK_FALSE(prompt.waiting());
    CHECK_FALSE(session.world().alive(truck));
    CHECK_FALSE(session.world().alive(wheel));
}

TEST_CASE("a request for an entity that is gone reports it and does not wait") {
    EditSession session;
    const Entity truck = add_named(session, "truck");
    add_named(session, "wheel", truck);
    DeletePrompt prompt;
    REQUIRE(prompt.request(session, truck).has_value());
    REQUIRE(session.destroy(truck).has_value());
    CHECK(prompt.confirm(session).error().code == ErrorCode::NotFound);
    CHECK_FALSE(prompt.waiting());
    CHECK(prompt.request(session, truck).error().code == ErrorCode::NotFound);
    CHECK_FALSE(prompt.waiting());
}

TEST_CASE("queued edits run in order and report each failure") {
    EditSession session;
    const Entity crate = add_named(session, "crate");
    EditQueue queue;
    queue.push([=](EditSession& s) { return s.rename(crate, "box"); });
    queue.push([=](EditSession& s) { return s.add_component(crate, "Nope"); });
    queue.push([=](EditSession& s) { return s.destroy(crate); });
    queue.push([=](EditSession& s) { return s.rename(crate, "late"); });
    queue.push([](EditSession& s) { return s.create_entity().transform([](Entity) {}); });
    const auto errors = queue.apply(session);
    REQUIRE(errors.size() == 2);
    CHECK(errors[0].code == ErrorCode::InvalidArgument);
    CHECK(errors[1].code == ErrorCode::NotFound);
    CHECK_FALSE(session.world().alive(crate));
    CHECK(find_named(session, "Entity").valid());
    CHECK(queue.apply(session).empty());
}
