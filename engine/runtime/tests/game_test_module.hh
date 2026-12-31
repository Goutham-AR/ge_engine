#pragma once

// Shared by test_game.cc and the module it loads, like a component header that a game shares with other code.

#include <string>

#include "gengine/core/types.hh"

struct TestCounter {
    ge::u32 starts = 0;
    ge::u32 fixed_updates = 0;
    ge::u32 updates = 0;
    bool forward = false;
    bool clicked = false;
    std::string note = "from the module";
};
