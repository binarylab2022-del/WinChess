# Integration Phase 3 — native DLL, WPF GUI, and UCI host

This phase completes the integration boundary around the chess core.  The engine remains a native C++ DLL, while the WPF application and the UCI executable consume the same explicit C ABI.

## Changes included

### Native engine API

- `PreparerRecherche()` arms a new asynchronous search before its worker starts.  A later `StopSearch()` request is therefore never cleared by search start-up.
- `ReinitialiserPosition()` restores the standard chess position while preserving the transposition table.  It is intended for UCI `position startpos`.
- `ViderTableTransposition()`, `SetTailleHashMB(int)`, `GetTailleHashMB()`, and `GetTailleHashMaximumMB()` implement a real, bounded hash-size option.
- `GetNoeuds64()` prevents truncation of the node count in long searches.
- `GetPVUCI()` exposes the validated principal variation in UCI coordinate notation.
- Initial-position reset now explicitly restores White to move, including after a previous black-to-move FEN.

The transposition table is allocated at its maximum compiled capacity.  The selected Hash value activates a power-of-two subset and clears its entries; it never reallocates memory during a search.

### WPF integration

- The GUI project is explicitly `x64`, matching the native DLL.
- The UI calls `PreparerRecherche()` on the UI thread before creating its background engine task.
- Node counts shown by the GUI use the 64-bit native API.
- The WPF build copies `ChessDLL.dll` to its output directory when the native DLL was built.

### UCI integration

The UCI host now:

- loads `ChessDLL.dll` from the executable directory first, then from the working directory;
- validates every required DLL export before accepting commands;
- supports `uci`, `isready`, `ucinewgame`, `position startpos`, `position fen`, `setoption`, `go`, `stop`, `ponderhit`, and `quit`;
- supports `go depth`, `go movetime`, `go wtime/btime`, increments, and `movestogo`;
- accepts `go infinite` and waits for `stop` or the native safety limit;
- emits `info depth`, score, nodes, NPS, time, and a UCI principal variation before `bestmove`;
- supports `setoption name Hash value <MB>`, `setoption name Move Overhead value <ms>`, `setoption name Clear Hash`, and the Phase 4 PVS/LMR/aspiration diagnostic toggles;
- rejects malformed FEN and illegal UCI move lists instead of silently keeping an old position.

`go nodes` and `go searchmoves` are acknowledged with an `info string` message, but are not yet implemented as search constraints.

## Build layout

Build the solution with the **x64** platform.  Native outputs are placed together in:

```text
bin\x64\Debug\
bin\x64\Release\
```

The UCI executable and `ChessDLL.dll` are therefore side by side.  The DLL post-build action also copies the native DLL to:

```text
ChessGUI\bin\<Configuration>\net10.0-windows\
```

### Visual Studio requirements

Install:

- .NET desktop development with the .NET 10 SDK;
- Desktop development with C++;
- MSVC x64 build tools and a Windows SDK.

Then select `x64`, choose `Debug` or `Release`, and build `ChessProject.slnx`.

## UCI smoke test

From `bin\x64\Debug` or `bin\x64\Release`:

```text
ChessUCI.exe
uci
isready
setoption name Hash value 64
ucinewgame
position startpos moves e2e4 e7e5 g1f3
go depth 4
stop
quit
```

Expected protocol milestones are `uciok`, `readyok`, one `info ... pv ...` line, and one `bestmove ...` line.

## Repository hygiene

Generated build folders, `.pdb` files, user-specific Visual Studio files, and copied native binaries are excluded through `.gitignore`.  Source, tests, project files, and documentation remain versioned.
