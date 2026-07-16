# Phase 7.1 — Strict Opening Variety Without Strength Loss

## Problem corrected

The earlier opening-variety implementation could choose one of several matching opening-book lines uniformly at random.  Those book lines were not compared by the engine search, so a random choice could be materially or positionally weaker than the engine's best move.  In addition, the default 35-centipawn tolerance was too large for a strength-preserving casual-play setting.

## New policy

Opening variety is now **off by default**.  When enabled, it is deliberately conservative:

- The engine searches the current root position normally.
- Only a move whose completed root score is at most **8 centipawns** below the best score is eligible.
- Mate scores are never randomized.
- The deterministic best move is still retained **80% of the time** by default.
- At most two alternatives are considered in addition to the best move.
- A tolerance of `0 cp` or a probability of `0%` makes the result completely deterministic.
- The random generator may be seeded through `SetRandomSeed(...)` for reproducible tests.

## Opening-book behavior

A direct opening-book continuation is deterministic.  If the book has more than one possible continuation and strict variety is enabled, the engine no longer chooses a book line randomly.  Instead, it searches the current position and permits variation only under the same near-equal-score rule.

This means the opening book remains fast and deterministic when it has one continuation, while branched book positions no longer lower engine strength through an unevaluated random choice.

## New native controls

```cpp
SetOpeningRandomnessMarginCp(int centipawns);                 // 0..250
SetOpeningRandomnessAlternativeChancePercent(int percent);    // 0..100
GetOpeningRandomnessAlternativeChancePercent();
```

Recommended values for strength-preserving variety:

- opening window: `8–12` plies;
- score margin: `5–10 cp`;
- alternative chance: `10–25%`.

## WPF controls

The **Opening Variety** panel now provides separate sliders for:

- opening window in plies;
- maximum score gap from the best move;
- probability of selecting an eligible alternative.

The panel explains the current policy in plain language.  By default, the option is disabled and the engine uses deterministic play.

## Regression tests

`ChessTests/ChessCoreTests.cpp` now checks that:

- a move 9 cp below the best is rejected when the tolerance is 8 cp;
- a move 7 cp below the best can be selected when variation is explicitly allowed;
- `0%` alternative probability always returns the best move;
- mating scores are never randomized;
- a fixed seed remains reproducible;
- benchmark mode can still disable both book and variety.
