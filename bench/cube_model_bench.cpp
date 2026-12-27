// How fast each cube model does the things a search does to it: make a node's children, turn
// faces, compare, hash, and check for solved. Results: docs/BENCHMARKS.md.

#include <benchmark/benchmark.h>
#include <cstddef>
#include <functional>
#include <iterator>
#include <vector>

#include "cubecore/model/move.hpp"
#include "cubecore/model/rubiks_cube.hpp"
#include "cubecore/model/rubiks_cube_1d_array.hpp"
#include "cubecore/model/rubiks_cube_3d_array.hpp"
#include "cubecore/model/rubiks_cube_bitboard.hpp"
#include "cubecore/notation/scramble.hpp"

namespace {

using cubecore::Move;
using cubecore::RubiksCube1dArray;
using cubecore::RubiksCube3dArray;
using cubecore::RubiksCubeBitboard;

template <typename Cube>
void reportSize(benchmark::State& state) {
    state.counters["sticker_bytes"] = static_cast<double>(sizeof(typename Cube::State));
    state.counters["sizeof"] = static_cast<double>(sizeof(Cube));
}

/// What a search does at every node: for each of the 18 moves, copy the cube and turn the copy.
/// The moves always come in the same order, so the CPU predicts the branches inside apply().
template <typename Cube>
void BM_ExpandNode(benchmark::State& state) {
    Cube parent;
    parent.applyMoves(cubecore::randomScramble(20, 2));
    for (auto _ : state) {
        for (const Move move : cubecore::kAllMoves) {
            Cube child = parent;
            child.apply(move);
            benchmark::DoNotOptimize(child);
        }
    }
    state.SetItemsProcessed(state.iterations() * std::ssize(cubecore::kAllMoves));
    reportSize<Cube>(state);
}

/// The same work through the RubiksCube interface, to see what virtual calls cost.
template <typename Cube>
void BM_ExpandNodeVirtual(benchmark::State& state) {
    Cube parent;
    parent.applyMoves(cubecore::randomScramble(20, 2));
    for (auto _ : state) {
        for (const Move move : cubecore::kAllMoves) {
            Cube child = parent;
            cubecore::RubiksCube* base = &child;
            benchmark::DoNotOptimize(base);  // hides the concrete type, so the call stays virtual
            base->apply(move);
            benchmark::DoNotOptimize(child);
        }
    }
    state.SetItemsProcessed(state.iterations() * std::ssize(cubecore::kAllMoves));
}

/// A long random walk, the worst case for models that branch on the move. The sequence has to be
/// long: with 1024 moves the CPU's branch predictor (Apple M5) learns it by heart, and the
/// bitboard looks almost twice as fast as it does here.
template <typename Cube>
void BM_RandomWalk(benchmark::State& state) {
    static const std::vector<Move> kMoves = cubecore::randomScramble(65'536, 1);
    Cube cube;
    for (auto _ : state) {
        for (const Move move : kMoves) {
            cube.apply(move);
        }
        benchmark::DoNotOptimize(cube);
    }
    state.SetItemsProcessed(state.iterations() * std::ssize(kMoves));
}

/// On a solved cube, the slowest case: nothing can stop the check early.
template <typename Cube>
void BM_IsSolved(benchmark::State& state) {
    Cube cube;
    for (auto _ : state) {
        benchmark::DoNotOptimize(cube);
        benchmark::DoNotOptimize(cube.isSolved());
    }
    state.SetItemsProcessed(state.iterations());
}

/// Two equal cubes, again the slowest case.
template <typename Cube>
void BM_Equal(benchmark::State& state) {
    Cube a;
    a.applyMoves(cubecore::randomScramble(20, 3));
    Cube b = a;
    for (auto _ : state) {
        benchmark::DoNotOptimize(a);
        benchmark::DoNotOptimize(b);
        benchmark::DoNotOptimize(a == b);
    }
    state.SetItemsProcessed(state.iterations());
}

template <typename Cube>
void BM_Hash(benchmark::State& state) {
    Cube cube;
    cube.applyMoves(cubecore::randomScramble(20, 4));
    for (auto _ : state) {
        benchmark::DoNotOptimize(cube);
        benchmark::DoNotOptimize(std::hash<Cube>{}(cube));
    }
    state.SetItemsProcessed(state.iterations());
}

BENCHMARK(BM_ExpandNode<RubiksCube3dArray>);
BENCHMARK(BM_ExpandNode<RubiksCube1dArray>);
BENCHMARK(BM_ExpandNode<RubiksCubeBitboard>);
BENCHMARK(BM_ExpandNodeVirtual<RubiksCube3dArray>);
BENCHMARK(BM_ExpandNodeVirtual<RubiksCube1dArray>);
BENCHMARK(BM_ExpandNodeVirtual<RubiksCubeBitboard>);
BENCHMARK(BM_RandomWalk<RubiksCube3dArray>);
BENCHMARK(BM_RandomWalk<RubiksCube1dArray>);
BENCHMARK(BM_RandomWalk<RubiksCubeBitboard>);
BENCHMARK(BM_IsSolved<RubiksCube3dArray>);
BENCHMARK(BM_IsSolved<RubiksCube1dArray>);
BENCHMARK(BM_IsSolved<RubiksCubeBitboard>);
BENCHMARK(BM_Equal<RubiksCube3dArray>);
BENCHMARK(BM_Equal<RubiksCube1dArray>);
BENCHMARK(BM_Equal<RubiksCubeBitboard>);
BENCHMARK(BM_Hash<RubiksCube3dArray>);
BENCHMARK(BM_Hash<RubiksCube1dArray>);
BENCHMARK(BM_Hash<RubiksCubeBitboard>);

}  // namespace
