# Search benchmarks — Phase 4

`ChessSearchBenchmarks.cpp` is a standalone native benchmark for the new search
features. It runs three deterministic fixed-depth configurations on the same
reference position:

1. baseline alpha-beta with transposition-table and generic ordering;
2. principal variation search (PVS);
3. PVS, late-move reductions (LMR), and aspiration windows.

Build it outside the Visual Studio solution when a quick native comparison is
needed:

```text
g++ -std=c++20 -O3 -DNDEBUG ChessSearchBenchmarks.cpp -o chess_bench
./chess_bench 6
```

The benchmark clears the transposition table before each row, restores the same
FEN, and prints best move, score, depth, nodes, elapsed time, NPS, TT hit data,
PVS re-searches, LMR reductions, and aspiration retries.

The committed Phase 4 output is in `SEARCH_BENCHMARK_RESULTS_PHASE_4.txt`.
