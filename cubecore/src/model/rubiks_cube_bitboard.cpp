#include "cubecore/model/rubiks_cube_bitboard.hpp"

#include <array>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>

#include "cubecore/model/sticker_hash.hpp"

namespace cubecore {

namespace {

using State = RubiksCubeBitboard::State;

constexpr int kBitsPerSticker = 8;
constexpr std::uint64_t kStickerMask = 0xFF;
constexpr std::uint64_t kSideMask = 0xFF'FF'FF;  // three stickers in a row

constexpr State kSolvedState = [] {
    State state{};
    for (const Face face : kAllFaces) {
        // Multiplying by 0x0101...01 copies the colour into all eight bytes.
        state[toIndex(face)] =
            static_cast<std::uint64_t>(solvedColor(face)) * 0x0101'0101'0101'0101ULL;
    }
    return state;
}();

/// Where the sticker at (row, col) sits in its face's word. The centre isn't stored (-1).
constexpr std::array<std::array<int, RubiksCube::kSize>, RubiksCube::kSize> kRingPosition{{
    {{0, 1, 2}},
    {{7, -1, 3}},
    {{6, 5, 4}},
}};

/// How far to shift a word to bring the sticker at (row, col), not the centre, to the bottom.
unsigned shiftOf(std::size_t row, std::size_t col) {
    return static_cast<unsigned>(kRingPosition[row][col] * kBitsPerSticker);
}

// The first ring position of each side of a face, going clockwise.
constexpr int kTop = 0;
constexpr int kRight = 2;
constexpr int kBottom = 4;
constexpr int kLeft = 6;

struct Side {
    Face face;
    int start;
};

/// The four sides each clockwise turn moves, in the order they travel: 0 -> 1 -> 2 -> 3 -> 0.
///
/// The array models have to read some strips backwards. Here that never happens: both the sides
/// and the rings run clockwise, and a turn keeps clockwise clockwise, so the first sticker of a
/// side always lands on the first sticker of the next.
constexpr std::array<std::array<Side, 4>, kFaceCount> kSides{{
    {{{Face::F, kTop}, {Face::L, kTop}, {Face::B, kTop}, {Face::R, kTop}}},              // U
    {{{Face::F, kRight}, {Face::U, kRight}, {Face::B, kLeft}, {Face::D, kRight}}},       // R
    {{{Face::U, kBottom}, {Face::R, kLeft}, {Face::D, kTop}, {Face::L, kRight}}},        // F
    {{{Face::F, kBottom}, {Face::R, kBottom}, {Face::B, kBottom}, {Face::L, kBottom}}},  // D
    {{{Face::U, kLeft}, {Face::F, kLeft}, {Face::D, kLeft}, {Face::B, kRight}}},         // L
    {{{Face::U, kTop}, {Face::L, kLeft}, {Face::D, kBottom}, {Face::R, kRight}}},        // B
}};

/// Turns face F by `Turns` clockwise quarter turns. Both are template parameters, so every
/// rotation distance and mask is a compile-time constant, and a half turn costs the same as a
/// quarter turn (each side simply travels two places instead of one).
template <Face F, int Turns>
void turn(State& faces) {
    constexpr const std::array<Side, 4>& kRoute = kSides[toIndex(F)];

    std::uint64_t& own = faces[toIndex(F)];
    own = std::rotl(own, 2 * kBitsPerSticker * Turns);

    const std::array<std::uint64_t, 4> old{
        faces[toIndex(kRoute[0].face)], faces[toIndex(kRoute[1].face)],
        faces[toIndex(kRoute[2].face)], faces[toIndex(kRoute[3].face)]};
    for (std::size_t k = 0; k < 4; ++k) {
        const Side from = kRoute[k];
        const Side to = kRoute[(k + Turns) % 4];
        const std::uint64_t mask = std::rotl(kSideMask, to.start * kBitsPerSticker);
        const std::uint64_t moved = std::rotl(old[k], (to.start - from.start) * kBitsPerSticker);
        std::uint64_t& target = faces[toIndex(to.face)];
        target = (target & ~mask) | (moved & mask);
    }
}

}  // namespace

RubiksCubeBitboard::RubiksCubeBitboard() noexcept : faces_{kSolvedState} {}

Color RubiksCubeBitboard::getColor(Face face, std::size_t row, std::size_t col) const {
    assert(row < kSize && col < kSize);
    if (isCenter(row, col)) {
        return solvedColor(face);
    }
    return static_cast<Color>((faces_[toIndex(face)] >> shiftOf(row, col)) & kStickerMask);
}

void RubiksCubeBitboard::setColor(Face face, std::size_t row, std::size_t col, Color color) {
    assert(row < kSize && col < kSize);
    if (isCenter(row, col)) {
        assert(color == solvedColor(face));
        return;
    }
    std::uint64_t& word = faces_[toIndex(face)];
    word &= ~(kStickerMask << shiftOf(row, col));
    word |= static_cast<std::uint64_t>(color) << shiftOf(row, col);
}

void RubiksCubeBitboard::apply(Move move) {
    // clang-format off
    switch (move) {
        case Move::U:      turn<Face::U, 1>(faces_); break;
        case Move::U2:     turn<Face::U, 2>(faces_); break;
        case Move::UPrime: turn<Face::U, 3>(faces_); break;
        case Move::R:      turn<Face::R, 1>(faces_); break;
        case Move::R2:     turn<Face::R, 2>(faces_); break;
        case Move::RPrime: turn<Face::R, 3>(faces_); break;
        case Move::F:      turn<Face::F, 1>(faces_); break;
        case Move::F2:     turn<Face::F, 2>(faces_); break;
        case Move::FPrime: turn<Face::F, 3>(faces_); break;
        case Move::D:      turn<Face::D, 1>(faces_); break;
        case Move::D2:     turn<Face::D, 2>(faces_); break;
        case Move::DPrime: turn<Face::D, 3>(faces_); break;
        case Move::L:      turn<Face::L, 1>(faces_); break;
        case Move::L2:     turn<Face::L, 2>(faces_); break;
        case Move::LPrime: turn<Face::L, 3>(faces_); break;
        case Move::B:      turn<Face::B, 1>(faces_); break;
        case Move::B2:     turn<Face::B, 2>(faces_); break;
        case Move::BPrime: turn<Face::B, 3>(faces_); break;
    }
    // clang-format on
}

bool RubiksCubeBitboard::isSolved() const {
    return faces_ == kSolvedState;
}

std::size_t RubiksCubeBitboard::hash() const noexcept {
    // Colours are 0..5, so the top half of every byte is zero. Shifting one face into the unused
    // half of another packs two faces into a word without losing anything: 6 words become 3.
    return hashWords(faces_[0] | (faces_[1] << 4U), faces_[2] | (faces_[3] << 4U),
                     faces_[4] | (faces_[5] << 4U));
}

}  // namespace cubecore
