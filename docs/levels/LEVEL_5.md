# Level 5 — Depth 8, Fast

Branch `level-5-depth-8`. Built **2027-01-01**.

The resume says the solvers "resolve scrambles up to depth 8 in under 3 seconds". At the end of Level 4, DFS needed 5.7 s in the worst case and plain BFS couldn't get that far at all. Level 5 fixes both, with one better algorithm and one use of more hardware:

- **Bidirectional BFS** searches from both ends and meets in the middle.
- **Parallel DFS and IDDFS** share the work between all the cores, and still return exactly the answer one thread would.

`cubesolver bench` then tests the claim itself.

---

## 1. The result

100 seeded scrambles, every one **exactly** 8 moves from solved. Apple M5, bitboard model:

| Algorithm | Threads | Median | 95th percentile | Slowest |
|---|---|---|---|---|
| Bidirectional BFS | 1 | 4.9 ms | 5.8 ms | **6.0 ms** |
| DFS | 10 | 483 ms | 1,183 ms | **1,252 ms** |
| IDDFS | 10 | 682 ms | 1,488 ms | **1,593 ms** |

**The claim is met:** the slowest of all 300 solves took 1.6 s. Every solve is listed in [depth8.csv](../benchmarks/depth8.csv).

What it does *not* say, in case an interviewer asks:
- "BFS" here means **bidirectional** BFS. Plain BFS runs out of memory at distance 7.
- DFS and IDDFS need **several threads**. On one core, DFS's worst case is about 5.7 s.

## 2. Bidirectional BFS

### 2.1 The idea

Each extra move multiplies the number of positions by about 13. So two searches of 4 moves are enormously smaller than one of 8:

```
plain BFS:   scramble ────────────── 8 ──────────────▶ solved     about 1.4 billion positions within 8 moves
two-way:     scramble ───── 4 ─────▶ ◀───── 4 ─────── solved      2 × 46,741 positions
```

It works because we know the goal, and because moves can be undone, so searching backwards from solved is as easy as searching forwards.

### 2.2 `BreadthFirstTree`: one class, used once or twice

Level 4's BFS did all its own bookkeeping. That now lives in `BreadthFirstTree`: every position within some distance of a root, grown one move at a time with `grow(budget, onNew)`.

- `BfsSolver` grows one tree until it contains the solved cube.
- `BidirectionalBfsSolver` grows two, always the smaller one next, until a new position in one is already in the other.

The tree can't be copied or moved. Its queue holds pointers into its own map, so a copy would point into the original. Deleting those operations turns that bug into a compile error.

The solution is the route from the scramble to the meeting point, then the route from solved to the meeting point **reversed and inverted** (`invertMoves` from Level 2).

### 2.3 Why the first meeting is a shortest solution

This is a favourite follow-up question, because in a general graph the first meeting *isn't* always the shortest. Here it is:

Say the two sides have gone *a* and *b* moves and haven't met. Then the cube is more than *a + b* moves from solved, otherwise some position would be in both. Growing one side by a move can only create meetings of length *a + b + 1* or less. So any meeting it finds has length exactly *a + b + 1*, and nothing shorter exists.

It relies on two things: every move costs the same, and each side grows a whole level at a time.

### 2.4 How far it goes

| Everything within | Positions stored | Time |
|---|---|---|
| 8 moves | 93,482 | 8.7 ms |
| 9 moves | 668,390 | 112 ms |
| 10 moves | 1,243,298 | 242 ms |
| 11 moves | 8,861,736 | 2,721 ms |

Every second move multiplies the memory by 13, so 12 moves hits the 10-million cap. The resume's depth 13 needs a different idea: a heuristic (Levels 6 to 8).

## 3. Parallel DFS

### 3.1 Splitting the work

`ParallelDepthFirstSearch` makes the first three moves itself. That gives 3,240 **tasks**, kept in the order a single thread would reach them. Each thread takes the next task number from an atomic counter, searches it, and takes another.

Why 3,240 tasks for 10 threads, and not 10 big ones? The M5 has 4 fast cores and 6 slow ones. With 10 equal shares, everyone would wait for the slowest core. With small tasks, a fast core simply does more of them.

Searches of up to 5 moves stay on one thread, because they finish in a few milliseconds.

### 3.2 The same answer as one thread

The usual shortcut is an atomic "found" flag: the first thread to find anything stops everyone. It's correct, but DFS can have several solutions to choose from, and which one you got would depend on timing. Results you can't repeat are miserable to debug and to benchmark.

So instead of a flag, the threads share the **number of the earliest task that has a solution**:

- Tasks **after** it are abandoned. They can't win.
- Tasks **before** it are finished. One of them may hold the solution a single thread would have found first.

Tasks are handed out in order, so at that moment every earlier task has already started, and the wait is at most about one task (roughly a millisecond). In the benchmark, DFS and IDDFS gave identical solutions for all 100 scrambles.

### 3.3 What the threads share, and how

| Shared | Type | Why |
|---|---|---|
| next task number | `std::atomic`, `fetch_add` | every thread gets a different task, with no lock |
| nodes used | `std::atomic`, compare-and-swap | each thread claims 4,096 nodes at a time, and returns what it didn't use |
| earliest solved task | `std::atomic` | checked once per 4,096 nodes |
| best solution | `std::mutex` | a whole vector can't be written atomically, and it's written only a few times |

Claiming nodes in blocks is what keeps it fast. If 10 threads updated one counter at every node, they'd spend their time passing that cache line around instead of searching.

Each thread has its own cube and its own path, on its own stack. `std::jthread` (C++20) joins in its destructor, so leaving the block means every thread has finished.

