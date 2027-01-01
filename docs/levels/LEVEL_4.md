# Level 4 — Uninformed Search: BFS, DFS, IDDFS

Branch `level-4-uninformed-search`. Built **2027-01-01**.

The program can now solve a cube. Level 4 adds three classic search algorithms, each a template that runs on any of the cube models, behind one `Solver` interface. They share a move-pruning table that removes most repeated work. They're called *uninformed* because they have no idea whether a position is close to solved: they just try everything in some order. That's enough for short scrambles, and measuring where it stops being enough is what motivates Levels 5 to 8.

---

## 1. The big picture

```
 cubesolver solve --algo … --model …
          │ makeSolver<Cube>(Algorithm)             solver_factory.hpp
          ▼
   Solver<Cube>  «interface»                        solver.hpp
   solve() = time it + run search() + replay the answer
          ▲
   ┌──────┴───────┬────────────────┐
 BfsSolver     DfsSolver      IddfsSolver
   │              └──────┬─────────┘
 unordered_map     DepthFirstSearch                 depth_first_search.hpp
 <Cube, Move>      (recursive)
   └──────────┬──────────┘
      movesAfter(face)                              move_pruning.hpp
      SearchLimits · SearchBudget · Solution        search_types.hpp
```

| | BFS | DFS (depth-limited) | IDDFS |
|---|---|---|---|
| Order | all positions 1 move away, then 2, … | one path to the limit, then back up | DFS with limit 0, then 1, then 2, … |
| Shortest solution? | yes | **no**, just one within the limit | yes |
| Memory | every position seen | the current path | the current path |
| Everything within 6 moves | 2.1 s, **961 MB** | 31.5 ms, 2 MB | 34.1 ms, 2 MB |

## 2. The problem as a graph

Every position of the cube is a node, and every face turn is an edge. Solving the cube means finding a path to the solved node, and a shortest solution is a shortest path. The graph has 4.3 × 10¹⁹ nodes, so it's never built: `child = cube; child.apply(move)` makes each node as it's needed.

Every edge has the same cost (one move), which is why plain BFS finds shortest paths and Dijkstra's algorithm isn't needed.

## 3. Move pruning (`move_pruning.hpp`)

There are 18 moves, so a naive search looks at 18ⁿ sequences. Many of them obviously repeat each other:

- **The same face twice:** `U U2` is just `U'`.
- **Opposite faces:** `U D` and `D U` give the same position, so only one order is tried (U before D, R before L, F before B).

```cpp
constexpr bool canFollow(Face previous, Face next) {
    if (next == previous) return false;
    return next != opposite(previous) || toIndex(previous) < toIndex(next);
}
```

`movesAfter(previous)` returns the allowed moves as a `std::span` into a table built at compile time, so the search loop doesn't test anything. After U, R or F there are 15 moves left; after D, L or B there are 12. On average that's about **13.35** instead of 18.

| Length | Without pruning | With pruning | Different positions |
|---|---|---|---|
| 3 | 5,832 | 3,240 | 3,240 |
| 4 | 104,976 | 43,254 | 43,239 |
| 5 | 1,889,568 | 577,368 | 574,908 |

With two simple rules, almost every sequence that's left leads somewhere new.

## 4. The solver interface

### 4.1 `CubeModel`: a concept

```cpp
template <typename Cube>
concept CubeModel = std::derived_from<Cube, RubiksCube> && std::is_final_v<Cube> &&
                    std::regular<Cube> && requires(const Cube& cube) { std::hash<Cube>{}(cube); };
```

A concept (C++20) states what a template needs. Use the wrong type and the error says "`CubeModel` not satisfied" instead of pointing at a line deep inside the solver. Requiring `final` means the compiler knows exactly which `apply` is called, so a search never goes through the vtable.

### 4.2 `Solver<Cube>`: the template method pattern

`solve()` is public and **not** virtual. `search()` is private and virtual. The base class does what every algorithm needs, once:

1. start the clock,
2. call `search()`, which is the algorithm itself,
3. fill in the node count and the time,
4. **replay the solution on the cube**. If it doesn't solve it, throw `std::logic_error`.

Step 4 costs at most 20 moves and means a bug can't produce a wrong answer quietly. A test uses a deliberately broken solver to prove it works.

