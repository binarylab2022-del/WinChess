# Changelog

All notable public changes to WinChess are documented here. The project aims to follow Semantic Versioning after the first stable release.

## [Unreleased]

- No unreleased changes yet.

## [0.1.0] - 2026-07-12

### Added

- Native C++ chess engine exposed through a C ABI.
- .NET 10 WPF chess interface with a square responsive board.
- Standalone UCI host.
- FEN, PGN, perft, undo, analysis, hint, flip, theme, and benchmark tools.
- Live depth, score, nodes, elapsed time, best-move, and PV reporting.
- External UCI-engine import and equal-time match mode.
- Conservative score-gated opening variety.
- Linux/WSL-compatible native regression tests and CMake configuration.
- GitHub Actions build/test workflows and release packaging scripts.

### Correctness and stability

- Transactional FEN parsing and complete state restoration.
- Castling-right, en-passant, repetition, 50-move, and insufficient-material handling.
- Search cancellation and thread-safe progress snapshots.
- Mate-score normalization in the transposition table.
- Quiescence handling while in check and quiet-promotion coverage.
