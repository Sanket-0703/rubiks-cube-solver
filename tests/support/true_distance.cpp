#include "true_distance.hpp"

#include <algorithm>
#include <optional>
#include <stdexcept>
#include <unordered_map>
#include <vector>

#include "cubecore/model/facelets.hpp"
#include "cubecore/model/move.hpp"
#include "cubecore/model/rubiks_cube_bitboard.hpp"

namespace cubetest {

namespace {

using cubecore::RubiksCubeBitboard;
using Distances = std::unordered_map<RubiksCubeBitboard, std::size_t>;

/// Every position within `maxDepth` moves of `start`, with its distance from it.
Distances explore(const RubiksCubeBitboard& start, std::size_t maxDepth) {
    Distances distances{{start, 0}};
    std::vector<RubiksCubeBitboard> frontier{start};
    for (std::size_t depth = 1; depth <= maxDepth; ++depth) {
        std::vector<RubiksCubeBitboard> next;
        for (const RubiksCubeBitboard& cube : frontier) {
            for (const cubecore::Move move : cubecore::kAllMoves) {
                RubiksCubeBitboard child = cube;
                child.apply(move);
                if (distances.emplace(child, depth).second) {
                    next.push_back(child);
                }
            }
        }
        frontier.swap(next);
    }
    return distances;
}

}  // namespace

std::size_t trueDistance(const cubecore::RubiksCube& cube) {
    static const Distances kFromSolved = explore(RubiksCubeBitboard{}, 3);

    RubiksCubeBitboard start;
    loadFaceletString(start, toFaceletString(cube));
    std::optional<std::size_t> best;
    for (const auto& [position, fromCube] : explore(start, 2)) {
        const auto found = kFromSolved.find(position);
        if (found != kFromSolved.end()) {
            const std::size_t total = fromCube + found->second;
            best = best ? std::min(*best, total) : total;
        }
    }
    if (!best) {
        throw std::invalid_argument("the cube is more than 5 moves from solved");
    }
    return *best;
}

}  // namespace cubetest
