#pragma once

#include <cstddef>
#include <optional>
#include <vector>

#include "cubecore/model/face.hpp"
#include "cubecore/model/move.hpp"
#include "cubecore/search/move_pruning.hpp"
#include "cubecore/search/search_types.hpp"
#include "cubecore/search/solver.hpp"

namespace cubecore {

/// The recursive search at the heart of DfsSolver and IddfsSolver. It follows one sequence of moves
/// as deep as it's allowed to, then backs up and tries the next. All it ever stores is the current
/// path.
///
/// `Budget` counts nodes and says when to stop: SearchBudget on one thread, or the per-thread
/// budget of ParallelDepthFirstSearch.
template <CubeModel Cube, typename Budget = SearchBudget>
class DepthFirstSearch {
public:
    explicit DepthFirstSearch(Budget& budget) noexcept : budget_(&budget) {}

    /// Looks for the solved cube at most `maxDepth` moves from `start`. `previous` is the face
    /// turned to reach `start`, if this continues a longer search.
    [[nodiscard]] SolveStatus run(const Cube& start, std::size_t maxDepth,
                                  std::optional<Face> previous = std::nullopt) {
        path_.clear();
        return visit(start, maxDepth, previous);
    }

    /// The solution, after run() has returned Solved.
    [[nodiscard]] const std::vector<Move>& path() const noexcept { return path_; }

private:
    // NotFound means "nothing down here, keep looking"; anything else ends the search.
    // NOLINTNEXTLINE(misc-no-recursion): the depth limit bounds it, and it reads like the idea.
    [[nodiscard]] SolveStatus visit(const Cube& cube, std::size_t remaining,
                                    std::optional<Face> previous) {
        if (cube.isSolved()) {
            return SolveStatus::Solved;
        }
        if (remaining == 0) {
            return SolveStatus::NotFound;
        }
        for (const Move move : movesAfter(previous)) {
            if (!budget_->spend()) {
                return budget_->stopReason();
            }
            Cube child = cube;
            child.apply(move);
            path_.push_back(move);
            const SolveStatus status = visit(child, remaining - 1, face(move));
            if (status != SolveStatus::NotFound) {
                return status;
            }
            path_.pop_back();
        }
        return SolveStatus::NotFound;
    }

    Budget* budget_;
    std::vector<Move> path_;
};

}  // namespace cubecore
