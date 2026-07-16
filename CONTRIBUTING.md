# Contributing to WinChess

Thank you for helping improve WinChess.

## Before opening an issue

- Search existing issues first.
- For a chess-rule or search error, include the FEN, expected behavior, actual behavior, and the smallest reliable reproduction.
- For a crash, include the Windows version, build configuration, steps, and relevant exception or console output.
- For performance reports, include CPU model, compiler, configuration, hash size, depth or time limit, position set, nodes, and elapsed time.

## Development workflow

1. Fork the repository and create a focused branch.
2. Keep rule-correctness changes separate from speculative strength optimizations.
3. Add or update a regression test for behavior changes.
4. Run the native tests and, when possible, the Windows x64 Release build.
5. Update documentation and the changelog when the public behavior changes.
6. Submit a pull request explaining the motivation, implementation, tests, and tradeoffs.

## Coding guidelines

- C++: C++20, explicit state restoration, no undefined behavior, and no reliance on Windows `min`/`max` macros.
- C#: nullable reference types remain enabled; avoid blocking the WPF UI thread.
- Search: every selective heuristic must have a safety condition and a measurable test or benchmark.
- Interop: preserve the C ABI and update native declarations and P/Invoke signatures together.
- Avoid unrelated formatting changes in functional pull requests.

## Tests

```bash
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build --output-on-failure
```

On Windows, `scripts/Test-Core.ps1` can be used from a Developer PowerShell.

## Licensing

By submitting a contribution, you agree that it may be distributed under the repository's MIT license. Do not submit code or assets that you do not have permission to redistribute.
