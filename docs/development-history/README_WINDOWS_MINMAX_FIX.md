# Windows `min` / `max` Macro Fix

## Symptom

MSVC can report errors such as:

```text
identifier expected
'('': illegal token on right side of '::'
```

for an otherwise valid expression such as `std::max(...)`.

## Cause

`windows.h` may define function-like `min` and `max` macros. The preprocessor then
rewrites the `max` token in `std::max(...)` before the C++ compiler sees it.

## Project-wide correction included in this version

1. `NOMINMAX` and `WIN32_LEAN_AND_MEAN` are defined before `windows.h`.
2. `framework.h` defensively removes an already-defined `min` or `max` macro.
3. Every Visual Studio configuration of **ChessDLL** and **ChessUCI** contains
   `NOMINMAX;WIN32_LEAN_AND_MEAN` in *Preprocessor Definitions*.
4. All native `std::min` and `std::max` calls use parenthesized notation:

```cpp
(std::max)(left, right);
(std::min)(left, right);
(std::max<size_t>)(left, right);
```

This final step remains safe even if a third-party header later defines the macros again.

## Build

In Visual Studio:

1. Close the solution.
2. Delete the solution's `bin` and `obj` folders if they exist.
3. Reopen `ChessProject.slnx`.
4. Select **x64** and either **Debug** or **Release**.
5. Use **Build → Rebuild Solution**.

The WPF application must run as **x64** because it loads the native x64 DLL.
