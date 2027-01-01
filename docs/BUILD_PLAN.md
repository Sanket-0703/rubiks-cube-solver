# Build Plan — Level by Level

Updated **2027-01-01**.

Ground rules
- **Local first.** Everything builds and runs on this Mac (Apple M5, 10 cores, 16 GB). The only thing published is the web demo, in Level 10.
- **Level 0.** Nothing exists yet. A feature is `[x]` only once it's built, tested, benchmarked where it matters, and checked by you.
- **Every level ends with a Check** you run yourself, in the terminal or in the browser.
- **Tests as we go.** GoogleTest unit tests and property tests (e.g. any move done 4 times returns the cube to where it started, and every cube model agrees after any sequence) in every level. CI runs ASan/UBSan builds. A coverage gate of **85%+** on `cubecore` runs in CI from Level 1.
- **Numbers come from benchmarks.** The resume claims are checked by `bench/` on this Mac (median / p95 / worst case over a fixed set of seeded scrambles). If a measurement disagrees with the resume, the resume wording changes, not the benchmark.
- **One branch and one PR per level.** Each level starts on a fresh branch from `main` named `level-N-<topic>` and goes up as a draft PR so CI runs. You review and merge it.
- **Every level ends with its own explainer.** `docs/levels/LEVEL_N.md` walks through every class and function built in that level and why it was built that way, and ends with "Explain it in an interview".
- **Learn the IDE on the way.** VS Code with clangd, CMake Tools and CodeLLDB. Each level adds the IDE skills it needs to [IDE_GUIDE.md](IDE_GUIDE.md).

## Tech stack

| Layer | Stack |
|---|---|
| Language | C++20 (Apple clang 21 locally; clang + gcc on Linux in CI) |
| Build | CMake 4 + Ninja, `CMakePresets.json` (debug / release / asan / coverage) |
| Libraries | GoogleTest, Google Benchmark, CLI11. Fetched with CMake `FetchContent` at pinned versions |
| Quality | clang-format, clang-tidy (Homebrew LLVM 23), llvm-cov coverage, GitHub Actions on macOS and Ubuntu |
| Web demo | Emscripten (WebAssembly) + React + TypeScript (Vite) + three.js, on GitHub Pages |
| IDE | VS Code + clangd + CMake Tools + CodeLLDB |

## Target layout

```
rubiks-cube-solver/
├── CMakeLists.txt, CMakePresets.json
├── cubecore/                    the library — all the real code
│   ├── include/cubecore/
│   │   ├── model/   RubiksCube (abstract), RubiksCube3dArray, RubiksCube1dArray,
│   │   │            RubiksCubeBitboard, CubieCube, Move, Face, Color
│   │   ├── notation/  "R U R' U2" parser/printer, seeded scramble generator
│   │   ├── search/    Solver<Cube> + BFS, DFS, IDDFS, BidirectionalBFS, IDAStar, (TwoPhase)
│   │   └── pdb/       permutation ranking, NibbleArray, PatternDatabase (corner, edge)
│   └── src/
├── apps/cubesolver/             CLI: solve, scramble, bench, build-pdb, show
├── tests/                       GoogleTest
├── bench/                       Google Benchmark + resume-claim harness (CSV out)
├── web/                         Level 10: WASM bindings + React/three.js demo
└── docs/                        this plan, decisions, IDE guide, level docs, BENCHMARKS.md
```

Resume claims and where each gets built:

| Resume claim | Level |
|---|---|
| 3x3 state space modelled in OOP C++ | 2 (abstract `RubiksCube` + 3D array), 3, 6 |
| Bitwise, compact array encodings | 3 (1D array, bitboard), 6 (cubie model, ranking with bit operations), 7 (4-bit nibble arrays) |
| BFS, DFS and IDDFS solvers | 4 |
| Depth 8 in under 3 s | 5 (bidirectional BFS, multithreaded IDDFS, measured) |
| Corner/edge pattern-database heuristics | 6, 7 |
| Korf's IDA*, depth 13 in under 10 s | 8 (measured) |

Extra features beyond the resume: bidirectional BFS, multithreaded search, a CLI, seeded scrambles, PDB files with checksums, a Kociemba two-phase solver (Level 9), and a WebAssembly 3D demo (Level 10).

Legend: `[x]` done · `[ ]` to do

---

## Level 0 — Development environment ✅ (IDE setup is yours to do)

