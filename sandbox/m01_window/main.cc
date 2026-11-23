#include <iostream>

#include "gengine/core/version.hh"

int main() {
    std::cout << "g_engine " << ge::engine_version() << "\n";
    return 0;
}
