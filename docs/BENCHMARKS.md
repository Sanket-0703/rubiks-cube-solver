# Benchmarks

Every number here comes from `bench/` on one machine, and can be repeated with the command shown. Resume claims get their own section when they're measured (Levels 5 and 8).

**Machine:** Apple M5 (4 performance + 6 efficiency cores), 16 GB, macOS. **Build:** `release` preset (`-O3` + LTO), Apple clang 21.0.0. Everything on this page runs on **one thread**.

## Cube models (Level 3)

Measured 2026-12-26. Median of 9 repetitions of 0.25 s each, run in random order. The coefficient of variation was 2.2% or lower on every row.

```bash
./build/release/bench/cubecore_bench --benchmark_min_time=0.25s --benchmark_repetitions=9 --benchmark_report_aggregates_only=true --benchmark_enable_random_interleaving=true
```

### Size

| | 3D array | 1D array | **Bitboard** |
|---|---|---|---|
| Sticker data | 54 bytes | 54 bytes | **48 bytes** |
| Whole object (`sizeof`) | 64 bytes | 64 bytes | **56 bytes** |

The object is bigger than its stickers because a class with virtual functions carries an 8-byte vtable pointer, and the array models are then padded to a multiple of 8.

### Speed

| Operation | 3D array | 1D array | **Bitboard** |
|---|---|---|---|
| **Expand a node**: copy the cube + 1 move, all 18 moves in order | 6.79 ns (147 M/s) | 6.00 ns (167 M/s) | **2.49 ns (401 M/s)** |
| The same, through the virtual interface | 6.15 ns | 6.82 ns | **1.86 ns (538 M/s)** |
| **Random walk**: 65,536 unpredictable moves | 9.18 ns (109 M/s) | 6.82 ns (147 M/s) | **6.13 ns (163 M/s)** |
| `isSolved` (solved cube, slowest case) | 4.16 ns | 14.55 ns | **0.47 ns** |
| `==` (equal cubes, slowest case) | 8.30 ns | 13.21 ns | **0.54 ns** |
| `std::hash` | 53.5 ns | 51.4 ns | **1.27 ns** |

Times are per move, or per call for the last three rows.

### What the numbers say

- **The bitboard wins every row.** Node expansion is the row that matters to a solver, and there it's 2.4 times as fast as the 1D array and 2.7 times as fast as the 3D array.
- **The biggest gains aren't in turning.** Hashing is about 40 times as fast and comparing at least 15 times as fast, because the bitboard works on 6 words and the arrays on 54 separate bytes. BFS hashes and compares every position it reaches.
- **Predictable moves matter.** `apply` branches on the move. In a search the moves come in the same order at every node, so the CPU guesses right. In a random walk it can't, and the bitboard drops from 401 to 163 M/s. The 1D array barely changes: its loop is the same for every move.
- **Virtual calls cost nothing measurable here.** The direct version isn't faster, because the compiler doesn't inline `apply` (18 cases are too much code), so both versions make a real call. The bitboard is even quicker through the interface. I haven't isolated why.
- **Compile-time moves are faster still.** In a throwaway experiment with the move as a template argument, everything inlined and a bitboard move took 1.43 ns against 1.72 ns for a call in the same program (about 20% more moves per second). That's an option for Level 5's search loop.

### A benchmark that lied

The first version of the random walk repeated 1,024 random moves. The CPU's branch predictor learned that whole sequence by heart, and the bitboard scored 312 M/s. With 65,536 moves it scores about 165 M/s. The 3D array fell from 228 to 116 M/s in the same comparison and went from second place to last.
