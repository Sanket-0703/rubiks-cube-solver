#pragma once

#include <string_view>

#include "cubecore/search/breadth_first_tree.hpp"
#include "cubecore/search/search_types.hpp"
#include "cubecore/search/solver.hpp"

namespace cubecore {

/// Breadth-first search: every position one move away, then two, then three. The first time it
/// meets the solved cube, it has found a shortest solution.
///
/// It remembers every position it has seen, so it never works on one twice. That memory is also
/// what stops it: each distance has about 13 times as many positions as the one before.
template <CubeModel Cube>
class BfsSolver final : public Solver<Cube> {
public:
    [[nodiscard]] std::string_view name() const noexcept override { return "bfs"; }
    [[nodiscard]] bool findsShortest() const noexcept override { return true; }

private:
    [[nodiscard]] Solution search(const Cube& start, const SearchLimits& limits,
                                  SearchBudget& budget) const override {
        if (start.isSolved()) {
            return {.status = SolveStatus::Solved};
        }

        BreadthFirstTree<Cube> tree{start};
        const auto onNew = [&](const Cube& cube) {
            if (cube.isSolved()) {
                return SolveStatus::Solved;
            }
            return tree.size() >= limits.maxStoredPositions ? SolveStatus::MemoryLimit
                                                            : SolveStatus::NotFound;
        };

        SolveStatus status = SolveStatus::NotFound;
        while (status == SolveStatus::NotFound && tree.depth() < limits.maxDepth) {
            status = tree.grow(budget, onNew);
        }

        Solution solution{.status = status, .storedPositions = tree.size()};
        if (status == SolveStatus::Solved) {
            solution.moves = tree.movesTo(Cube{});
        }
        return solution;
    }
};

}  // namespace cubecore
