# Correctness Phase 1 — completed changes

This update deliberately focuses on chess-rule correctness and state integrity before further strength or performance work.

## Corrected native-core behavior

1. **Complete position restore**
   - Search, perft, legal-move filtering, and undo now restore the half-move counter, full-move number, last move, and Zobrist key in addition to board pieces and special-rule state.

2. **Castling rights**
   - Castling is generated and exported only when the king and correct rook are present on their original squares and the stored right remains available.
   - Capturing a rook on `a1`, `h1`, `a8`, or `h8` removes the relevant castling right.
   - Starting a new game resets all castling flags.

3. **FEN support**
   - `SetFEN` now returns `bool` and validates all six FEN fields before committing any changes.
   - Invalid FEN input does not corrupt the current board.
   - Castling rights, en-passant target, half-move clock, and full-move number round-trip correctly.

4. **Position history and draw rules**
   - The initial position is recorded for threefold-repetition detection.
   - Repetition comparison includes side to move, en-passant square, and castling rights.

5. **Zobrist consistency**
   - The public current hash is recalculated after every committed move and FEN import.
   - State snapshots restore the hash after temporary moves.

6. **Quiescence correctness**
   - The engine no longer uses a stand-pat evaluation while the side to move is in check.
   - It searches all legal evasions and returns a mate score when no evasion exists.

7. **Interop safety**
   - The WPF P/Invoke layer consistently uses `CallingConvention.Cdecl`, one-byte Boolean marshaling, and the correct DLL name.
   - The UI now reports an invalid FEN without replacing the displayed position.
   - The UCI host recognizes an invalid FEN/position command instead of silently retaining an earlier board.

## Regression suite

The `ChessTests` folder contains a C++ regression suite. It currently validates the initial position and canonical perft positions, as well as the rule-specific regressions listed above.

## Deliberately postponed for later phases

- incremental Zobrist updates;
- make/unmake `Undo` records instead of full snapshots;
- native search cancellation and GUI synchronization;
- full SAN generation and robust PGN parsing;
- transposition-table replacement policy;
- PVS, aspiration windows, null-move pruning, and late-move reductions.
