#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>

#include "cubecore/model/face.hpp"
#include "cubecore/model/move.hpp"
#include "cubecore/model/rubiks_cube.hpp"

namespace cubecore {

/// The fast model: each face is one 64-bit word holding its 8 outer stickers, 8 bits each.
///
/// The stickers go clockwise around the face from the top-left corner. Position p is byte p,
/// counted from the least significant:
///
///     0 1 2
///     7 . 3
///     6 5 4
///
/// - Turning the face clockwise moves every sticker two places around that ring: one 16-bit
///   rotation of the word.
/// - Any side of a face (top, right, bottom, left) is three bytes in a row, starting at 0, 2, 4
///   or 6. Moving a side onto a neighbour is a rotation and a mask.
///
/// Centres are not stored: face turns never move them, so the centre of face f is always
/// solvedColor(f).
///
/// Size: 6 x 8 = 48 bytes of stickers.
class RubiksCubeBitboard final : public RubiksCube {
public:
    using State = std::array<std::uint64_t, kFaceCount>;

    /// A solved cube.
    RubiksCubeBitboard() noexcept;

    [[nodiscard]] Color getColor(Face face, std::size_t row, std::size_t col) const override;
    void setColor(Face face, std::size_t row, std::size_t col, Color color) override;
    void apply(Move move) override;
    [[nodiscard]] bool isSolved() const override;

    /// The six words themselves, without the object's vtable pointer.
    [[nodiscard]] const State& state() const noexcept { return faces_; }
    [[nodiscard]] std::size_t hash() const noexcept;

    friend bool operator==(const RubiksCubeBitboard& a, const RubiksCubeBitboard& b) {
        return a.faces_ == b.faces_;
    }

private:
    State faces_;
};

}  // namespace cubecore

template <>
struct std::hash<cubecore::RubiksCubeBitboard> {
    std::size_t operator()(const cubecore::RubiksCubeBitboard& cube) const noexcept {
        return cube.hash();
    }
};
