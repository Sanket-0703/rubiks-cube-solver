#include "cubecore/search/solver.hpp"

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <gtest/gtest.h>
#include <stdexcept>
#include <string_view>
#include <thread>
#include <unordered_set>
#include <vector>

#include "../support/true_distance.hpp"
#include "cubecore/model/move.hpp"
#include "cubecore/model/rubiks_cube_1d_array.hpp"
#include "cubecore/model/rubiks_cube_3d_array.hpp"
#include "cubecore/model/rubiks_cube_bitboard.hpp"
#include "cubecore/notation/notation.hpp"
#include "cubecore/notation/scramble.hpp"
#include "cubecore/search/bfs_solver.hpp"
#include "cubecore/search/bidirectional_bfs_solver.hpp"
#include "cubecore/search/dfs_solver.hpp"
#include "cubecore/search/iddfs_solver.hpp"
#include "cubecore/search/solver_factory.hpp"

namespace {

using cubecore::BfsSolver;
using cubecore::BidirectionalBfsSolver;
using cubecore::DfsSolver;
using cubecore::IddfsSolver;
using cubecore::Move;
using cubecore::parseMoves;
using cubecore::RubiksCube1dArray;
using cubecore::RubiksCube3dArray;
using cubecore::RubiksCubeBitboard;
using cubecore::SearchLimits;
using cubecore::Solution;
using cubecore::SolveStatus;

template <typename Cube>
Cube scrambled(const std::vector<Move>& moves) {
    Cube cube;
    cube.applyMoves(moves);
    return cube;
}

// ---------------------------------------------------------------- every solver on every model

template <typename Solver>
struct CubeOf;
template <template <typename> typename Solver, typename Cube>
struct CubeOf<Solver<Cube>> {
    using Type = Cube;
};

template <typename Solver>
class SolverTest : public ::testing::Test {
public:
    using Cube = CubeOf<Solver>::Type;
};

using Solvers = ::testing::Types<
    BfsSolver<RubiksCube3dArray>, BfsSolver<RubiksCube1dArray>, BfsSolver<RubiksCubeBitboard>,
    BidirectionalBfsSolver<RubiksCube3dArray>, BidirectionalBfsSolver<RubiksCube1dArray>,
    BidirectionalBfsSolver<RubiksCubeBitboard>, DfsSolver<RubiksCube3dArray>,
    DfsSolver<RubiksCube1dArray>, DfsSolver<RubiksCubeBitboard>, IddfsSolver<RubiksCube3dArray>,
    IddfsSolver<RubiksCube1dArray>, IddfsSolver<RubiksCubeBitboard>>;
TYPED_TEST_SUITE(SolverTest, Solvers);

TYPED_TEST(SolverTest, SolvedCubeNeedsNoMoves) {
    const Solution solution = TypeParam{}.solve({});
    EXPECT_EQ(solution.status, SolveStatus::Solved);
    EXPECT_TRUE(solution.moves.empty());
    EXPECT_EQ(solution.nodes, 0U);
}

TYPED_TEST(SolverTest, FindsAShortestSolutionUpToFiveMoves) {
    // Limited to the true distance, DFS has to find a shortest solution too.
    for (std::size_t length = 1; length <= 5; ++length) {
        for (std::uint64_t seed = 0; seed < 4; ++seed) {
            const auto moves = cubecore::randomScramble(length, seed);
            const auto cube = scrambled<typename TestFixture::Cube>(moves);
            const std::size_t distance = cubetest::trueDistance(cube);

            const Solution solution = TypeParam{}.solve(cube, {.maxDepth = distance});

            ASSERT_EQ(solution.status, SolveStatus::Solved) << cubecore::formatMoves(moves);
            EXPECT_EQ(solution.moves.size(), distance) << cubecore::formatMoves(moves);
            auto check = cube;
            check.applyMoves(solution.moves);
            EXPECT_TRUE(check.isSolved()) << cubecore::formatMoves(moves);
        }
    }
}

TYPED_TEST(SolverTest, SaysSoWhenTheDepthLimitIsTooSmall) {
    const auto cube = scrambled<typename TestFixture::Cube>(parseMoves("R U F D'"));
    ASSERT_EQ(cubetest::trueDistance(cube), 4U);
    const Solution solution = TypeParam{}.solve(cube, {.maxDepth = 3});
    EXPECT_EQ(solution.status, SolveStatus::NotFound);
    EXPECT_TRUE(solution.moves.empty());
}

TYPED_TEST(SolverTest, StopsExactlyAtTheNodeLimit) {
    const auto cube = scrambled<typename TestFixture::Cube>(parseMoves("R U F D' L B"));
    const Solution solution = TypeParam{}.solve(cube, {.maxNodes = 1000});
    EXPECT_EQ(solution.status, SolveStatus::NodeLimit);
    EXPECT_EQ(solution.nodes, 1000U);
}

TYPED_TEST(SolverTest, StopsWhenAlreadyCancelled) {
    const std::atomic<bool> cancel{true};
    const auto cube = scrambled<typename TestFixture::Cube>(parseMoves("R U F D' L B"));
    const Solution solution = TypeParam{}.solve(cube, {.cancel = &cancel});
    EXPECT_EQ(solution.status, SolveStatus::Cancelled);
    EXPECT_EQ(solution.nodes, 0U);
}

// ---------------------------------------------------------------- what sets each algorithm apart

TEST(IddfsSolver, SolvesEveryPositionWithinThreeMovesOptimally) {
    // Not a sample: all 3,502 positions. If pruning ever dropped a position's only short
    // solution, its answer would come out longer than its distance.
    std::unordered_set<RubiksCubeBitboard> seen{RubiksCubeBitboard{}};
    std::vector<RubiksCubeBitboard> frontier{RubiksCubeBitboard{}};
    const IddfsSolver<RubiksCubeBitboard> solver;
    for (std::size_t distance = 1; distance <= 3; ++distance) {
        std::vector<RubiksCubeBitboard> next;
        for (const auto& cube : frontier) {
            for (const Move move : cubecore::kAllMoves) {
                RubiksCubeBitboard child = cube;
                child.apply(move);
                if (seen.insert(child).second) {
                    next.push_back(child);
                    ASSERT_EQ(solver.solve(child).moves.size(), distance)
                        << cubecore::formatMoves(solver.solve(child).moves);
                }
            }
        }
        frontier.swap(next);
    }
    EXPECT_EQ(seen.size(), 3502U);
}

TEST(IddfsSolver, CountsTheNodesOfEveryRound) {
    const auto cube = scrambled<RubiksCubeBitboard>(parseMoves("R U F D'"));
    // Rounds 1, 2 and 3 visit 18, 18 + 243 and 18 + 243 + 3240 nodes.
    EXPECT_EQ(IddfsSolver<RubiksCubeBitboard>{}.solve(cube, {.maxDepth = 3}).nodes, 3780U);
    EXPECT_EQ(DfsSolver<RubiksCubeBitboard>{}.solve(cube, {.maxDepth = 3}).nodes, 3501U);
}

TEST(BfsSolver, ReachesEveryPositionDespitePruning) {
    // BFS keeps only the first route to each position and prunes by that route's last move. This
    // would catch a position lost that way: 1 + 18 + 243 + 3240 + 43239 positions are within 4
    // moves of any cube.
    const auto cube = scrambled<RubiksCubeBitboard>(parseMoves("R U F D' L"));
    ASSERT_EQ(cubetest::trueDistance(cube), 5U);
    const Solution solution = BfsSolver<RubiksCubeBitboard>{}.solve(cube, {.maxDepth = 4});
    EXPECT_EQ(solution.status, SolveStatus::NotFound);
    EXPECT_EQ(solution.storedPositions, 46741U);
}

TEST(BfsSolver, StopsAtTheMemoryLimit) {
    const auto cube = scrambled<RubiksCubeBitboard>(parseMoves("R U F D' L B"));
    const Solution solution =
        BfsSolver<RubiksCubeBitboard>{}.solve(cube, {.maxStoredPositions = 500});
    EXPECT_EQ(solution.status, SolveStatus::MemoryLimit);
    EXPECT_EQ(solution.storedPositions, 500U);
}

TEST(DfsSolver, CanReturnALongerSolutionThanNecessary) {
    // Three moves away, but U2 D2 R2 L2 U2 also solves it, and DFS tries U before R.
    const auto cube = scrambled<RubiksCubeBitboard>(parseMoves("D2 L2 R2"));
    ASSERT_EQ(cubetest::trueDistance(cube), 3U);
    const SearchLimits limits{.maxDepth = 5};
    EXPECT_EQ(DfsSolver<RubiksCubeBitboard>{}.solve(cube, limits).moves.size(), 5U);
    EXPECT_EQ(IddfsSolver<RubiksCubeBitboard>{}.solve(cube, limits).moves.size(), 3U);
    EXPECT_EQ(BfsSolver<RubiksCubeBitboard>{}.solve(cube, limits).moves.size(), 3U);
}

TEST(Solver, CanBeCancelledFromAnotherThread) {
    // The superflip is 20 moves from solved, so this search can't finish by itself.
    const auto cube = scrambled<RubiksCubeBitboard>(
        parseMoves("U R2 F B R B2 R U2 L B2 R U' D' R2 F R' L B2 U2 F2"));
    std::atomic<bool> cancel{false};
    std::thread canceller{[&cancel] {
        std::this_thread::sleep_for(std::chrono::milliseconds{20});
        cancel = true;
    }};
    const Solution solution = IddfsSolver<RubiksCubeBitboard>{}.solve(cube, {.cancel = &cancel});
    canceller.join();
    EXPECT_EQ(solution.status, SolveStatus::Cancelled);
    EXPECT_GT(solution.nodes, 0U);
}

/// Claims that every cube is solved by U.
class WrongSolver final : public cubecore::Solver<RubiksCubeBitboard> {
public:
    [[nodiscard]] std::string_view name() const noexcept override { return "wrong"; }
    [[nodiscard]] bool findsShortest() const noexcept override { return true; }

private:
    [[nodiscard]] Solution search(const RubiksCubeBitboard& /*start*/,
                                  const SearchLimits& /*limits*/,
                                  cubecore::SearchBudget& /*budget*/) const override {
        return {.status = SolveStatus::Solved, .moves = {Move::U}};
    }
};

TEST(Solver, NeverReturnsAWrongSolution) {
    const auto needsU = scrambled<RubiksCubeBitboard>({Move::UPrime});
    EXPECT_EQ(WrongSolver{}.solve(needsU).moves.size(), 1U);
    const auto needsR = scrambled<RubiksCubeBitboard>({Move::RPrime});
    EXPECT_THROW(static_cast<void>(WrongSolver{}.solve(needsR)), std::logic_error);
}

TEST(SolverFactory, MakesEachAlgorithm) {
    using cubecore::Algorithm;
    using cubecore::makeSolver;
    EXPECT_EQ(makeSolver<RubiksCubeBitboard>(Algorithm::Bfs)->name(), "bfs");
    EXPECT_EQ(makeSolver<RubiksCubeBitboard>(Algorithm::BidirectionalBfs)->name(), "bidir");
    EXPECT_TRUE(makeSolver<RubiksCubeBitboard>(Algorithm::BidirectionalBfs)->findsShortest());
    EXPECT_EQ(makeSolver<RubiksCubeBitboard>(Algorithm::Dfs)->name(), "dfs");
    EXPECT_EQ(makeSolver<RubiksCubeBitboard>(Algorithm::Iddfs)->name(), "iddfs");
    EXPECT_TRUE(makeSolver<RubiksCubeBitboard>(Algorithm::Bfs)->findsShortest());
    EXPECT_FALSE(makeSolver<RubiksCubeBitboard>(Algorithm::Dfs)->findsShortest());
    EXPECT_TRUE(makeSolver<RubiksCubeBitboard>(Algorithm::Iddfs)->findsShortest());
}

TEST(SolverFactory, RejectsAnUnknownAlgorithm) {
    EXPECT_THROW(static_cast<void>(cubecore::makeSolver<RubiksCubeBitboard>(
                     // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange): on purpose
                     static_cast<cubecore::Algorithm>(99))),
                 std::invalid_argument);
}

TEST(SolveStatus, HasReadableNames) {
    EXPECT_EQ(cubecore::toString(SolveStatus::Solved), "solved");
    EXPECT_EQ(cubecore::toString(SolveStatus::NotFound), "no solution within the depth limit");
    EXPECT_EQ(cubecore::toString(SolveStatus::NodeLimit), "stopped at the node limit");
    EXPECT_EQ(cubecore::toString(SolveStatus::MemoryLimit), "stopped at the memory limit");
    EXPECT_EQ(cubecore::toString(SolveStatus::Cancelled), "cancelled");
    // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange): on purpose
    EXPECT_EQ(cubecore::toString(static_cast<SolveStatus>(99)), "unknown");
}

}  // namespace
