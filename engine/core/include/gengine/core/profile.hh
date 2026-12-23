#pragma once

// GE_PROFILE_ZONE(name): scoped Tracy zone, `name` must be a string literal.
// GE_PROFILE_FRAME():    marks the end of a frame.
// Both compile to nothing when GE_ENABLE_PROFILING is 0.

#ifndef GE_ENABLE_PROFILING
#define GE_ENABLE_PROFILING 0
#endif

#if GE_ENABLE_PROFILING
#include <tracy/Tracy.hpp>
#define GE_PROFILE_ZONE(name) ZoneScopedN(name)
#define GE_PROFILE_FRAME() FrameMark
#else
#define GE_PROFILE_ZONE(name) ((void)0)
#define GE_PROFILE_FRAME() ((void)0)
#endif
