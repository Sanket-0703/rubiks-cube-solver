#pragma once

#include <string_view>

#include "cubecore/search/parallel_depth_first_search.hpp"
#include "cubecore/search/search_types.hpp"
#include "cubecore/search/solver.hpp"

namespace cubecore {

/// Depth-limited depth-first search. Uses almost no memory, but takes the first solution it comes
/// across, which can be longer than necessary: it only promises at most `maxDepth` moves.
template <CubeModel Cube>
class DfsSolver final : public Solver<Cube> {
public:
    /// The answer doesn't depend on `threads`, only the time it takes.
    explicit DfsSolver(unsigned threads = 1) noexcept : threads_(threads) {}

    [[nodiscard]] std::string_view name() const noexcept override { return "dfs"; }
    [[nodiscard]] bool findsShortest() const noexcept override { return false; }

private:
    [[nodiscard]] Solution search(const Cube& start, const SearchLimits& limits,
                                  SearchBudget& budget) const override {
        ParallelDepthFirstSearch<Cube> dfs{budget, threads_};
        const SolveStatus status = dfs.run(start, limits.maxDepth);
        if (status != SolveStatus::Solved) {
            return {.status = status};
        }
        return {.status = status, .moves = dfs.path()};
    }

    unsigned threads_;
};

}  // namespace cubecore
