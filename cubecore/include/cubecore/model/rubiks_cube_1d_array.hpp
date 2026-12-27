#pragma once

#include <array>
#include <cstddef>
#include <functional>

#include "cubecore/model/face.hpp"
#include "cubecore/model/facelets.hpp"
#include "cubecore/model/move.hpp"
#include "cubecore/model/rubiks_cube.hpp"

namespace cubecore {

/// All 54 stickers in one flat array: sticker (face, row, col) is at face * 9 + row * 3 + col,
/// the same order as a facelet string.
///
/// With a single index per sticker, a face turn no longer needs code of its own. It's a small
/// table: a quarter turn moves 20 stickers in five cycles of four, and one loop applies any of
/// the 18 moves.
///
/// Size: 54 bytes of stickers, like the 3D array.
class RubiksCube1dArray final : public RubiksCube {
public:
    using State = std::array<Color, kStickerCount>;

    /// A solved cube.
    RubiksCube1dArray();

    [[nodiscard]] static constexpr std::size_t indexOf(Face face, std::size_t row,
                                                       std::size_t col) noexcept {
        return toIndex(face) * 9 + row * 3 + col;
    }

    [[nodiscard]] Color getColor(Face face, std::size_t row, std::size_t col) const override;
    void setColor(Face face, std::size_t row, std::size_t col, Color color) override;
    void apply(Move move) override;
    [[nodiscard]] bool isSolved() const override;

    [[nodiscard]] std::size_t hash() const noexcept;

    friend bool operator==(const RubiksCube1dArray& a, const RubiksCube1dArray& b) {
        return a.stickers_ == b.stickers_;
    }

private:
    State stickers_{};
};

}  // namespace cubecore

template <>
struct std::hash<cubecore::RubiksCube1dArray> {
    std::size_t operator()(const cubecore::RubiksCube1dArray& cube) const noexcept {
        return cube.hash();
    }
};
