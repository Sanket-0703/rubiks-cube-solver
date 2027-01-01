#include "cubecore/util/statistics.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <vector>

namespace cubecore {

double percentile(std::vector<double> values, double percent) {
    if (values.empty() || percent <= 0 || percent > 100) {
        throw std::invalid_argument("percentile needs some values and a percentage in (0, 100]");
    }
    std::ranges::sort(values);
    const double rank = std::ceil(percent / 100 * static_cast<double>(values.size()));
    return values[static_cast<std::size_t>(rank) - 1];
}

}  // namespace cubecore
