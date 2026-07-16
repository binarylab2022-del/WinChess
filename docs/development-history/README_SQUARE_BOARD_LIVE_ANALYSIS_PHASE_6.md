# Phase 6 — Square Board and Live Analysis UI

This phase improves the WPF user interface and adds a thread-safe native search-progress API.

## 1. Square board at every window size

The board area now uses a `Viewbox` containing a fixed 816×816 design surface:

- 800×800 chessboard;
- 16-pixel coordinate strip at the left and bottom;
- `Stretch="Uniform"`, which preserves a 1:1 aspect ratio;
- centered placement in the available workspace.

Therefore, maximizing, restoring, or resizing the window changes the **scale** of the board but never changes it into a rectangle. The SVG pieces scale with the board and remain sharp.

## 2. Live analysis panel

The right panel now permanently exposes **Live Engine Analysis**:

- **Best move** in UCI form;
- **score** in conventional White-positive form;
- **current / completed search depth**;
- **elapsed time**;
- **nodes**;
- **nodes per second**;
- a stable **principal variation**;
- status: Ready, Searching, Completed, Stopping, or Engine Thinking.

Use **Analyze** to inspect the current position without playing a move. Use **Hint** to run the same analysis and mark the final best move on the board. During an engine move, the same panel updates automatically.

The **Stop** button safely interrupts either a manual analysis or an engine search. New Game and Undo now wait for the active native search to stop before changing the shared position.

## 3. Native thread-safety design

The engine still keeps the chess position and search tree on one native worker thread. The WPF DispatcherTimer never reads that mutable board during search.

Instead, the engine publishes a lock-protected `RechercheProgression` snapshot through:

```cpp
GetSearchProgress(
    int* currentDepth,
    int* completedDepth,
    int* score,
    unsigned long long* nodes,
    long long* elapsedMs,
    char* bestMoveUci,
    int bestMoveCapacity,
    char* pvUci,
    int pvCapacity,
    int* isSearching);
```

The snapshot is refreshed:

- every 2,048 nodes for node count and elapsed time;
- at the beginning of each iterative-deepening level for current depth;
- after each **fully completed** iteration for score, best move, and PV;
- at search completion or cancellation.

The principal variation is reconstructed only by the search thread, after the root board has been restored. This prevents the UI from touching the move list, board, or transposition table while search is active.

## 4. Build and manual verification on Windows

1. Open `ChessProject.slnx` in Visual Studio.
2. Select `x64` and either `Debug` or `Release`.
3. Choose **Rebuild Solution**.
4. Run `ChessGUI`.
5. Maximize the window and resize it repeatedly: the board must stay square.
6. Press **Analyze** and confirm that depth, score, best move, PV, nodes, NPS, and time update before the search finishes.
7. Press **Stop** during a longer analysis. The displayed result must remain the last completed depth.
8. Start Player vs Engine and confirm that the analysis panel updates while the engine is calculating its move.

## 5. Validation completed in this environment

- Native C++17 strict-warning regression suite: passed.
- AddressSanitizer + UndefinedBehaviorSanitizer regression suite: passed.
- Added a test that polls `GetSearchProgress()` from a controller thread while a native search executes in a worker thread.
- XAML was parsed successfully as XML.

The Visual Studio x64/WPF build and live window interaction must still be run on Windows because this environment does not include the Windows .NET desktop toolchain.
