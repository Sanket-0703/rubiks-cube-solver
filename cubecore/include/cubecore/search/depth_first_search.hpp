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

/// The recursive search that DfsSolver and IddfsSolver share. It follows one sequence of moves as
/// deep as it's allowed to, then backs up and tries the next. All it ever stores is the current
/// path.
template <CubeModel Cube>
class DepthFirstSearch {
public:
    explicit DepthFirstSearch(SearchBudget& budget) noexcept : budget_(&budget) {}

    /// Looks for the solved cube at most `maxDepth` moves from `start`.
    [[nodiscard]] SolveStatus run(const Cube& start, std::size_t maxDepth) {
        path_.clear();
        return visit(start, maxDepth, std::nullopt);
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

    SearchBudget* budget_;
    std::vector<Move> path_;
};

}  // namespace cubecore
