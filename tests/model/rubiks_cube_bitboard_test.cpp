// What the shared model tests can't see: how the bitboard lays its bits out.

#include "cubecore/model/rubiks_cube_bitboard.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <gtest/gtest.h>
#include <utility>

#include "cubecore/model/face.hpp"
#include "cubecore/model/move.hpp"

namespace {

using cubecore::Color;
using cubecore::Face;
using cubecore::Move;
using cubecore::RubiksCubeBitboard;

TEST(RubiksCubeBitboard, SixWordsOfStickers) {
    static_assert(sizeof(RubiksCubeBitboard::State) == 48);
    SUCCEED();
}

TEST(RubiksCubeBitboard, SolvedFaceIsItsColourEightTimes) {
    const RubiksCubeBitboard cube;
    EXPECT_EQ(cube.state()[cubecore::toIndex(Face::U)], 0x0000000000000000ULL);  // White = 0
    EXPECT_EQ(cube.state()[cubecore::toIndex(Face::R)], 0x0101010101010101ULL);  // Red = 1
    EXPECT_EQ(cube.state()[cubecore::toIndex(Face::B)], 0x0505050505050505ULL);  // Blue = 5
}

TEST(RubiksCubeBitboard, StickersRunClockwiseFromTheTopLeft) {
    constexpr std::array<std::pair<std::size_t, std::size_t>, 8> kClockwise{
        {{0, 0}, {0, 1}, {0, 2}, {1, 2}, {2, 2}, {2, 1}, {2, 0}, {1, 0}}};
    for (std::size_t p = 0; p < kClockwise.size(); ++p) {
        RubiksCubeBitboard cube;
        cube.setColor(Face::U, kClockwise[p].first, kClockwise[p].second, Color::Blue);
        EXPECT_EQ(cube.state()[0], std::uint64_t{5} << (8 * p)) << "position " << p;
    }
}

TEST(RubiksCubeBitboard, TurningAFaceRotatesItsWord) {
    RubiksCubeBitboard cube;
    cube.setColor(Face::F, 0, 0, Color::Red);   // byte 0
    cube.setColor(Face::F, 1, 0, Color::Blue);  // byte 7
    ASSERT_EQ(cube.state()[cubecore::toIndex(Face::F)], 0x0502020202020201ULL);
    cube.apply(Move::F);  // two bytes to the left; the top two bytes wrap round
    EXPECT_EQ(cube.state()[cubecore::toIndex(Face::F)], 0x0202020202010502ULL);
}

}  // namespace
