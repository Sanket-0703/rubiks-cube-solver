#pragma once

#include <cstddef>
#include <optional>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "cubecore/model/face.hpp"
#include "cubecore/model/move.hpp"
#include "cubecore/search/move_pruning.hpp"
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
    /// Every position seen, with the move that first reached it. That one byte is enough to walk
    /// back to the start: undo the move, look up the position before it, and repeat.
    using Reached = std::unordered_map<Cube, Move>;
    using Entry = Reached::value_type;

    [[nodiscard]] Solution search(const Cube& start, const SearchLimits& limits,
                                  SearchBudget& budget) const override {
        if (start.isSolved()) {
            return {.status = SolveStatus::Solved};
        }

        Reached reached;
        const auto stop = [&reached](SolveStatus status) {
            return Solution{.status = status, .storedPositions = reached.size()};
        };

        // The queue points into the map instead of copying cubes: an unordered_map never moves
        // its elements, even when it grows.
        std::vector<const Entry*> frontier{&*reached.emplace(start, Move{}).first};
        std::vector<const Entry*> next;

        for (std::size_t depth = 1; depth <= limits.maxDepth; ++depth) {
            for (const Entry* entry : frontier) {
                // Skipping moves is safe even though only the first route to a position is kept.
                // If this position was reached by D, U is skipped, but U then D leads to the same
                // place, and the position after that U is no further from the start than this one.
                for (const Move move : movesAfter(previousFace(*entry, depth))) {
                    if (!budget.spend()) {
                        return stop(budget.stopReason());
                    }
                    Cube child = entry->first;
                    child.apply(move);
                    const auto [position, isNew] = reached.try_emplace(child, move);
                    if (!isNew) {
                        continue;
                    }
                    if (child.isSolved()) {
                        Solution solution = stop(SolveStatus::Solved);
                        solution.moves = pathTo(child, depth, reached);
                        return solution;
                    }
                    if (reached.size() >= limits.maxStoredPositions) {
                        return stop(SolveStatus::MemoryLimit);
                    }
                    next.push_back(&*position);
                }
            }
            frontier.swap(next);
            next.clear();
        }
        return stop(SolveStatus::NotFound);
    }

    /// The face turned to reach `entry`, when searching its children at `depth`. The start of the
    /// search (the only entry expanded at depth 1) wasn't reached by a move.
    [[nodiscard]] static std::optional<Face> previousFace(const Entry& entry, std::size_t depth) {
        if (depth == 1) {
            return std::nullopt;
        }
        return face(entry.second);
    }

    /// The `depth` moves that led from the start to `cube`.
    [[nodiscard]] static std::vector<Move> pathTo(Cube cube, std::size_t depth,
                                                  const Reached& reached) {
        std::vector<Move> moves(depth);
        for (std::size_t i = depth; i > 0; --i) {
            const Move move = reached.at(cube);
            moves[i - 1] = move;
            cube.apply(inverse(move));
        }
        return moves;
    }
};

}  // namespace cubecore
