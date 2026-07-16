# Phase 7 — Opening Variety and External UCI Benchmarks

## Opening variety

The native engine now separates **deterministic analysis** from **varied game play**:

- `GetMeilleurCoupUCI()` and the bundled UCI host remain deterministic. They always return the objectively best root move found by the search.
- `JouerCoupIA()` may use controlled opening variety.
- The built-in opening book no longer follows one pre-selected fixed line. For the current SAN history, it finds all matching book lines and chooses one legal next continuation.
- Once the book is exhausted, the first configurable number of half-moves can choose a move within a configurable centipawn margin of the best root score. Candidates are weighted toward the best score.

Native controls:

- `SetUseOpeningBook(bool)` / `GetUseOpeningBook()`
- `SetOpeningRandomnessEnabled(bool)` / `GetOpeningRandomnessEnabled()`
- `SetOpeningRandomnessPlies(int)`
- `SetOpeningRandomnessMarginCp(int)`
- `SetOpeningRandomnessMaxAlternatives(int)`
- `SetRandomSeed(uint64_t)` / `GetRandomSeed()`

A supplied seed makes the opening choices reproducible, which is used by the native regression test.

## WPF controls

The **Opening Variety** card on the right panel enables or disables variety and selects the number of opening plies. The default is enabled for the first 14 plies. The score margin is intentionally kept in the engine at 35 centipawns and the candidate cap at four moves so casual play varies without deliberately playing poor moves.

## External UCI engine import

The **External UCI Benchmark** card accepts a standard UCI executable (`.exe`). During import the application performs:

1. `uci` → waits for `uciok`;
2. reads the engine name from `id name` when available;
3. `isready` → waits for `readyok`.

The executable is launched as a child process with redirected standard input/output. It stays loaded until it is removed or the application closes.

## Fair benchmark mode

Choose a number of games and an equal time per move, then select **Run fair benchmark**.

For every match:

- Game 1 has the main engine as White; Game 2 has it as Black; colors continue alternating.
- Both engines receive the same `movetime` limit.
- The internal opening book and opening variety are automatically disabled.
- The external engine receives the exact current position as `position fen ...` before every move.
- The board, move list, live main-engine telemetry, and a W/D/L score from the main engine’s perspective are updated during the run.
- Checkmate, stalemate, insufficient material, threefold repetition, and the 50-move rule are scored from the native engine state.
- A 400-ply safety limit is adjudicated as a draw.

**Stop** sends `stop` to both engines and cancels the current benchmark. The imported engine is not deleted, so it can be used again.

## Scope and limitations

- Imported engines must be standard UCI programs that can be launched directly as an executable. Engines that require command-line arguments, a GUI wrapper, or a network service are not supported by this first integration.
- The benchmark begins every game from the normal initial position. A future phase can add an opening-suite file, PGN/FEN test positions, engine-specific UCI options, tablebase adjudication, and Elo estimation.
- The native regression suite tests deterministic seeded opening-book choice and verifies that benchmark controls can disable book and variety. The WPF runtime and external-process behavior still need final testing on a Windows machine with the .NET desktop workload.

## Phase 7.1 correction — strict score-gated variety

Phase 7.1 replaces the earlier uniform random opening-book branch selection. The default is now deterministic play. When strict opening variety is enabled, it can select only a non-mating move within a small configurable completed-root-score margin (default: 8 cp), and the best move remains selected 80% of the time by default. Multi-branch book positions are searched before any alternative can be chosen. See `README_STRICT_OPENING_VARIETY_PHASE_7_1.md`.
