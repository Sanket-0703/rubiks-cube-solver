#pragma once

#include <cstddef>
#include <optional>
#include <unordered_map>
#include <vector>

#include "cubecore/model/face.hpp"
#include "cubecore/model/move.hpp"
#include "cubecore/search/move_pruning.hpp"
#include "cubecore/search/search_types.hpp"
#include "cubecore/search/solver.hpp"

namespace cubecore {

/// Every position within some number of moves of a root, grown one move at a time. BfsSolver
/// grows one of these; BidirectionalBfsSolver grows two towards each other.
template <CubeModel Cube>
class BreadthFirstTree {
public:
    explicit BreadthFirstTree(const Cube& root)
        : frontier_{&*reached_.emplace(root, Move{}).first} {}

    // frontier_ points into reached_, so a copy would point into the original.
    BreadthFirstTree(const BreadthFirstTree&) = delete;
    BreadthFirstTree(BreadthFirstTree&&) = delete;
    BreadthFirstTree& operator=(const BreadthFirstTree&) = delete;
    BreadthFirstTree& operator=(BreadthFirstTree&&) = delete;
    ~BreadthFirstTree() = default;

    /// Adds every position one move further out. `onNew(position)` is called for each new one and
    /// returns NotFound to carry on; any other status ends the search and is returned.
    template <typename OnNew>
    [[nodiscard]] SolveStatus grow(SearchBudget& budget, OnNew onNew) {
        std::vector<const Entry*> next;
        for (const Entry* entry : frontier_) {
            // Skipping moves is safe even though only the first route to a position is kept. If
            // this position was reached by D, U is skipped, but U then D leads to the same place,
            // and the position after that U is no further from the root than this one.
            for (const Move move : movesAfter(previousFace(*entry))) {
                if (!budget.spend()) {
                    return budget.stopReason();
                }
                Cube child = entry->first;
                child.apply(move);
                const auto [position, isNew] = reached_.try_emplace(child, move);
                if (!isNew) {
                    continue;
                }
                next.push_back(&*position);
                const SolveStatus status = onNew(child);
                if (status != SolveStatus::NotFound) {
                    return status;
                }
            }
        }
        frontier_.swap(next);
        ++depth_;
        return SolveStatus::NotFound;
    }

    [[nodiscard]] bool contains(const Cube& cube) const { return reached_.contains(cube); }

    /// How many positions are stored.
    [[nodiscard]] std::size_t size() const noexcept { return reached_.size(); }

    /// How many positions are `depth()` moves from the root: what the next grow() starts from.
    [[nodiscard]] std::size_t frontierSize() const noexcept { return frontier_.size(); }

    /// Every position within this many moves of the root is stored.
    [[nodiscard]] std::size_t depth() const noexcept { return depth_; }

    /// The moves that lead from the root to `cube`, which must be stored.
    [[nodiscard]] std::vector<Move> movesTo(Cube cube) const {
        std::vector<Move> moves;
        for (const Entry* entry = &*reached_.find(cube); entry != root_;
             entry = &*reached_.find(cube)) {
            moves.push_back(entry->second);
            cube.apply(inverse(entry->second));
        }
        return {moves.rbegin(), moves.rend()};
    }

private:
    /// Each position with the move that first reached it. That one byte is enough to walk back to
    /// the root: undo the move, look up the position before it, and repeat.
    using Reached = std::unordered_map<Cube, Move>;
    using Entry = Reached::value_type;

    /// The face turned to reach `entry`; nothing for the root.
    [[nodiscard]] std::optional<Face> previousFace(const Entry& entry) const {
        if (&entry == root_) {
            return std::nullopt;
        }
        return face(entry.second);
    }

    Reached reached_;
    /// Pointers into the map rather than copies of cubes: an unordered_map never moves its
    /// elements, even when it grows.
    std::vector<const Entry*> frontier_;
    const Entry* root_ = frontier_.front();
    std::size_t depth_ = 0;
};

}  // namespace cubecore
