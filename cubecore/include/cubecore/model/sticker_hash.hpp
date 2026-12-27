#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "cubecore/model/face.hpp"
#include "cubecore/model/facelets.hpp"
#include "cubecore/util/split_mix64.hpp"

namespace cubecore {

/// Hashes three 64-bit words one after another. mix64 maps different inputs to different outputs,
/// so two inputs that differ in only one word can never collide.
[[nodiscard]] constexpr std::size_t hashWords(std::uint64_t a, std::uint64_t b,
                                              std::uint64_t c) noexcept {
    return static_cast<std::size_t>(mix64(mix64(mix64(a) ^ b) ^ c));
}

/// Hash for the byte-per-sticker models. A colour needs only 3 bits, so 18 stickers (two faces)
/// fit in one 64-bit word and the whole cube in three, with nothing lost before the mixing.
[[nodiscard]] constexpr std::size_t hashStickers(
    const std::array<Color, kStickerCount>& stickers) noexcept {
    constexpr std::size_t kPerWord = 18;
    std::array<std::uint64_t, 3> words{};
    for (std::size_t i = 0; i < kStickerCount; ++i) {
        std::uint64_t& word = words[i / kPerWord];
        word = (word << 3U) | static_cast<std::uint64_t>(stickers[i]);
    }
    return hashWords(words[0], words[1], words[2]);
}

}  // namespace cubecore
