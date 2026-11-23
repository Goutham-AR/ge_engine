#pragma once

#include <cstdlib>

#include "gengine/core/log.hh"

// GE_ASSERT(condition)
// GE_ASSERT(condition, "message {}", args...)
//
// Debug builds: logs the failure and aborts. Release builds (NDEBUG): compiled out, and the
// condition is NOT evaluated, so never put side effects inside it.
#if defined(NDEBUG) && !defined(GE_FORCE_ASSERTS)
    #define GE_ASSERT(condition, ...) ((void)0)
#else
    #define GE_ASSERT(condition, ...)                                                             \
        do {                                                                                      \
            if (!(condition)) {                                                                   \
                ::ge::Log::error("Assertion failed: {} ({}:{})", #condition, __FILE__, __LINE__); \
                __VA_OPT__(::ge::Log::error(__VA_ARGS__);)                                        \
                std::abort();                                                                     \
            }                                                                                     \
        } while (false)
#endif
