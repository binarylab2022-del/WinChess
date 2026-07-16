#pragma once

// Windows defines min/max macros unless NOMINMAX is present before Windows headers.
// These macros corrupt expressions such as std::max(...), therefore the protection
// is applied both before and after including windows.h.
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>

// Defensive cleanup: another header may have included Windows headers before this
// wrapper.  C++ code below must always be able to use std::min/std::max safely.
#ifdef min
#undef min
#endif

#ifdef max
#undef max
#endif
#endif
