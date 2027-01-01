# Technical Decisions, Blockers & Risks

Updated **2027-01-01**. Each decision has a recommendation. Items marked **⚠ Needs approval** are ones I won't act on without your explicit yes.

## 1. Blockers

| ID | Blocker | Status |
|---|---|---|
| B-1 | **The macOS 27 SDK can't be linked.** Command Line Tools 26.6 (`ld-1267`) are installed next to a newer `MacOSX27.0.sdk`, which `xcrun` picks by default. That SDK's `.tbd` files list an `arm64e.x1` architecture the linker doesn't know, so every link fails with `tapi error: malformed file … unknown architecture`. | **Handled automatically since Level 1.** `cmake/AppleSdkCheck.cmake` links a test program before `project()`; if the default SDK fails, it picks the newest SDK that links (26.5 here) and caches it. Nothing to set by hand. Real fix: update the Command Line Tools to 27 once Software Update offers them (not listed as of 2026-11-21); the check then does nothing. Plain `clang++` in a terminal still needs `SDKROOT=/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk`. |

## 2. Decisions

### D-01 · Language standard — **C++20** ✅
C++20 gives `<bit>` (`std::rotl`, `std::popcount`, `std::countr_zero`), concepts (to constrain `Solver<Cube>`), `std::span` and `std::jthread`. C++23 would add little here, and Apple's libc++ doesn't have all of it yet.

### D-02 · Build system — **CMake + Ninja + presets** ✅
CMake is what most C++ jobs use, CLion and VS Code both read it, and Emscripten (Level 10) supports it through `emcmake`. Presets keep the build commands short and the same everywhere.

### D-03 · IDE — **VS Code** (clangd + CMake Tools + CodeLLDB) ✅
Already installed. clangd (rather than Microsoft's C/C++ IntelliSense) gives the same diagnostics as clang-tidy. CLion remains an option.

### D-04 · Cube models — several representations behind one abstract class ✅
- `RubiksCube` is an abstract base with virtual moves. It's used for readability, the CLI and tests.
- Solvers are **templates** over the concrete model (`Solver<RubiksCubeBitboard>`), so the hot loop never makes a virtual call and moves can be inlined. **Measured in Level 3:** dropping the virtual call gains nothing by itself, because the compiler doesn't inline an 18-case `apply`. The gain (about 20%) comes when the move is a compile-time constant too, which templates make possible. This is the main OOP-vs-performance trade-off to talk about in interviews: the interface stays polymorphic, and the search loop uses compile-time polymorphism.
- The sticker models (3D array, 1D array, bitboard) show how the encodings compare. The cubie model (Level 6) exists because pattern databases need a fast index for each state.

### D-05 · Making depth 8 under 3 s true ✅
- Positions at an exact distance from solved (counting half turns): d6 7.6M, d7 101M, **d8 1.33 billion**. Plain BFS can't store depth 8 in 16 GB, so the BFS claim is met with **bidirectional BFS** (about 43k states on each side at depth 4).
- DFS/IDDFS at depth 8 visit up to about 1.4 billion nodes even with move pruning. One core makes about 0.4 billion bitboard child nodes per second ([measured in Level 3](BENCHMARKS.md)), and searching everything within 8 moves (1.48 billion nodes) took DFS [5.7 s on one core](BENCHMARKS.md). We therefore **split the search across the 10 cores**.
- Plain BFS is still built and benchmarked to show where it runs out of memory.
- **Result (Level 5): met.** On 100 scrambles exactly 8 moves deep, the slowest solve took 6.0 ms with bidirectional BFS, 1,252 ms with DFS and 1,593 ms with IDDFS on 10 threads. On the resume, say "bidirectional BFS" and "multithreaded": plain BFS can't reach depth 8, and one thread needs up to about 6 s.

### D-13 · Threads return the single-thread answer ✅ (Level 5)
The work is split into numbered tasks, and the lowest-numbered solution wins, not the first one found. That costs about a millisecond and makes every result repeatable. Only node counts vary between runs.

### D-06 · Pattern databases ✅
Korf's 1997 setup: the corner PDB plus two 6-edge PDBs, h = max of the three. That uses about 82 MB on disk, and building them takes minutes. Depth 13 should then take milliseconds, so the "under 10 s" claim has a large margin. 7-edge PDBs (2 × 255 MB) are optional.

### D-09 · Pinned tool and library versions ✅ (Level 1)
| What | Version | Pinned by |
|---|---|---|
| CLI11 / GoogleTest / Google Benchmark | 2.7.2 / 1.18.0 / 1.10.0 | release tarball + SHA-256 in `cmake/Dependencies.cmake` |
| clang-format / clang-tidy in CI | 23.1.3 | `pip install` in `ci.yml`; same major as local Homebrew LLVM 23 so formatting matches |
| GitHub Actions | checkout v7, setup-python v7, upload-artifact v7 | major tags |

Upgrades are deliberate: bump the version and the hash, and the level doc says why.

### D-10 · Coverage gate from day one ✅ (Level 1)
The plan first said the 85% gate would arrive in Level 11. It's enforced from Level 1 instead: holding a gate from the start is easy, and raising coverage later is hard.

### D-07 · GitHub repository ✅ (created in Level 1)
- A public repo named `rubiks-cube-solver` under your account, so your resume can link to it.
- PDB files and build output are **never committed** (they're in `.gitignore`); CI rebuilds what it needs.

### D-11 · Bitboard layout: 8 bits per sticker, clockwise, no centres ✅ (Level 3)
- **8 bits, not 3.** Eight stickers fill a 64-bit word exactly, so the hardware rotate wraps in the right place. A 3-bit layout would be smaller, but there's no 24-bit rotate.
- **Clockwise order, not row by row.** A turn is one rotation, every side is three consecutive bytes, and no side has to be reversed.
- **Centres are implied.** So a centre can't be painted another colour, and that rule now applies to every model.
- The object is 56 bytes (48 + a vtable pointer). A search that stores many states can store `state()`, the 48-byte array.

### D-12 · Search: cancel with an atomic flag, cap BFS's memory ✅ (Level 4)
- **`std::atomic<bool>`, not `std::stop_token`.** Ctrl-C has to be able to stop a search. A signal handler may write a lock-free atomic but may not call `request_stop()`. Level 5's threads can share the same flag.
- **BFS stops at 10 million stored positions by default** (about 1 GB). That covers everything within 6 moves. Distance 7 would need over 12 GB.

### D-08 · Web demo hosting (Level 10)  ⚠ Needs approval at Level 10
GitHub Pages, deployed from CI. No backend and no running cost.

## 3. Risks

| ID | Risk | Mitigation |
|---|---|---|
| R-1 | Benchmarks on this Mac don't reproduce the resume numbers | **Depth 8 confirmed in Level 5**; depth 13 still open. Measure in Levels 5 and 8; adjust the resume wording to the measured numbers (Level 11) |
| R-2 | Bitboard side-strip masks are easy to get subtly wrong | The 3D-array model is the reference; property tests compare every model after random sequences |
| R-3 | Building the PDBs is slow or uses too much RAM | 4-bit storage; build level by level over the index instead of keeping a queue; multithreaded; progress output |
| R-4 | Data races in the multithreaded search | Build `tsan` presets; read-only shared PDBs; per-thread cube copies; atomics only for found/node counts |
| R-5 | Large PDBs in the browser | Web demo uses Kociemba (small tables) + IDDFS; Korf's IDA* is CLI-only |
