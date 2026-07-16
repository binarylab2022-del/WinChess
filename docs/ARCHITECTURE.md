# Architecture

WinChess has three executable boundaries around one chess core.

## Native core — `ChessDLL`

`ChessDLL/engine.cpp` contains board representation, move generation, rule handling, evaluation, search, transposition-table logic, opening handling, PGN/FEN state, and a C ABI exported from `ChessDLL.dll`.

The core currently uses process-global engine state. Search runs on one worker thread. Read-only telemetry is published through a lock-protected progress snapshot so the WPF timer can display live analysis without touching mutable search state.

## WPF desktop application — `ChessGUI`

The .NET 10 WPF application calls the native exports through `ChessGUI/Engine/ChessAPI.cs`. It owns presentation state, board orientation, user interactions, analysis controls, and external-engine benchmarking.

`ExternalUciEngine.cs` isolates each imported UCI engine in a child process with redirected standard input/output. Only one search is active per imported engine.

## UCI host — `ChessUCI`

`WinChessUCI.exe` dynamically loads `ChessDLL.dll`, validates required exports, translates UCI commands into native API calls, executes search on a worker thread, and emits standard `info` and `bestmove` lines.

The host and WPF application deliberately share the same DLL rather than maintaining separate engine implementations.

## Tests

`ChessTests/ChessCoreTests.cpp` includes the engine translation unit directly. This makes internal invariants testable, including state restoration, hash history, move-generation correctness, and search behavior. `ChessSearchBenchmarks.cpp` measures fixed-depth search configurations.

## Important invariants

- Temporary search moves must restore every position field and history length.
- The UI must not modify the native position while a search owns it.
- FEN parsing commits only after all six fields are validated.
- Transposition entries must respect depth, bound type, mate-distance normalization, and halfmove-clock state.
- Opening variety must never affect analysis or benchmark determinism unless explicitly enabled for normal engine play.
