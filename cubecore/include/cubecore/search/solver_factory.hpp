#pragma once

#include <cstdint>
#include <memory>
#include <stdexcept>

#include "cubecore/search/bfs_solver.hpp"
#include "cubecore/search/bidirectional_bfs_solver.hpp"
#include "cubecore/search/dfs_solver.hpp"
#include "cubecore/search/iddfs_solver.hpp"
#include "cubecore/search/solver.hpp"

namespace cubecore {

enum class Algorithm : std::uint8_t { Bfs, BidirectionalBfs, Dfs, Iddfs };

/// Creates the solver for `algorithm` on the cube model `Cube`. The depth-first solvers use
/// `threads` threads; the breadth-first ones always use one.
template <CubeModel Cube>
[[nodiscard]] std::unique_ptr<Solver<Cube>> makeSolver(Algorithm algorithm, unsigned threads = 1) {
    switch (algorithm) {
        case Algorithm::Bfs:
            return std::make_unique<BfsSolver<Cube>>();
        case Algorithm::BidirectionalBfs:
            return std::make_unique<BidirectionalBfsSolver<Cube>>();
        case Algorithm::Dfs:
            return std::make_unique<DfsSolver<Cube>>(threads);
        case Algorithm::Iddfs:
            return std::make_unique<IddfsSolver<Cube>>(threads);
    }
    throw std::invalid_argument("unknown algorithm");
}

}  // namespace cubecore
