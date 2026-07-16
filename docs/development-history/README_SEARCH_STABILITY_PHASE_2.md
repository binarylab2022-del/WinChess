# Chess Project — Search Stability, Phase 2

This phase builds on Correctness Phase 1. It does not add speculative pruning. Its purpose is to make iterative deepening, alpha-beta, quiescence, the transposition table, principal variation output, time control, and cancellation reliable before further strength optimisations are added.

## Implemented changes

### Search state and cancellation

- Added an atomic `StopSearch()` DLL export.
- The search checks external cancellation at every node and samples the wall clock every 2,048 nodes.
- A stopped search never commits an obsolete AI move in `JouerCoupIA()`.
- Iterative deepening records only the last fully completed depth, score, elapsed time, and principal variation.
- Requested search depth is clamped to a safe range of 1–64 plies, preventing out-of-bounds killer-move indexing.

### Quiescence search

- Quiescence now has a 64-ply safety guard for repeated quiet check evasions.
- A checked side still searches all legal evasions; it never uses stand-pat while in check.
- Quiet pawn promotions are generated and searched as tactical moves, alongside capture promotions.
- Tactical moves in quiescence are ordered by capture/promotion value.
- Checkmate remains decisive even when the halfmove clock reaches 100; a 50-move draw is applied only after a legal, non-checkmating position is reached.

### Negamax and transposition-table stability

- Mate scores are expressed as `±MAT ± ply`, so a shorter mate is always preferred.
- Mate scores are normalised when written to and read from the transposition table, preventing distance-to-mate corruption at different search plies.
- The transposition table stores and validates the halfmove clock, preventing a cached normal score from being reused in a position that is a 50-move draw.
- Search recognises insufficient material, threefold repetition, and the 50-move rule within the recursive tree.
- A hash history is kept for both committed moves and temporary search moves. Every snapshot restores its original hash-history length.
- Root results from completed iterations are stored in the table, so the principal variation can be reconstructed correctly.
- Principal-variation reconstruction validates every stored move against the current legal move list before applying it.

### Move ordering safety

- Killer-move indexing is clamped to the supported search-depth range.
- Quiet history scores are bounded to avoid uncontrolled integer growth.
- Root move ordering uses the transposition-table move and the previous iteration’s best move.

### WPF integration

- The managed interop layer exposes `StopSearch()` and search diagnostics.
- The WPF game loop now signals native cancellation and waits for the active computer task before New Game or Undo modifies the shared native position.
- Board clicks are ignored while the engine is thinking.
- The UI displays native search time, node count, and last completed depth.

## Regression coverage

`ChessTests/ChessCoreTests.cpp` now covers:

- all Phase 1 FEN, undo, castling, Zobrist, repetition, and perft checks;
- search non-mutation of FEN, Zobrist state, and hash history;
- non-empty, legal principal-variation reconstruction;
- quiet promotions in the quiescence move set;
- checkmate precedence over the 50-move draw condition;
- transposition-table isolation across different halfmove clocks;
- immediate response to the native stop request;
- standard perft positions, including the initial position through depth 4.

## Validation executed in this environment

```text
Native engine: compiled with -std=c++17 -Wall -Wextra -Wpedantic
Core regressions: passed
AddressSanitizer/UndefinedBehaviorSanitizer core regressions: passed
```

The WPF and Visual Studio project build was not run here because this environment does not provide the Windows/.NET WPF build toolchain. The C++ core compiles cleanly and the project-side signatures were updated consistently.

## Next recommended phase

The next step should be **search quality and UCI integration**, not aggressive pruning. Recommended work:

1. implement UCI `stop` asynchronously and output `info depth`, score, nodes, time, and PV;
2. add Principal Variation Search and aspiration windows;
3. add static-exchange evaluation before using more aggressive capture pruning;
4. introduce a dedicated `EngineSession`/`Position` object to remove the remaining global-state dependency;
5. benchmark each optimisation against a stable tactical test suite.
