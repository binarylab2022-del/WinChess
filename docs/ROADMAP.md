# Roadmap

This roadmap is directional rather than a promise of delivery dates.

## Correctness and maintainability

- separate global engine state into explicit `Position`, `Search`, and `EngineSession` objects;
- add fuzz/property tests for FEN parsing, make/unmake, and legal move generation;
- add SAN-complete PGN import/export and parser diagnostics;
- add continuous perft testing over a larger public position set.

## Search and evaluation

- static exchange evaluation and improved capture ordering;
- null-move pruning with zugzwang safeguards;
- more principled pruning/reduction tuning through automated test matches;
- pawn hash and incremental evaluation;
- optional NNUE evaluation after a reproducible training and licensing pipeline exists.

## UCI and benchmarking

- implement `go nodes`, `go searchmoves`, and ponder mode;
- opening-suite support with color-reversed pairs;
- SPRT/Elo estimation and machine-readable benchmark exports;
- external-engine option profiles and optional command-line arguments;
- tablebase-assisted adjudication.

## Distribution

- application icon, screenshots, and signed Windows binaries;
- self-contained and framework-dependent release variants;
- reproducible release checksums and SBOM generation;
- localization of remaining mixed English/French API names.
