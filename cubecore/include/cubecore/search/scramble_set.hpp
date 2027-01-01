#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "cubecore/model/move.hpp"

namespace cubecore {

struct SeededScramble {
    std::uint64_t seed = 0;
    std::vector<Move> moves{};  // NOLINT(readability-redundant-member-init)
};

/// The first `count` scrambles, by seed from 1 up, that are exactly `distance` moves from solved.
///
/// A random 8-move scramble is sometimes solvable in 7 or fewer, which would make a "depth 8"
/// benchmark look better than it is. Each candidate is solved with two-way BFS, and the ones with
/// a shortcut are left out. Practical up to a distance of about 10.
[[nodiscard]] std::vector<SeededScramble> scramblesAtDistance(std::size_t distance,
                                                              std::size_t count);

}  // namespace cubecore
