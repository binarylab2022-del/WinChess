# Phase 5 — Board Representation and UI Interaction

This phase improves the boundary between the bitboard chess core and the WPF application without disrupting the optimized move generator and search code.

## Native board representation improvements

The engine still uses twelve 64-bit bitboards internally because that layout is efficient for move generation, magic-bitboard attack lookup, and evaluation. Phase 5 adds a clear read-only representation layer around that core:

- `Couleur`, `CodePiecePlateau`, and `RepresentationPlateau` define stable colour and piece codes for public board access.
- `representationPlateau()` creates a compact value view containing piece bitboards, colour occupancy, and total occupancy.
- `representationPlateauValide()` verifies important invariants: exactly one king per side, no overlap within or between colours, and coherent occupancy.
- `GetBoardSnapshot(...)` exports all 64 display squares and the rule metadata in **one** call: side to move, castling rights, en-passant target, half-move clock, and full-move number.
- The legacy `GetPieceAt(row, col)` export remains available for compatibility but now uses the same representation layer.
- `CoteAuTraitEnEchec()` exposes the current check state for presentation only.

The snapshot layout is canonical from White's perspective: index `row * 8 + column`, where row 0 is rank 8 and column 0 is file a. Piece codes are 0 for empty, 1–6 for White pawn/rook/knight/bishop/queen/king, and 7–12 for the matching black pieces.

## WPF board and piece rendering improvements

- The GUI refreshes its board through a single `GetBoardSnapshot()` P/Invoke instead of invoking `GetPieceAt()` 64 times.
- Piece SVG drawings are loaded once and cached as frozen `ImageSource` values. Board redraws now reuse cached vector graphics instead of reading and parsing SVG files for every occupied square.
- Board cells store a typed `BoardCoordinate` in `Tag`; the old string-name parsing (`Cell_row_col`) was removed.
- A display-to-engine coordinate mapping supports a visual board flip without changing engine coordinates or board state.
- Captured-piece counts use the cached board snapshot rather than making another 64 native calls.

## New UI functionality

- **Hint**: searches the current human position without playing a move, shows score/PV/depth/nodes/time, and highlights the suggested from/to squares in purple.
- **Flip**: reverses the board and its rank/file coordinates.
- **Theme**: cycles through Classic, Blue, Green, and Slate board palettes.
- **Position panel**: displays side to move, check state, castling rights, en-passant target, half-move clock, and full-move number.
- **Move list refresh**: follows the loaded or played PGN history consistently after a board refresh.
- Loading a PGN no longer delays one second between every move.

## Validation

`ChessTests/ChessCoreTests.cpp` now covers the snapshot boundary in addition to the earlier perft, FEN, hash, undo, search-stability, and strength tests:

- canonical initial snapshot content and metadata;
- legacy square API agreement for all 64 squares;
- selective castling and move-clock metadata after FEN loading;
- snapshot consistency after a committed move;
- representation invariants after initialization, FEN loading, and moves;
- check-status API reporting.

The native regression suite passes with `-Wall -Wextra -Wpedantic` and with AddressSanitizer plus UndefinedBehaviorSanitizer. The WPF build was not run in this Linux environment because the Windows .NET desktop/WPF toolchain is unavailable.

## Windows `min` / `max` compatibility update

A follow-up build fix prevents the Windows SDK `min` and `max` macros from corrupting
native `std::min(...)` and `std::max(...)` expressions. See
`README_WINDOWS_MINMAX_FIX.md` for the project-wide solution and rebuild steps.
