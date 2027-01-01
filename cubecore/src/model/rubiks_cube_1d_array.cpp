#include "cubecore/model/rubiks_cube_1d_array.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <span>

#include "cubecore/model/sticker_hash.hpp"

namespace cubecore {

namespace {

using Index = std::uint8_t;
using Strip = std::array<Index, 3>;
using Cycle = std::array<Index, 4>;

constexpr std::size_t kStickersPerFace = 9;

/// The four side strips each clockwise turn moves, in the order they travel: strip 0 goes to
/// strip 1, 1 to 2, 2 to 3 and 3 back to 0, sticker by sticker. Same moves as the hand-written
/// turns in rubiks_cube_3d_array.cpp; a strip listed in descending order is one of its `2 - i`s.
// clang-format off
constexpr std::array<std::array<Strip, 4>, kFaceCount> kSideStrips{{
    {{{18, 19, 20}, {36, 37, 38}, {45, 46, 47}, { 9, 10, 11}}},  // U: F -> L -> B -> R
    {{{20, 23, 26}, { 2,  5,  8}, {51, 48, 45}, {29, 32, 35}}},  // R: F -> U -> B -> D
    {{{ 6,  7,  8}, { 9, 12, 15}, {29, 28, 27}, {44, 41, 38}}},  // F: U -> R -> D -> L
    {{{24, 25, 26}, {15, 16, 17}, {51, 52, 53}, {42, 43, 44}}},  // D: F -> R -> B -> L
    {{{ 0,  3,  6}, {18, 21, 24}, {27, 30, 33}, {53, 50, 47}}},  // L: U -> F -> D -> B
    {{{ 0,  1,  2}, {42, 39, 36}, {35, 34, 33}, {11, 14, 17}}},  // B: U -> L -> D -> R
}};
// clang-format on

/// Every quarter turn as five 4-cycles: the face's own corners, its own edges, and one cycle for
/// each of the three stickers in a side strip. Built at compile time.
constexpr std::array<std::array<Cycle, 5>, kFaceCount> kCycles = [] {
    std::array<std::array<Cycle, 5>, kFaceCount> cycles{};
    for (std::size_t f = 0; f < kFaceCount; ++f) {
        const auto at = [f](std::size_t i) { return static_cast<Index>(f * kStickersPerFace + i); };
        cycles[f][0] = {at(0), at(2), at(8), at(6)};
        cycles[f][1] = {at(1), at(5), at(7), at(3)};
        for (std::size_t i = 0; i < 3; ++i) {
            for (std::size_t k = 0; k < 4; ++k) {
                cycles[f][2 + i][k] = kSideStrips[f][k][i];
            }
        }
    }
    return cycles;
}();

}  // namespace

RubiksCube1dArray::RubiksCube1dArray() {
    for (std::size_t i = 0; i < kStickerCount; ++i) {
        stickers_[i] = solvedColor(kAllFaces[i / kStickersPerFace]);
    }
}

Color RubiksCube1dArray::getColor(Face face, std::size_t row, std::size_t col) const {
    assert(row < kSize && col < kSize);
    return stickers_[indexOf(face, row, col)];
}

void RubiksCube1dArray::setColor(Face face, std::size_t row, std::size_t col, Color color) {
    assert(row < kSize && col < kSize);
    assert(!isCenter(row, col) || color == solvedColor(face));
    stickers_[indexOf(face, row, col)] = color;
}

void RubiksCube1dArray::apply(Move move) {
    // n quarter turns move every sticker n places along its cycle, so U, U2 and U' all cost the
    // same: 20 reads and 20 writes.
    const auto turns = static_cast<std::size_t>(quarterTurns(move));
    for (const Cycle& cycle : kCycles[toIndex(face(move))]) {
        const std::array<Color, 4> old{stickers_[cycle[0]], stickers_[cycle[1]],
                                       stickers_[cycle[2]], stickers_[cycle[3]]};
        for (std::size_t k = 0; k < 4; ++k) {
            stickers_[cycle[(k + turns) % 4]] = old[k];
        }
    }
}

bool RubiksCube1dArray::isSolved() const {
    return std::ranges::all_of(kAllFaces, [this](Face face) {
        const auto stickers =
            std::span{stickers_}.subspan(toIndex(face) * kStickersPerFace, kStickersPerFace);
        return std::ranges::all_of(stickers,
                                   [face](Color color) { return color == solvedColor(face); });
    });
}

std::size_t RubiksCube1dArray::hash() const noexcept {
    return hashStickers(stickers_);
}

}  // namespace cubecore
