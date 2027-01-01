#include "cubecore/search/scramble_set.hpp"

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "cubecore/model/rubiks_cube_bitboard.hpp"
#include "cubecore/notation/scramble.hpp"
#include "cubecore/search/bidirectional_bfs_solver.hpp"

namespace cubecore {

std::vector<SeededScramble> scramblesAtDistance(std::size_t distance, std::size_t count) {
    const BidirectionalBfsSolver<RubiksCubeBitboard> solver;
    std::vector<SeededScramble> scrambles;
    for (std::uint64_t seed = 1; scrambles.size() < count; ++seed) {
        std::vector<Move> moves = randomScramble(distance, seed);
        RubiksCubeBitboard cube;
        cube.applyMoves(moves);
        const Solution solution = solver.solve(cube);
        if (solution.solved() && solution.moves.size() == distance) {
            scrambles.push_back({.seed = seed, .moves = std::move(moves)});
        }
    }
    return scrambles;
}

}  // namespace cubecore
