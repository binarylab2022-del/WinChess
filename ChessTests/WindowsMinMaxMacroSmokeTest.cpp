// Compile this file with MSVC to verify that Windows min/max macros cannot
// break the engine's protected std::min/std::max syntax.
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <algorithm>
#include <cstddef>

#ifdef min
#undef min
#endif
#ifdef max
#undef max
#endif

int main() {
    const int lower = (std::min)(12, 34);
    const int upper = (std::max)(12, 34);
    const std::size_t typed = (std::max<std::size_t>)(1U, 2U);
    return lower == 12 && upper == 34 && typed == 2U ? 0 : 1;
}