There's one virtual call per solve, and none inside the search.

### 4.3 Limits and cancelling

`SearchLimits` holds the maximum depth, nodes and stored positions, plus a cancel flag. `SearchBudget::spend()` runs once per node and checks them. The cancel flag is only read every 4,096 nodes, because it's shared between threads and reading it every time would slow the loop down.

The result says **why** a search ended. `NotFound` is a real answer ("there is no solution this short"). `NodeLimit`, `MemoryLimit` and `Cancelled` only mean "I stopped looking".

The flag is a `std::atomic<bool>`, not a `std::stop_token`, so that Ctrl-C can set it. A signal handler may write to a lock-free atomic, but it isn't allowed to call `request_stop()`. Press Ctrl-C during a long `cubesolver solve` and it stops and prints how far it got.

## 5. The algorithms

### 5.1 BFS

```cpp
std::unordered_map<Cube, Move> reached;      // position → the move that first got there
std::vector<const Entry*> frontier, next;    // pointers into the map
```

- **One byte per position is enough to rebuild the path.** From the solved cube, look up the move that reached it, undo it, and repeat. There's no need to store a parent.
- **The queue holds pointers, not cubes.** An `unordered_map` never moves its elements, even when it grows, so the pointers stay valid. (A `vector` or most faster hash maps wouldn't allow this.)
- **It checks for solved when a position is made**, not when it's taken off the queue. That saves a whole extra level.

**Is pruning safe here?** BFS keeps only the *first* route to each position, and prunes by that route's last move, so this needs an argument. Say position P was reached by D. Then U is skipped. The position we'd miss is P + U. Call the position before P's D move Q: then P + U = Q + U + D. Q + U is no further from the start than P, so BFS has it, and it will try D from there, unless Q + U was itself reached by a D move, in which case the two D moves merge and P + U was already found even earlier. Either way nothing is lost. The test `ReachesEveryPositionDespitePruning` confirms it: exactly 46,741 positions within 4 moves, the published number.

### 5.2 DFS

`DepthFirstSearch::visit` is a short recursive function: stop if solved, stop at the depth limit, otherwise try each allowed move. The path is a `std::vector<Move>` used as a stack.

It returns the first solution it meets, which may be longer than necessary. From `D2 L2 R2`, three moves from solved, with a limit of 5 it answers with 5 moves, because it tries U first and `U2 D2 R2 L2 U2` happens to work.

### 5.3 IDDFS

Run DFS with a limit of 0, 1, 2, … The first round that finds anything has found a shortest solution, because all shorter lengths have already been ruled out.

Starting over each time looks wasteful, but each round is about 13 times as big as the one before, so all the earlier rounds together add only about 8%. Everything within 6 moves takes 9,005,769 nodes against DFS's 8,331,111.

## 6. What the measurements say

Searching *everything* within a depth limit, from a position too far away to be solved (the superflip). Bitboard model, one thread, Apple M5:

| Depth | Algorithm | Nodes | Time | Memory |
|---|---|---|---|---|
| 5 | BFS | 623,925 | 79 ms | 73 MB |
| 5 | IDDFS | 674,658 | 2.7 ms | 2 MB |
| 6 | BFS | 8,298,459 | 2.1 s | **961 MB** |
| 6 | IDDFS | 9,005,769 | 34 ms | 2 MB |
| 7 | BFS | stops at its memory limit | – | – |
| 7 | IDDFS | 120,213,360 | 458 ms | – |
| 8 | DFS | 1,484,451,135 | 5.7 s | – |

- **BFS visits slightly fewer nodes and is still about 60 times slower.** With pruning, hardly any positions repeat, so remembering them saves almost nothing. And each node costs a hash, a memory allocation and a cache miss, instead of 4 ns of bit operations.
- **BFS runs out of memory, not time.** At about 120 bytes per position, distance 7 (101 million more positions) would need over 12 GB. That's why it stops at 10 million by default.
- **Depth 8 takes one core 5.7 s with DFS.** The resume says under 3 s. Level 5 gets there with bidirectional BFS and by using all the cores.

## 7. Testing

207 tests (188 GoogleTest + 19 CLI).

| Test | What it shows |
|---|---|
| `SolverTest`, a typed suite: 3 algorithms × 3 models | shortest solutions for seeded scrambles of 1 to 5 moves, correct "not found", exact node limit, cancelling |
| `support/true_distance` | the answer key. It tries all 18 moves with **no pruning**, so it can't share a bug with the solvers |
| `SolvesEveryPositionWithinThreeMovesOptimally` | all 3,502 positions, not a sample |
| `LeavesTheKnownNumberOfSequences`, `CountsTheNodesOfEveryRound` | pruning and node counts are exactly right |
| `ReachesEveryPositionDespitePruning` | the argument in 5.1 |
| `CanBeCancelledFromAnotherThread` | also run under ThreadSanitizer |

As a check on the tests themselves, I broke the code twice on purpose. Pruning both orders of opposite faces failed to compile (a `static_assert` on the move counts), and making BFS record the wrong move failed the shortest-solution tests.

Tests now run 8 at a time (`"jobs": 8` in `CMakePresets.json`).

**A warning that Macs missed.** `Solution{.status = …}` left out a field with no default. gcc and clang 18 reject that and Apple's clang said nothing, so it only failed on Linux, for the second time in this project. `cmake/TargetDefaults.cmake` now turns on `-Wmissing-designated-field-initializers` where it exists, and the Mac build catches it too.

## 8. Explain it in an interview

> **"Compare BFS, DFS and IDDFS."**
> BFS finds a shortest solution but remembers every position, and on the cube that's 13 times more per move: 961 MB at depth 6. DFS only stores the current path but can return a longer solution. IDDFS runs DFS with limits 1, 2, 3 and so on, so it gets BFS's shortest solutions with DFS's memory. Repeating the shallow rounds costs about 8%, because nearly all the work is in the deepest one.

> **"Why was BFS slower when it visits fewer nodes?"**
> Cost per node. BFS hashes each position, allocates memory and usually misses the cache. DFS does a few bit operations on a 48-byte state that's already in registers or L1. In my measurements that's roughly 250 ns against 4 ns at depth 6. Remembering positions only pays off if many repeat, and pruning had already removed nearly all the repeats.

> **"How did you prune the search?"**
> Never turn the same face twice in a row, and turn opposite faces in one fixed order, since they commute. That cuts the branching factor from 18 to about 13.35. At depth 8 that's about 8 times less work. It's a compile-time table, so it costs nothing in the loop.

> **"How do you know the solutions are optimal?"**
> The tests compare against an independent brute-force table that doesn't prune, and one test solves all 3,502 positions within three moves. Every solution is also replayed on the cube before it's returned.

> **"Where did you use design patterns?"**
> The solvers use the template method pattern: the base class does the timing and verifying, and each algorithm fills in one private virtual function. A factory picks the algorithm at run time. Inside, everything is a template over the cube model, so the hot loop has no virtual calls.

> **"Why not just use A\*?"**
> A* needs a heuristic, and it stores positions like BFS does. IDA*, iterative deepening with a heuristic, keeps IDDFS's tiny memory. That's Level 8, once the pattern databases exist.

## 9. Files in this level

| File | Purpose |
|---|---|
| `cubecore/include/cubecore/search/move_pruning.hpp` | `canFollow`, `movesAfter` |
| `cubecore/include/cubecore/search/search_types.hpp`, `src/search/search_types.cpp` | `SearchLimits`, `SearchBudget`, `SolveStatus`, `Solution` |
| `cubecore/include/cubecore/search/solver.hpp` | the `CubeModel` concept and `Solver<Cube>` |
| `cubecore/include/cubecore/search/bfs_solver.hpp` | BFS (Level 5 moved its bookkeeping into `breadth_first_tree.hpp`) |
| `cubecore/include/cubecore/search/depth_first_search.hpp` | the recursion shared by DFS and IDDFS |
| `cubecore/include/cubecore/search/dfs_solver.hpp`, `iddfs_solver.hpp` | DFS, IDDFS |
| `cubecore/include/cubecore/search/solver_factory.hpp` | `Algorithm`, `makeSolver` |
| `apps/cubesolver/main.cpp` | `solve` subcommand, Ctrl-C |
| `tests/search/*`, `tests/support/true_distance.*` | tests and the answer key |
| `cmake/TargetDefaults.cmake` | one more warning |
| `CMakePresets.json` | tests run in parallel |