- [x] Project folder `~/rubiks-cube-solver`
- [x] Homebrew: CMake 4.5.0, Ninja 1.13.2, LLVM 23.1.5 (keg-only: used for `clang-format` / `clang-tidy`; Apple clang 21 stays the compiler)
- [x] Apple clang 21 builds a C++20 program (`<bit>`, `std::rotl`, `std::popcount`, threads) with Release and with ASan + UBSan
- [x] SDK workaround — see [B-1](TECHNICAL_DECISIONS.md#1-blockers): builds use `SDKROOT=…/MacOSX.sdk` (26.5)
- [x] `gh` signed in
- [x] Plan docs: this file, [TECHNICAL_DECISIONS.md](TECHNICAL_DECISIONS.md), [IDE_GUIDE.md](IDE_GUIDE.md)
- [x] Git repository on `main` with `.gitignore`
- [x] GitHub repository (public): [Sanket-0703/rubiks-cube-solver](https://github.com/Sanket-0703/rubiks-cube-solver)
- [ ] IDE: install VS Code extensions and the `code` command ([IDE_GUIDE.md](IDE_GUIDE.md), Level 0)

**Check:** `cmake --version`, `ninja --version`, `$(brew --prefix llvm)/bin/clang-tidy --version` all print versions; the smoke test prints `hw threads: 10`. ✅

## Level 1 — Project skeleton + CI ✅ merged (IDE exercises are yours to do)

- [x] `CMakeLists.txt` for `cubecore` (static library), `cubesolver` (CLI), `tests`, `bench`; strict warnings (`-Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion -Wold-style-cast …`) as errors on our targets only
- [x] `CMakePresets.json`: `debug`, `release` (`-O3` + LTO), `asan` (ASan + UBSan), `tsan`, `coverage`, plus workflow presets (`cmake --workflow --preset debug`)
- [x] Blocker B-1 handled by CMake itself (`cmake/AppleSdkCheck.cmake`): no more `SDKROOT` by hand
- [x] CLI11 2.7.2, GoogleTest 1.18.0, Google Benchmark 1.10.0 via `FetchContent`, pinned to release tarballs with SHA-256 checks
- [x] `.clang-format`, `.clang-tidy` (with naming rules), `.clangd`, `.editorconfig`, `.vscode/` settings; `scripts/format.sh`, `scripts/tidy.sh`, `scripts/coverage.sh`
- [x] `cubecore::BuildInfo` + `isBenchmarkBuild()`; `cubesolver --version` and `cubesolver info`
- [x] 5 unit tests + 3 CLI smoke tests; passing in debug, release, asan, tsan and coverage builds; 0 warnings; clang-tidy clean
- [x] Coverage gate **85% of `cubecore` lines from day one** (now 100%)
- [x] First benchmark: one face turn takes 1.49 ns as a byte array and 0.29 ns as a bitboard (`std::rotl`)
- [x] GitHub Actions: macOS AppleClang (debug, asan, release) · Ubuntu gcc-14 (debug, asan) · Ubuntu clang-18 (debug, release) · clang-format · clang-tidy · coverage; `actionlint` clean
- [x] Level doc: [LEVEL_1.md](levels/LEVEL_1.md)
- [x] GitHub repo + PR, CI green
- [ ] IDE: configure with CMake Tools, run a test from the Testing panel, clangd navigation ([IDE_GUIDE.md](IDE_GUIDE.md), Level 1)

**Check:** `cmake --workflow --preset debug` green locally ✅, and green in CI ✅.

## Level 2 — Cube model (OOP) ✅ merged (IDE exercises and the real-cube check are yours to do)

- [x] `Face` in URFDLB order (opposite = +3 mod 6), `Color` (W R G Y O B, Western scheme), `Move`: the 18 face turns with `face()`, `quarterTurns()`, `makeMove()`, `inverse()`, all `constexpr`
- [x] Abstract `RubiksCube`: pure virtual `getColor` / `setColor` / `apply(Move)`; `applyMoves`, `isSolved` (overridable), `centerColor`; protected copy operations against slicing
- [x] `RubiksCube3dArray` (`std::array<FaceGrid, 6>`, 54 bytes, `final`): the reference model with all six turns written out by hand
- [x] Facelet strings (Kociemba format, URFDLB): `toFaceletString` / `loadFaceletString` with validation
- [x] Notation: `parseMoves` (accepts `RUR'U'`, `’`, `U2'`; explains wide/slice/rotation moves; errors carry a position), `formatMoves`, `invertMoves`
- [x] Seeded scrambles that are identical on every platform: `SplitMix64` (checked against the reference implementation) + `randomScramble` (no same face twice, no X Y X with opposite faces)
- [x] Net renderer: plain letters or 256-colour ANSI; CLI `--color auto|always|never` honours `isatty` and `NO_COLOR`
- [x] CLI: `cubesolver show --scramble … [--facelets]`, `cubesolver scramble [--length N] [--seed S]`; notation errors drawn with a caret
- [x] Tests: 73 (64 GoogleTest + 9 CLI). Typed tests ready for the Level 3 models. Algebra (X⁴, X·X⁻¹, X2 = X·X, opposite faces commute), real-cube facts (orders 6 / 105 / 63, checkerboard, superflip), each face by hand, and **a 3D-geometry reference model** that must match all 18 moves and 200 random sequences
- [x] Passing in debug, release, asan, tsan on macOS and gcc-14 / clang-18 on Linux (Docker rehearsal); clang-tidy clean; coverage 100% of lines, 94% of branches
- [x] Level doc: [LEVEL_2.md](levels/LEVEL_2.md)
- [x] PR, CI green
- [ ] IDE: debugging with CodeLLDB ([IDE_GUIDE.md](IDE_GUIDE.md), Level 2)

**Check:** hold a solved cube with white on top and green in front, do `R U R' U'`, and compare it with `cubesolver show --scramble "R U R' U'"`.

## Level 3 — Compact encodings ✅ merged (IDE exercises are yours to do)

- [x] `RubiksCube1dArray` (54 bytes, index = face·9 + row·3 + col): every move is a table of five 4-cycles, built at compile time
- [x] `RubiksCubeBitboard`: 6 × `uint64_t`, 8 stickers × 8 bits per face (centres implied). A face's own turn is `std::rotl` by 16 bits; each side moves with one rotation and one mask, with no reversed strips
- [x] `operator==`, `hash()` and `std::hash` for each model
- [x] Centre rule for every model: centres are fixed, and `loadFaceletString` rejects a wrong one
- [x] Property test: 10,000 random seeded sequences → all three models show the same colours
- [x] Position counts: a small BFS over each model finds exactly 18 / 243 / 3,240 / 43,239 positions at distances 1–4
- [x] Benchmarks: [BENCHMARKS.md](BENCHMARKS.md). Expanding a node costs 2.49 ns per move on the bitboard, 6.00 ns on the 1D array and 6.79 ns on the 3D array
- [x] 137 tests passing in debug, release, asan and tsan on macOS; clang-tidy clean; 100% line coverage of `cubecore`
- [x] Level doc: [LEVEL_3.md](levels/LEVEL_3.md)
- [x] PR, CI green
- [ ] IDE: reading bits and memory in the debugger ([IDE_GUIDE.md](IDE_GUIDE.md), Level 3)

**Check:** benchmarks show the bitboard as the fastest model ✅, and the cross-model property test passes under ASan ✅. Run both yourself with the commands in [BENCHMARKS.md](BENCHMARKS.md) and `cmake --workflow --preset asan`.

## Level 4 — Uninformed search: BFS, DFS, IDDFS ✅ merged (IDE exercises are yours to do)

- [x] `Solver<Cube>` interface: `solve(cube, limits) → Solution{status, moves, nodes, storedPositions, elapsed}`, with depth, node and memory limits and cancellation. Every solution is replayed on the cube before it's returned
- [x] Move pruning: never the same face twice in a row, and opposite faces in one fixed order (branching factor 18 → ~13.35), as a compile-time table
- [x] `BfsSolver` (one map: position → the move that reached it), `DfsSolver` (depth-limited), `IddfsSolver`
- [x] Each solver is a template over the cube model (`CubeModel` concept), so the same algorithm runs on every model
- [x] CLI: `cubesolver solve --algo bfs|dfs|iddfs [--model bitboard|1d|3d] [--max-depth N] [--max-nodes N] --scramble "…"`; Ctrl-C stops cleanly and reports progress
- [x] Tests: 207 (188 GoogleTest + 19 CLI). Shortest solutions for seeded scrambles of up to 5 moves on all 9 solver × model pairs, checked against an independent brute-force table; all 3,502 positions within 3 moves solved optimally
- [x] Measured: everything within 6 moves takes BFS 2.1 s and 961 MB, IDDFS 34 ms and 2 MB; DFS covers depth 8 in 5.7 s on one core
- [x] Level doc: [LEVEL_4.md](levels/LEVEL_4.md)
- [x] PR, CI green
- [ ] IDE: debugging recursion ([IDE_GUIDE.md](IDE_GUIDE.md), Level 4)

**Check:** solve a depth-5 scramble with each algorithm and compare node counts: `cubesolver solve --algo bfs -s "R U F D' L"`, then `dfs` and `iddfs`.

## Level 5 — Depth 8, fast (resume claim #1) ✅ locally (PR + CI pending; IDE exercises are yours to do)

- [x] `BidirectionalBfsSolver`: searches outward from the scramble and from solved and meets in the middle (depth 8 = 4 + 4, 93,000 positions). Shares `BreadthFirstTree` with `BfsSolver`
- [x] Multithreaded DFS and IDDFS (`ParallelDepthFirstSearch`): 3,240 tasks shared between `std::jthread`s, with the same answer as one thread
- [x] Memory limits known: plain BFS stops at distance 7; two-way BFS covers 11 moves within its 10-million cap and stops at 12
- [x] `cubesolver bench --claim depth8 [--count N] [--threads N] [--csv FILE]`: 100 seeded scrambles, each verified to be exactly 8 moves from solved → [depth8.csv](benchmarks/depth8.csv) and a table in [BENCHMARKS.md](BENCHMARKS.md)
- [x] **Claim met.** Slowest of 100: two-way BFS 6.0 ms, DFS 1,252 ms, IDDFS 1,593 ms (10 threads)
- [x] Tests: 242 (220 GoogleTest + 22 CLI), including one that forces the thread timing that could change the answer; clean under ThreadSanitizer
- [x] Level doc: [LEVEL_5.md](levels/LEVEL_5.md)
- [ ] Draft PR, CI green
- [ ] IDE: threads and profiling ([IDE_GUIDE.md](IDE_GUIDE.md), Level 5)

**Check:** `cubesolver bench --claim depth8` reports median / p95 / max under 3 s for BFS (bidirectional), DFS and IDDFS.

## Level 6 — Cubie model + indexing

- [ ] `CubieCube`: corner permutation + orientation (8 × mod 3), edge permutation + orientation (12 × mod 2), moves as permutation tables
- [ ] Conversion between sticker models and the cubie model (with checks that the cube is solvable: parity, twist, flip)
- [ ] Permutation ranking (Lehmer code) in O(n) using a bitmask + `std::popcount`
- [ ] `NibbleArray`: 2 values per byte
- [ ] Tests: rank → unrank round trip for every permutation, conversion round trips
- [ ] Level doc

**Check:** a tool prints the corner index for solved = 0 and that rank/unrank round-trips all 40,320 corner permutations.

## Level 7 — Pattern databases

- [ ] Corner PDB: 8!·3⁷ = 88,179,840 states → 42 MB at 4 bits; max depth 11
- [ ] Two 6-edge PDBs: 12!/6!·2⁶ = 42,577,920 states each → 20 MB each
- [ ] Built by BFS over the index (multithreaded, level by level), with progress output
- [ ] File format: header (magic, version, kind, size) + data + checksum; `cubesolver build-pdb`; `mmap` loading
- [ ] Tests: depth counts per level match the known published distribution for the corner PDB
- [ ] Level doc

**Check:** `cubesolver build-pdb --all` finishes in a few minutes, and loading the files is near-instant afterwards.

## Level 8 — Korf's IDA* (resume claim #2)

- [ ] `IDAStarSolver`: f = g + h with h = max(corner, edge A, edge B), threshold raised to the smallest f that went over it
- [ ] Optimisations: move pruning, inline heuristic lookups, no allocation in the hot loop, optional root parallelism
- [ ] Optional: 7-edge PDBs (510M states, 255 MB each) for a stronger heuristic
- [ ] Benchmark: seeded depth-10…16 scrambles → median / p95 / max, nodes expanded, nodes/s
- [ ] Level doc

**Check:** `cubesolver bench --claim depth13` reports under 10 s (expected well under 1 s).

## Level 9 — ➕ Kociemba two-phase solver

- [ ] Phase 1 to the ⟨U, D, R2, L2, F2, B2⟩ subgroup, phase 2 to solved; coordinate move tables and pruning tables (a few MB)
- [ ] Solves any random state in about 20 moves within milliseconds
- [ ] Tests on 1,000 random-state scrambles
- [ ] Level doc

**Check:** scramble a real cube, type it in, and solve it with the printed moves.

## Level 10 — ➕ WebAssembly 3D demo

- [ ] `cubecore` compiled with Emscripten; bindings for apply / solve / scramble
- [ ] React + TS + three.js: animated 3D cube, scramble input or paint-the-stickers, pick an algorithm, play / step / reverse through the solution, see nodes and time
- [ ] Solving runs in a Web Worker; heavy PDBs stay CLI-only (Kociemba + IDDFS run in the browser)
- [ ] Deployed to GitHub Pages from CI
- [ ] Level doc

**Check:** open the Pages URL on your phone and solve a scramble.

## Level 11 — Hardening & polish

- [ ] Branch protection on `main`: every CI job required to merge
- [ ] README: architecture, benchmark tables/charts, how to reproduce the resume numbers
- [ ] Release workflow: macOS / Linux `cubesolver` binaries
- [ ] Final resume wording based on the measured numbers
- [ ] Level doc

**Check:** a fresh clone → one preset → all tests and benchmarks reproduce the README numbers.
