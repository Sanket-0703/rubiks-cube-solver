// The compact models against the reference model: after any sequence of moves, all three must show
// the same 54 stickers.

#include <cstdint>
#include <gtest/gtest.h>

#include "cubecore/model/facelets.hpp"
#include "cubecore/model/move.hpp"
#include "cubecore/model/rubiks_cube.hpp"
#include "cubecore/model/rubiks_cube_1d_array.hpp"
#include "cubecore/model/rubiks_cube_3d_array.hpp"
#include "cubecore/model/rubiks_cube_bitboard.hpp"
#include "cubecore/notation/notation.hpp"
#include "cubecore/notation/scramble.hpp"

namespace {

TEST(ModelAgreement, TenThousandRandomSequences) {
    constexpr std::uint64_t kSequences = 10'000;
    constexpr std::size_t kLength = 25;
    for (std::uint64_t seed = 0; seed < kSequences; ++seed) {
        const auto moves = cubecore::randomScramble(kLength, seed);
        cubecore::RubiksCube3dArray reference;
        cubecore::RubiksCube1dArray flat;
        cubecore::RubiksCubeBitboard bitboard;
        reference.applyMoves(moves);
        flat.applyMoves(moves);
        bitboard.applyMoves(moves);

        // The seed and the moves are enough to replay a failure with `cubesolver show`.
        ASSERT_TRUE(cubecore::sameStickers(reference, flat))
            << "1D array, seed " << seed << ": " << cubecore::formatMoves(moves);
        ASSERT_TRUE(cubecore::sameStickers(reference, bitboard))
            << "bitboard, seed " << seed << ": " << cubecore::formatMoves(moves);
    }
}

TEST(ModelAgreement, CubesConvertBetweenModelsThroughFaceletStrings) {
    cubecore::RubiksCube3dArray reference;
    reference.applyMoves(cubecore::randomScramble(30, 123));
    cubecore::RubiksCubeBitboard bitboard;
    cubecore::loadFaceletString(bitboard, cubecore::toFaceletString(reference));
    EXPECT_TRUE(cubecore::sameStickers(reference, bitboard));

    // The loaded cube must also turn correctly, not just look right.
    reference.apply(cubecore::Move::BPrime);
    bitboard.apply(cubecore::Move::BPrime);
    EXPECT_TRUE(cubecore::sameStickers(reference, bitboard));
}

}  // namespace
