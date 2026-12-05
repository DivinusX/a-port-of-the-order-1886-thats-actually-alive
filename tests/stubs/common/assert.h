// Test stand-in for shadps4/common/assert.h: plain assert, no logging backend to link.
#pragma once
#include <cassert>
#include <cstdlib>
#define ASSERT(condition) assert(condition)
#define ASSERT_MSG(condition, ...) assert(condition)
#define UNREACHABLE() assert(false && "unreachable")
#define UNREACHABLE_MSG(...) assert(false && "unreachable")
