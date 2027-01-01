#pragma once

#include <cstddef>

#include "cubecore/model/rubiks_cube.hpp"

namespace cubetest {

/// How many moves `cube` really is from solved, for cubes at most 5 moves away (throws
/// std::invalid_argument beyond that).
///
/// This is the answer key for the solver tests, so it shares nothing with the solvers: it tries
/// all 18 moves every time, with no pruning. It builds a table of every position within 3 moves
/// of solved, then looks for the nearest one at most 2 moves from `cube`.
[[nodiscard]] std::size_t trueDistance(const cubecore::RubiksCube& cube);

}  // namespace cubetest
