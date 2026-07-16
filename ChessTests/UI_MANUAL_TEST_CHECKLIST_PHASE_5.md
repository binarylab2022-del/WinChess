# Manual UI checklist — Phase 5

Run the WPF program on Windows x64 after building the native DLL and GUI:

1. Start a new game. Confirm the board is in the normal White-at-bottom orientation, all 32 pieces are visible, and the Position panel shows `White`, `KQkq`, `EP: -`, `Half: 0`, `Move: 1`.
2. Click **Flip**. Confirm squares, files, ranks, last-move highlight, and piece placement invert visually while FEN remains unchanged.
3. Click **Theme** several times. Confirm Classic, Blue, Green, and Slate palettes rotate without changing pieces or legal moves.
4. In Player vs Engine mode, make a human move and press **Hint** on the next human turn. Confirm the board position does not change, a purple from/to outline appears, and the analysis panel lists a legal UCI move, PV, depth, nodes, and time.
5. Click a piece after using Hint. Confirm the purple hint outline clears and legal destinations are mapped correctly in both orientations.
6. Load a FEN with partial castling rights and an en-passant target. Confirm the Position panel reflects the exact metadata.
7. Import a PGN. Confirm it loads without an artificial one-second pause per move and the right move list updates.
8. Make a move, then use Undo. Confirm the board, last-move highlight, captured pieces, and position metadata agree with the restored FEN.
