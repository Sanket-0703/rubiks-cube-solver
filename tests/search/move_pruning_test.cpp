#include "cubecore/search/move_pruning.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <gtest/gtest.h>
#include <optional>

#include "cubecore/model/face.hpp"
#include "cubecore/model/move.hpp"

namespace {

using cubecore::canFollow;
using cubecore::Face;
using cubecore::kAllFaces;
using cubecore::Move;
using cubecore::movesAfter;

/// How many move sequences of exactly `length` the pruning leaves.
// NOLINTNEXTLINE(misc-no-recursion): at most five levels deep
std::uint64_t countSequences(std::size_t length, std::optional<Face> previous = std::nullopt) {
    if (length == 0) {
        return 1;
    }
    std::uint64_t count = 0;
    for (const Move move : movesAfter(previous)) {
        count += countSequences(length - 1, cubecore::face(move));
    }
    return count;
}

TEST(MovePruning, NeverTheSameFaceTwice) {
    for (const Face face : kAllFaces) {
        EXPECT_FALSE(canFollow(face, face));
    }
}

TEST(MovePruning, OppositeFacesInOneOrderOnly) {
    EXPECT_TRUE(canFollow(Face::U, Face::D));
    EXPECT_FALSE(canFollow(Face::D, Face::U));
    EXPECT_TRUE(canFollow(Face::R, Face::L));
    EXPECT_FALSE(canFollow(Face::L, Face::R));
    EXPECT_TRUE(canFollow(Face::F, Face::B));
    EXPECT_FALSE(canFollow(Face::B, Face::F));
}

TEST(MovePruning, NeighbouringFacesInAnyOrder) {
    for (const Face a : kAllFaces) {
        for (const Face b : kAllFaces) {
            if (a != b && b != cubecore::opposite(a)) {
                EXPECT_TRUE(canFollow(a, b)) << cubecore::toChar(a) << cubecore::toChar(b);
            }
        }
    }
}

TEST(MovePruning, MoveListSizes) {
    static_assert(movesAfter(std::nullopt).size() == 18);
    static_assert(movesAfter(Face::U).size() == 15);  // everything but U
    static_assert(movesAfter(Face::D).size() == 12);  // neither D nor U
    SUCCEED();
}

TEST(MovePruning, LeavesTheKnownNumberOfSequences) {
    // Without pruning there are 18^n sequences: 1,889,568 of length 5. At length 4, 43,254 are
    // left for 43,239 different positions, so hardly any repeats get through.
    constexpr std::array<std::uint64_t, 6> kExpected{1, 18, 243, 3240, 43254, 577368};
    for (std::size_t length = 0; length < kExpected.size(); ++length) {
        EXPECT_EQ(countSequences(length), kExpected[length]) << "length " << length;
    }
}

}  // namespace
