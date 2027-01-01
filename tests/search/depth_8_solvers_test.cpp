// The two ways Level 5 gets to depth 8: searching from both ends, and searching on every core.

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <gtest/gtest.h>
#include <span>
#include <string_view>
#include <thread>
#include <vector>

#include "../support/true_distance.hpp"
#include "cubecore/model/face.hpp"
#include "cubecore/model/move.hpp"
#include "cubecore/model/rubiks_cube.hpp"
#include "cubecore/model/rubiks_cube_bitboard.hpp"
#include "cubecore/notation/notation.hpp"
#include "cubecore/notation/scramble.hpp"
#include "cubecore/search/bidirectional_bfs_solver.hpp"
#include "cubecore/search/dfs_solver.hpp"
#include "cubecore/search/iddfs_solver.hpp"
#include "cubecore/search/parallel_depth_first_search.hpp"
#include "cubecore/search/scramble_set.hpp"
#include "cubecore/search/search_types.hpp"

namespace {

using Cube = cubecore::RubiksCubeBitboard;
using Bidirectional = cubecore::BidirectionalBfsSolver<Cube>;
using Dfs = cubecore::DfsSolver<Cube>;
using Iddfs = cubecore::IddfsSolver<Cube>;
using cubecore::Move;
using cubecore::Solution;
using cubecore::SolveStatus;

constexpr unsigned kThreads = 4;
constexpr std::string_view kSuperflip = "U R2 F B R B2 R U2 L B2 R U' D' R2 F R' L B2 U2 F2";

Cube scrambled(std::string_view moves) {
    Cube cube;
    cube.applyMoves(cubecore::parseMoves(moves));
    return cube;
}

Cube randomCube(std::size_t length, std::uint64_t seed) {
    Cube cube;
    cube.applyMoves(cubecore::randomScramble(length, seed));
    return cube;
}

// ---------------------------------------------------------------- bidirectional BFS

TEST(BidirectionalBfs, FindsSolutionsAsShortAsIddfs) {
    // Shorter scrambles are checked against the brute-force table in solver_test.cpp.
    for (std::uint64_t seed = 1; seed <= 3; ++seed) {
        const Cube cube = randomCube(6, seed);
        const Solution expected = Iddfs{kThreads}.solve(cube);
        const Solution actual = Bidirectional{}.solve(cube);
        ASSERT_TRUE(actual.solved()) << "seed " << seed;
        EXPECT_EQ(actual.moves.size(), expected.moves.size()) << "seed " << seed;
    }
}

TEST(BidirectionalBfs, DepthEightIsFourMovesFromEachSide) {
    // Every position within 4 moves of each end, and nothing more: 2 x 46,741.
    const Solution solution = Bidirectional{}.solve(scrambled(kSuperflip), {.maxDepth = 8});
    EXPECT_EQ(solution.status, SolveStatus::NotFound);
    EXPECT_EQ(solution.storedPositions, 2U * 46'741U);
}

TEST(BidirectionalBfs, RespectsAnOddDepthLimit) {
    const Cube cube = scrambled("R U F D' L");
    ASSERT_EQ(cubetest::trueDistance(cube), 5U);
    EXPECT_EQ(Bidirectional{}.solve(cube, {.maxDepth = 4}).status, SolveStatus::NotFound);
    EXPECT_EQ(Bidirectional{}.solve(cube, {.maxDepth = 5}).moves.size(), 5U);
}

TEST(BidirectionalBfs, StopsAtTheMemoryLimit) {
    const Solution solution =
        Bidirectional{}.solve(scrambled(kSuperflip), {.maxStoredPositions = 1000});
    EXPECT_EQ(solution.status, SolveStatus::MemoryLimit);
    EXPECT_EQ(solution.storedPositions, 1000U);
}

// ---------------------------------------------------------------- multithreaded DFS and IDDFS

/// Runs the threaded search even where the solvers would decide it's too small to be worth it.
/// Small searches are also the better test: tasks end, and threads get in each other's way, far
/// more often.
std::vector<Move> threadedDfs(const Cube& cube, std::size_t maxDepth) {
    cubecore::SearchBudget budget{{}};
    cubecore::ParallelDepthFirstSearch<Cube> search{budget, kThreads, /*serialDepth=*/0};
    EXPECT_EQ(search.run(cube, maxDepth), SolveStatus::Solved);
    return search.path();
}

TEST(ParallelSearch, GivesTheSameAnswerAsOneThread) {
    for (std::uint64_t seed = 1; seed <= 40; ++seed) {
        const Cube cube = randomCube(4, seed);
        EXPECT_EQ(threadedDfs(cube, 4), Dfs{1}.solve(cube, {.maxDepth = 4}).moves)
            << "seed " << seed;
    }
}

TEST(ParallelSearch, GivesTheSameAnswerWhenThereAreManySolutions) {
    // With room to spare, some cubes have several solutions within the limit. Which one DFS
    // returns depends on the order, and that mustn't depend on which thread gets there first. The
    // short scrambles are solved before the search has even been split between the threads.
    constexpr std::array<std::string_view, 5> kScrambles{"D2 L2 R2", "R2 L2 U2 D2", "B", "R U", ""};
    for (const std::string_view scramble : kScrambles) {
        const Cube cube = scrambled(scramble);
        const auto expected = Dfs{1}.solve(cube, {.maxDepth = 5}).moves;
        for (int repeat = 0; repeat < 10; ++repeat) {
            ASSERT_EQ(threadedDfs(cube, 5), expected) << scramble;
        }
    }
}

/// A stand-in for a cube with exactly two solutions, U R U R and U R U2 R, which the search
/// reaches in its first and second task. Looking at the first one is slow, so the second is always
/// found while the first is still being searched. On a real cube that timing is rare luck, and a
/// test that relies on luck proves nothing.
class TwoSolutionsCube final : public cubecore::RubiksCube {
public:
    static constexpr std::array kEarly{Move::U, Move::R, Move::U, Move::R};
    static constexpr std::array kLate{Move::U, Move::R, Move::U2, Move::R};

    [[nodiscard]] cubecore::Color getColor(cubecore::Face /*face*/, std::size_t /*row*/,
                                           std::size_t /*col*/) const override {
        return cubecore::Color::White;
    }
    void setColor(cubecore::Face /*face*/, std::size_t /*row*/, std::size_t /*col*/,
                  cubecore::Color /*color*/) override {}
    void apply(Move move) override { moves_.push_back(move); }

    [[nodiscard]] bool isSolved() const override {
        if (moves_.size() == 3 && std::ranges::equal(moves_, std::span{kEarly}.first(3))) {
            std::this_thread::sleep_for(std::chrono::milliseconds{100});
        }
        return std::ranges::equal(moves_, kEarly) || std::ranges::equal(moves_, kLate);
    }

    [[nodiscard]] std::size_t hash() const noexcept { return moves_.size(); }
    [[maybe_unused]] friend bool operator==(const TwoSolutionsCube& a, const TwoSolutionsCube& b) {
        return a.moves_ == b.moves_;
    }

private:
    std::vector<Move> moves_;
};

}  // namespace

template <>
struct std::hash<TwoSolutionsCube> {
    std::size_t operator()(const TwoSolutionsCube& cube) const noexcept { return cube.hash(); }
};

namespace {

TEST(ParallelSearch, PrefersTheEarlierSolutionEvenIfItIsFoundLater) {
    cubecore::SearchBudget budget{{}};
    cubecore::ParallelDepthFirstSearch<TwoSolutionsCube> search{budget, kThreads,
                                                                /*serialDepth=*/0};
    ASSERT_EQ(search.run({}, 4), SolveStatus::Solved);
    EXPECT_TRUE(std::ranges::equal(search.path(), TwoSolutionsCube::kEarly))
        << cubecore::formatMoves(search.path());
}

TEST(ParallelSearch, SolversUseItFromDepthSix) {
    const Cube cube = randomCube(6, 1);
    EXPECT_EQ(Dfs{kThreads}.solve(cube, {.maxDepth = 6}).moves,
              Dfs{1}.solve(cube, {.maxDepth = 6}).moves);
    EXPECT_EQ(Iddfs{kThreads}.solve(cube).moves, Iddfs{1}.solve(cube).moves);
}

TEST(ParallelSearch, VisitsEveryNodeExactlyOnce) {
    // 18 + 243 + 3240 + 43254 + 577368 + 7706988: the same as one thread, so no task is skipped
    // or searched twice.
    const Cube cube = scrambled(kSuperflip);
    const Solution solution = Dfs{kThreads}.solve(cube, {.maxDepth = 6});
    EXPECT_EQ(solution.status, SolveStatus::NotFound);
    EXPECT_EQ(solution.nodes, 8'331'111U);
}

TEST(ParallelSearch, StopsAtTheNodeLimit) {
    const Cube cube = scrambled(kSuperflip);
    const Solution solution = Dfs{kThreads}.solve(cube, {.maxNodes = 1'000'000});
    EXPECT_EQ(solution.status, SolveStatus::NodeLimit);
    EXPECT_LE(solution.nodes, 1'000'000U);
    EXPECT_GT(solution.nodes, 1'000'000U - kThreads * 4096U);
}

TEST(ParallelSearch, CanHitTheNodeLimitBeforeTheThreadsStart) {
    const Solution solution = Dfs{kThreads}.solve(scrambled(kSuperflip), {.maxNodes = 100});
    EXPECT_EQ(solution.status, SolveStatus::NodeLimit);
    EXPECT_EQ(solution.nodes, 100U);
}

TEST(ParallelSearch, CanBeCancelledFromAnotherThread) {
    std::atomic<bool> cancel{false};
    const std::jthread canceller{[&cancel] {
        std::this_thread::sleep_for(std::chrono::milliseconds{50});
        cancel = true;
    }};
    const Solution solution = Dfs{kThreads}.solve(scrambled(kSuperflip), {.cancel = &cancel});
    EXPECT_EQ(solution.status, SolveStatus::Cancelled);
}

// ---------------------------------------------------------------- the benchmark's scrambles

TEST(ScramblesAtDistance, AreExactlyThatFarFromSolved) {
    const auto scrambles = cubecore::scramblesAtDistance(4, 30);
    ASSERT_EQ(scrambles.size(), 30U);
    std::uint64_t previousSeed = 0;
    for (const auto& [seed, moves] : scrambles) {
        EXPECT_GT(seed, previousSeed);
        previousSeed = seed;
        EXPECT_EQ(moves, cubecore::randomScramble(4, seed));
        Cube cube;
        cube.applyMoves(moves);
        EXPECT_EQ(cubetest::trueDistance(cube), 4U) << "seed " << seed;
    }
}

}  // namespace