Most of these atomics use `memory_order_relaxed`. That's enough for a counter or a "stop soon" hint, where only the value itself matters. The solution is protected by the mutex, and it's read only after all the threads have been joined.

### 3.4 How well it scales

Everything within 7 moves, DFS (111 million nodes):

| Threads | Time | Speed-up |
|---|---|---|
| 1 | 438 ms | 1.0× |
| 2 | 220 ms | 2.0× |
| 4 | 130 ms | 3.4× |
| 6 | 106 ms | 4.1× |
| 8 | 91 ms | 4.8× |
| 10 | 79 ms | 5.6× |

It isn't 10 times faster on 10 cores because they aren't 10 equal cores: beyond 4 threads, the extra work lands on the efficiency cores. The worst case for depth 8 (1.48 billion nodes) took 1,104 ms on 10 threads, against 5.7 s on one.

## 4. `cubesolver bench`: testing a claim honestly

```bash
./build/release/apps/cubesolver/cubesolver bench --claim depth8
```

- **The scrambles are really 8 moves deep.** A random 8-move scramble can have a shortcut. `scramblesAtDistance` solves each candidate and only keeps those with no shorter solution.
- **They're seeded**, so anyone gets the same 100.
- **It reports the slowest solve, not the average.** "Under 3 seconds" has to hold for every scramble.
- **It can fail.** The command exits with an error if the claim isn't met. It refuses to judge the claim at all in a build that isn't optimised.
- `--csv` writes every single solve to a file.

`percentile` uses the nearest-rank method, so each figure is a time that was actually measured.

## 5. Testing

242 tests (220 GoogleTest + 22 CLI).

| Test | What it shows |
|---|---|
| the Level 4 typed suite, now with `BidirectionalBfsSolver` on all 3 models | shortest solutions, limits, cancelling |
| `DepthEightIsFourMovesFromEachSide` | exactly 2 × 46,741 positions, the published count for 4 moves |
| `VisitsEveryNodeExactlyOnce` | 4 threads visit 8,331,111 nodes, the same as one: no task skipped or repeated |
| `GivesTheSameAnswer…` | threaded and single-threaded DFS agree, 90 searches |
| `PrefersTheEarlierSolutionEvenIfItIsFoundLater` | the promise in 3.2, with the bad timing forced |
| ThreadSanitizer | the whole suite runs without a data race |

**A test that proved nothing.** I broke the code on purpose so that the first thread to finish always won, and *every test still passed*. On real cubes the earliest task nearly always finishes first anyway, so the bug almost never shows. `PrefersTheEarlierSolutionEvenIfItIsFoundLater` uses a fake cube with exactly two solutions and makes the earlier one slow to reach. Now the bug is caught every time. If a test depends on lucky timing, it isn't a test.

## 6. Explain it in an interview

> **"How did you get depth 8 under 3 seconds?"**
> Two ways. Bidirectional BFS searches 4 moves from each end instead of 8 from one, so it stores about 93,000 positions instead of over a billion, and takes about 5 ms. For DFS and IDDFS I split the search over all the cores. I measured it on 100 scrambles verified to be exactly 8 moves deep, and the slowest took about 1.6 seconds.

> **"When can you use bidirectional search?"**
> When you know the goal state and can search backwards from it. Both hold for the cube. The cost is still memory: each side has to be stored, and it grows 13 times per move.

> **"Is the first meeting point always optimal?"**
> Not in general, but it is with equal move costs and each side growing a full level at a time. If the sides have gone a and b without meeting, the answer is longer than a + b, and the next level can only produce a + b + 1.

> **"How did you split the work between threads?"**
> Into 3,240 small tasks, one for each way to make the first three moves, taken from an atomic counter. Small tasks matter because the chip has fast and slow cores, so equal shares would leave the fast ones idle.

> **"How do you avoid contention?"**
> Threads touch shared memory once every 4,096 nodes. They claim nodes from the budget in blocks and check for a stop at the same time. Everything in the inner loop is local to the thread.

> **"Is the result deterministic?"**
> Yes. Tasks are numbered in single-thread order, and the lowest-numbered solution wins, not the first one found. Only the node count varies.

> **"How did you test the threading?"**
> ThreadSanitizer for data races. Exact node counts, to show no task is lost or done twice. And for determinism, a test that forces the unlucky timing, because I found that the obvious tests passed even with the bug put in on purpose.

## 7. Files in this level

| File | Purpose |
|---|---|
| `cubecore/include/cubecore/search/breadth_first_tree.hpp` | positions around a root, used by both BFS solvers |
| `cubecore/include/cubecore/search/bfs_solver.hpp` | rewritten on top of it |
| `cubecore/include/cubecore/search/bidirectional_bfs_solver.hpp` | two-way BFS |
| `cubecore/include/cubecore/search/parallel_depth_first_search.hpp` | the threaded search |
| `cubecore/…/dfs_solver.hpp`, `iddfs_solver.hpp`, `solver_factory.hpp` | take a number of threads |
| `cubecore/…/scramble_set.*` | scrambles at an exact distance |
| `cubecore/…/util/statistics.*` | `percentile` |
| `apps/cubesolver/bench_command.*` | `cubesolver bench` |
| `apps/cubesolver/main.cpp` | `--algo bidir`, `--threads`, `bench` |
| `tests/search/depth_8_solvers_test.cpp`, `tests/util/statistics_test.cpp` | tests |
| `docs/benchmarks/depth8.csv` | all 300 solves |
| `cmake/Sanitizers.cmake` | sanitizer builds now use `-O1`, so the bigger searches stay quick to test |
