#pragma once

#include <optional>
#include <string_view>
#include <vector>

#include "cubecore/model/move.hpp"
#include "cubecore/notation/notation.hpp"
#include "cubecore/search/breadth_first_tree.hpp"
#include "cubecore/search/search_types.hpp"
#include "cubecore/search/solver.hpp"

namespace cubecore {

/// Breadth-first search from both ends at once: outwards from the scrambled cube and outwards from
/// the solved one, until they meet. For a cube 8 moves from solved, each side only has to go 4
/// moves, about 47,000 positions, where plain BFS would need hundreds of millions.
///
/// The first meeting gives a shortest solution. Say the sides have gone a and b moves without
/// meeting: then the cube is more than a + b moves from solved. Growing one side by a move can
/// only produce meetings of length a + b + 1 or less, so any meeting it finds is exactly that.
template <CubeModel Cube>
class BidirectionalBfsSolver final : public Solver<Cube> {
public:
    [[nodiscard]] std::string_view name() const noexcept override { return "bidir"; }
    [[nodiscard]] bool findsShortest() const noexcept override { return true; }

private:
    [[nodiscard]] Solution search(const Cube& start, const SearchLimits& limits,
                                  SearchBudget& budget) const override {
        if (start.isSolved()) {
            return {.status = SolveStatus::Solved};
        }

        BreadthFirstTree<Cube> fromStart{start};
        BreadthFirstTree<Cube> fromSolved{Cube{}};
        std::optional<Cube> meeting;

        SolveStatus status = SolveStatus::NotFound;
        while (status == SolveStatus::NotFound &&
               fromStart.depth() + fromSolved.depth() < limits.maxDepth) {
            // Growing the smaller side keeps both as small as possible.
            const bool growStart = fromStart.frontierSize() <= fromSolved.frontierSize();
            BreadthFirstTree<Cube>& growing = growStart ? fromStart : fromSolved;
            const BreadthFirstTree<Cube>& other = growStart ? fromSolved : fromStart;

            status = growing.grow(budget, [&](const Cube& cube) {
                if (other.contains(cube)) {
                    meeting = cube;
                    return SolveStatus::Solved;
                }
                return growing.size() + other.size() >= limits.maxStoredPositions
                           ? SolveStatus::MemoryLimit
                           : SolveStatus::NotFound;
            });
        }

        Solution solution{.status = status,
                          .storedPositions = fromStart.size() + fromSolved.size()};
        if (meeting) {
            // start -> meeting, then the route solved -> meeting walked backwards.
            solution.moves = fromStart.movesTo(*meeting);
            const std::vector<Move> back = invertMoves(fromSolved.movesTo(*meeting));
            solution.moves.insert(solution.moves.end(), back.begin(), back.end());
        }
        return solution;
    }
};

}  // namespace cubecore
