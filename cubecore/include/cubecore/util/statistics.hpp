#pragma once

#include <vector>

namespace cubecore {

/// The smallest value with at least `percent` % of `values` at or below it ("nearest rank"), so
/// the answer is always a real measurement. percentile(v, 50) is the median and percentile(v, 100)
/// the maximum. Throws std::invalid_argument if `values` is empty or `percent` isn't in (0, 100].
[[nodiscard]] double percentile(std::vector<double> values, double percent);

}  // namespace cubecore
