# Benchmarks

Every number here comes from one machine and can be repeated with the command shown. Resume claims have their own section.

**Machine:** Apple M5 (4 performance + 6 efficiency cores), 16 GB, macOS. **Build:** `release` preset (`-O3` + LTO), Apple clang 21.0.0. Everything runs on **one thread** unless it says otherwise.

## Resume claim 1: depth 8 in under 3 seconds ✅ (Level 5)

Measured 2027-01-01. 100 seeded scrambles, each verified to be **exactly** 8 moves from solved.

```bash
./build/release/apps/cubesolver/cubesolver bench --claim depth8
```

| Algorithm | Threads | Median | p95 | **Slowest** |
|---|---|---|---|---|
| Bidirectional BFS | 1 | 4.9 ms | 5.8 ms | **6.0 ms** |
| DFS | 10 | 483 ms | 1,183 ms | **1,252 ms** |
| IDDFS | 10 | 682 ms | 1,488 ms | **1,593 ms** |

All 300 solves are in [depth8.csv](benchmarks/depth8.csv). The run keeps every core busy for over two minutes, and the search gets 10 to 17% slower along the way, most likely from heat. From a cool start, the worst possible search (every one of the 1.48 billion nodes) took DFS 1,104 ms.

**How DFS scales**, searching everything within 7 moves (median of 3):

| Threads | Time | Speed-up |
|---|---|---|
| 1 | 438 ms | 1.0× |
| 2 | 220 ms | 2.0× |
| 4 | 130 ms | 3.4× |
| 6 | 106 ms | 4.1× |
| 8 | 91 ms | 4.8× |
| 10 | 79 ms | 5.6× |

The M5 has 4 performance cores and 6 efficiency cores, so 10 threads can't be 10 times as fast.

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

## Uninformed search (Level 4)

Measured 2027-01-01, same machine and build, one thread, bitboard model. Every run starts from the superflip, which is 20 moves from solved, so each search has to cover *everything* within its depth limit. Each time is the median of 3 runs (1 run for depth 8 and for the array models).

```bash
SUPERFLIP="U R2 F B R B2 R U2 L B2 R U' D' R2 F R' L B2 U2 F2"
```

```bash
./build/release/apps/cubesolver/cubesolver solve --algo iddfs --max-depth 6 -s "$SUPERFLIP"
```

| Depth | BFS | DFS | IDDFS |
|---|---|---|---|
| 4 | 2.4 ms · 7 MB | 0.18 ms | 0.20 ms |
| 5 | 78.9 ms · 73 MB | 2.37 ms | 2.70 ms |
| 6 | 2,084 ms · **961 MB** | 31.5 ms | 34.1 ms |
| 7 | over its memory limit | 421 ms | 458 ms |
| 8 | – | 5,719 ms | – |

DFS and IDDFS use 2 MB at the depths where memory was measured (4 to 6). Memory is the whole process, from `/usr/bin/time -l`.

| Everything within 6 moves | Bitboard | 1D array | 3D array |
|---|---|---|---|
| IDDFS | **34.5 ms** | 87.2 ms | 82.8 ms |
| BFS | **2,152 ms** | 3,549 ms | 3,722 ms |

The bitboard makes IDDFS about 2.4 times as fast as the array models. BFS gains less, because most of its time goes on memory.
