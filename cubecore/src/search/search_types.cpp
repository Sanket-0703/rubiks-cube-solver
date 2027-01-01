#include "cubecore/search/search_types.hpp"

#include <string_view>

namespace cubecore {

std::string_view toString(SolveStatus status) noexcept {
    switch (status) {
        case SolveStatus::Solved:
            return "solved";
        case SolveStatus::NotFound:
            return "no solution within the depth limit";
        case SolveStatus::NodeLimit:
            return "stopped at the node limit";
        case SolveStatus::MemoryLimit:
            return "stopped at the memory limit";
        case SolveStatus::Cancelled:
            return "cancelled";
    }
    return "unknown";
}

}  // namespace cubecore
