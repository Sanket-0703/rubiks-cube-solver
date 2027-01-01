#pragma once

#include <cstdint>
#include <memory>
#include <stdexcept>

#include "cubecore/search/bfs_solver.hpp"
#include "cubecore/search/dfs_solver.hpp"
#include "cubecore/search/iddfs_solver.hpp"
#include "cubecore/search/solver.hpp"

namespace cubecore {

enum class Algorithm : std::uint8_t { Bfs, Dfs, Iddfs };

/// Creates the solver for `algorithm` on the cube model `Cube`.
template <CubeModel Cube>
[[nodiscard]] std::unique_ptr<Solver<Cube>> makeSolver(Algorithm algorithm) {
    switch (algorithm) {
        case Algorithm::Bfs:
            return std::make_unique<BfsSolver<Cube>>();
        case Algorithm::Dfs:
            return std::make_unique<DfsSolver<Cube>>();
        case Algorithm::Iddfs:
            return std::make_unique<IddfsSolver<Cube>>();
    }
    throw std::invalid_argument("unknown algorithm");
}

}  // namespace cubecore
