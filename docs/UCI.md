# UCI Host

`WinChessUCI.exe` loads `ChessDLL.dll` from its executable directory and then from the current working directory.

## Commands

Implemented commands include:

- `uci`
- `isready`
- `ucinewgame`
- `setoption`
- `position startpos [moves ...]`
- `position fen <six FEN fields> [moves ...]`
- `go depth <n>`
- `go movetime <ms>`
- `go wtime ... btime ... [winc ... binc ... movestogo ...]`
- `go infinite`
- `stop`
- `ponderhit`
- `quit`

The host emits search information containing depth, centipawn or mate score, nodes, NPS, elapsed time, and principal variation.

## Options

- `Hash` — transposition-table size in MB, bounded by the native maximum;
- `Move Overhead` — time subtracted from calculated search budgets;
- `Use PVS` — enable/disable Principal Variation Search;
- `Use LMR` — enable/disable Late Move Reductions;
- `Use Aspiration Windows` — enable/disable aspiration windows;
- `Clear Hash` — clear the transposition table.

## Current limitations

- `go nodes` is not used as a node limit;
- `go searchmoves` does not restrict the root move list;
- ponder mode is not implemented;
- Syzygy tablebases are not integrated.

## Smoke test

A command sequence is available in `ChessUCI/UCI_PROTOCOL_SMOKE_TEST.txt`.
