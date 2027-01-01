#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <span>

#include "cubecore/model/face.hpp"
#include "cubecore/model/move.hpp"

namespace cubecore {

/// Whether a search should try `next` right after a move of `previous`. Two kinds of sequence are
/// skipped because another sequence, no longer, always reaches the same position:
///
/// - **The same face twice.** U U2 is just U'.
/// - **Opposite faces in the "wrong" order.** U D and D U give the same position, so only U D,
///   R L and F B are tried (the face that comes first in URFDLB order goes first).
///
/// This cuts the average number of moves to try per position from 18 to about 13.35.
[[nodiscard]] constexpr bool canFollow(Face previous, Face next) noexcept {
    if (next == previous) {
        return false;
    }
    return next != opposite(previous) || toIndex(previous) < toIndex(next);
}

namespace detail {

struct MoveList {
    std::array<Move, kMoveCount> moves{};
    std::size_t size = 0;
};

/// Entry f: the moves worth trying after turning face f. The last entry: every move, for the
/// start of a search.
inline constexpr std::array<MoveList, kFaceCount + 1> kMovesAfter = [] {
    std::array<MoveList, kFaceCount + 1> lists{};
    for (std::size_t i = 0; i < lists.size(); ++i) {
        for (const Move move : kAllMoves) {
            if (i == kFaceCount || canFollow(static_cast<Face>(i), face(move))) {
                lists[i].moves[lists[i].size++] = move;
            }
        }
    }
    return lists;
}();

}  // namespace detail

/// The moves worth trying after turning `previous`, or all 18 at the start of a search. Looked up
/// in a compile-time table, so the search loop has nothing to test.
[[nodiscard]] constexpr std::span<const Move> movesAfter(std::optional<Face> previous) noexcept {
    const detail::MoveList& list = detail::kMovesAfter[previous ? toIndex(*previous) : kFaceCount];
    return std::span{list.moves}.first(list.size);
}

}  // namespace cubecore
