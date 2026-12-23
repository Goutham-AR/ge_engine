#include "gengine/core/version.hh"

#ifndef GE_VERSION
#define GE_VERSION "0.0.0"
#endif

namespace ge {
    std::string_view engine_version() noexcept { return GE_VERSION; }
}  // namespace ge
