# Chess-core correctness regression tests

`ChessCoreTests.cpp` is a self-contained regression executable for the native chess core. It includes the engine translation unit so that the test suite can verify internal state restoration as well as the public DLL API.

It verifies the following Phase 1 invariants:

- canonical FEN export and transactional FEN parsing;
- castling rights after a rook is captured on its original square;
- correct half-move and full-move FEN counters;
- no state mutation during legal-move filtering;
- complete undo restoration, including the last move and Zobrist key;
- threefold repetition counting from the initial position;
- quiescence handling when the side to move is in check;
- standard perft positions through depth 3 or 4.

## Run on Linux / WSL

```bash
g++ -std=c++17 -Wall -Wextra -Wpedantic -O2 \
  -I../ChessDLL ChessCoreTests.cpp -o chess_core_tests
./chess_core_tests
```

## Run with the Visual Studio Developer Command Prompt

From `ChessTests`:

```bat
cl /std:c++20 /EHsc /I ..\ChessDLL ChessCoreTests.cpp /Fe:ChessCoreTests.exe
ChessCoreTests.exe
```

Expected result:

```text
All chess-core correctness tests passed.
```

## Search Stability Phase 2 additions

The suite now also checks that a completed iterative-deepening search leaves the public position untouched, produces a validated principal variation, searches quiet promotions in quiescence, preserves mate over the 50-move draw condition, avoids transposition-table reuse across different halfmove clocks, and responds to the native `StopSearch()` request at the next node boundary.


## Integration Phase 3 additions

The regression executable now verifies the UCI-facing native boundary as well:

- UCI-form principal variation output after a completed search;
- configurable and clearable transposition-table capacity without board mutation;
- position-only reset used by `position startpos`;
- prepared-search cancellation, which prevents a stop request from being lost during worker start-up.

## Strength and Performance Phase 4 additions

The suite now also validates that:

- magic-bitboard sliding attacks and precomputed king/knight tables preserve the
  canonical perft results;
- PVS, LMR, and aspiration windows return a legal move, preserve the root board
  state, and keep the fixed-depth score stable on a regression position;
- the three selective-search features are actually exercised during that
  regression search;
- the depth-and-age transposition-table replacement policy protects deeper
  current-search data and eventually accepts later-generation entries.

`ChessSearchBenchmarks.cpp` is a separate fixed-depth benchmark. Its Phase 4
output is recorded in `SEARCH_BENCHMARK_RESULTS_PHASE_4.txt`.

## Phase 5 additions

The suite additionally validates the read-only 64-square board snapshot, FEN-derived
metadata, legacy/snapshot agreement, representation occupancy invariants, and the UI-facing
check-status API. See `TEST_RESULTS_PHASE_5.txt` and
`UI_MANUAL_TEST_CHECKLIST_PHASE_5.md`.


## Windows macro smoke test

`WindowsMinMaxMacroSmokeTest.cpp` verifies that the Windows SDK `min`/`max`
macros cannot interfere with the protected standard-library calls. Run it from a
Visual Studio Developer Command Prompt:

```bat
cl /std:c++20 /EHsc WindowsMinMaxMacroSmokeTest.cpp /Fe:WindowsMinMaxMacroSmokeTest.exe
WindowsMinMaxMacroSmokeTest.exe
```

A zero exit code confirms the macro collision is prevented.

## Phase 6 live-analysis regression

`ChessCoreTests.cpp` now also validates the `GetSearchProgress` native export. The test starts a search on a worker thread and polls the lock-protected snapshot from a second controller thread, matching the WPF live-analysis refresh model. Compile with `-pthread` on GCC/Clang.
