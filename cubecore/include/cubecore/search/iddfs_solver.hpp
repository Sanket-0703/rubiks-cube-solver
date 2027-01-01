#pragma once

#include <cstddef>
#include <string_view>

#include "cubecore/search/depth_first_search.hpp"
#include "cubecore/search/search_types.hpp"
#include "cubecore/search/solver.hpp"

namespace cubecore {

/// Iterative-deepening DFS: a depth-first search limited to 0 moves, then 1, then 2, until one
/// finds the solved cube. Solutions are as short as BFS's, with DFS's tiny memory use.
///
/// Starting again each time sounds wasteful but isn't: every depth has about 13 times as many
/// nodes as the one before, so nearly all the work is in the last round.
template <CubeModel Cube>
class IddfsSolver final : public Solver<Cube> {
public:
    [[nodiscard]] std::string_view name() const noexcept override { return "iddfs"; }
    [[nodiscard]] bool findsShortest() const noexcept override { return true; }

private:
    [[nodiscard]] Solution search(const Cube& start, const SearchLimits& limits,
                                  SearchBudget& budget) const override {
        DepthFirstSearch<Cube> dfs{budget};
        for (std::size_t depth = 0; depth <= limits.maxDepth; ++depth) {
            const SolveStatus status = dfs.run(start, depth);
            if (status == SolveStatus::Solved) {
                return {.status = status, .moves = dfs.path()};
            }
            if (status != SolveStatus::NotFound) {
                return {.status = status};
            }
        }
        return {.status = SolveStatus::NotFound};
    }
};

}  // namespace cubecore
