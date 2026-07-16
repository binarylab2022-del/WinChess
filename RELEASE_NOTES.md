# WinChess 0.1.0 — Initial Open-Source Release

WinChess 0.1.0 is the first repository-ready public version of the project.

## Included applications

- **WinChess.exe** — WPF desktop chess interface.
- **WinChessUCI.exe** — UCI-compatible command-line engine host.
- **ChessDLL.dll** — shared native engine used by both front ends.

## Highlights

- complete rule-aware board handling and legal move generation;
- modern alpha-beta search stack with live telemetry;
- deterministic analysis and optional strength-preserving opening variation;
- built-in perft and FEN tools;
- external UCI-engine benchmarking;
- automated native regression tests and release packaging.

## Known limitations

- Windows GUI and UCI binaries are x64-only.
- `go nodes` and `go searchmoves` are not yet enforced.
- imported engines cannot currently receive custom command-line arguments or per-engine UCI option profiles;
- benchmark games start from the standard initial position rather than an opening suite;
- no official Elo rating is claimed for this release;
- binaries are not code-signed.

## Validation

The native core regression suite passes under GCC with C++20 and pthread support. The repository includes Windows CI to build the mixed C++/WPF solution and execute the native tests on Visual Studio 2026 runners.
