#include <type_traits>

#include "gengine/runtime/application.hh"

// Application needs a real window, so it has no runtime doctest cases yet. This keeps the
// runtime test executable wired up and checks the public header at compile time.
static_assert(!std::is_copy_constructible_v<ge::Application>);
static_assert(!std::is_move_constructible_v<ge::Application>);
