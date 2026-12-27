#include <doctest/doctest.h>

#include "unsaved_guard.hh"

using namespace ge::editor;

TEST_CASE("without unsaved changes the action runs at once") {
    UnsavedGuard guard;
    CHECK(guard.request(FileAction::Open, false) == FileAction::Open);
    CHECK_FALSE(guard.waiting());
}

TEST_CASE("Save runs the action only if saving worked") {
    UnsavedGuard guard;
    CHECK_FALSE(guard.request(FileAction::Quit, true).has_value());
    CHECK(guard.waiting());
    CHECK(guard.choose(UnsavedChoice::Save, true) == FileAction::Quit);
    CHECK_FALSE(guard.waiting());

    guard.request(FileAction::Quit, true);
    CHECK_FALSE(guard.choose(UnsavedChoice::Save, false).has_value());
    CHECK_FALSE(guard.waiting());
}

TEST_CASE("Don't Save runs the action, Cancel drops it") {
    UnsavedGuard guard;
    guard.request(FileAction::New, true);
    CHECK(guard.choose(UnsavedChoice::DontSave) == FileAction::New);
    guard.request(FileAction::New, true);
    CHECK_FALSE(guard.choose(UnsavedChoice::Cancel).has_value());
    CHECK_FALSE(guard.waiting());
    CHECK_FALSE(guard.choose(UnsavedChoice::DontSave).has_value());  // nothing is waiting any more
}

TEST_CASE("a second request while waiting is ignored") {
    UnsavedGuard guard;
    guard.request(FileAction::Open, true);
    CHECK_FALSE(guard.request(FileAction::Quit, true).has_value());
    CHECK_FALSE(guard.request(FileAction::Quit, false).has_value());
    CHECK(guard.choose(UnsavedChoice::DontSave) == FileAction::Open);
}
