# Strength and Performance Phase 4

This phase strengthens the native chess core after the correctness, search
stability, and integration work. The goal is not to add speculative pruning
without safeguards; each selective optimisation either preserves a full-depth
verification path or is covered by regression tests.

## Search improvements

### Principal Variation Search (PVS)

After the first move at a node, later moves are first searched with a narrow
`[alpha, alpha + 1]` window. A move that may improve alpha is re-searched with
the full alpha-beta window. Better move ordering therefore turns into fewer
full searches without changing the result of a successful full re-search.

### Conservative Late Move Reductions (LMR)

Only late, quiet, non-checking moves in positions where the side to move is not
in check are reduced. A reduced result that exceeds alpha is immediately
re-searched at full depth. Captures, promotions, check evasions, checking moves,
and the first four ordered moves are never reduced.

### Aspiration windows

From iterative-deepening depth four onward, each root search begins in a narrow
window around the previous completed score. Fail-low and fail-high results widen
the relevant bound and repeat the root iteration. An interrupted iteration is
still discarded; the engine retains the last fully completed result.

### Transposition-table replacement

The TT now stores a generation value. A deeper entry from the current search is
protected from a shallow collision, while old entries progressively lose
protection as later root searches begin. The position key and half-move clock
remain part of safe TT reuse, as established in Phase 2.

### Faster attack tests

`caseAttaquee()` now uses the existing magic-bitboard bishop and rook tables for
sliding attacks, plus precomputed king and knight attack tables. These tests are
on the hot path of legal-move filtering, check detection, castling validation,
and search.

## Evaluation additions

The evaluator now includes small, explainable additions rather than a wholesale
retune:

- bishop-pair bonus;
- rook bonuses on semi-open and open files;
- rook bonus on the opponent's seventh rank;
- phase-aware central-king penalty that works for FEN positions without relying
  on recorded PGN length;
- a small side-to-move tempo bonus.

## Diagnostic controls

The native DLL now provides:

```text
SetUsePVS(bool)
SetUseLMR(bool)
SetUseAspirationWindows(bool)
GetTTSondages()
GetTTTouches()
GetTTCoupures()
GetPVSRecherches()
GetLMRReductions()
GetAspirationRelances()
```

The WPF interop declarations were updated. The UCI host advertises matching
boolean options:

```text
setoption name Use PVS value true
setoption name Use LMR value true
setoption name Use Aspiration Windows value true
```

They are enabled by default. They are mainly intended for controlled benchmark
or regression comparisons, not for ordinary users to disable.

## Validation

The native core was compiled with C++20, strict warnings, and AddressSanitizer /
UndefinedBehaviorSanitizer. `ChessCoreTests.cpp` passed, including the standard
perft positions, FEN and hash restoration, checkmate / draw rules, UCI-facing
APIs, and the new selective-search and TT-replacement tests.

`ChessSearchBenchmarks.cpp` was run at fixed depth six on the reference position
used by the standard "Kiwipete" perft test. In this environment, PVS visited
about 34.8% fewer nodes than the baseline; PVS + LMR + aspiration visited about
47.5% fewer nodes while preserving the same move (`d5e6`) and score (`22`).
The reproducible command and exact output are recorded in
`ChessTests/SEARCH_BENCHMARK_RESULTS_PHASE_4.txt`.

## Deliberately deferred

Null-move pruning, reverse futility pruning, singular extensions, static
exchange evaluation, incremental evaluation, and NNUE are deliberately not
included in this phase. They need separate tactical test suites and profiling;
adding them before that would make the engine faster at the risk of becoming
less reliable.
