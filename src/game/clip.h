// The renderer's 2D clipper (0x06019a08-0x0601a7d3, src/game/code_06019.cpp and code_0601a.cpp): helpers both
// halves share. A screen point is a longword, X in the high word and Y in the low word, as the vertex buffer and
// the VDP1 command (+12..+24) hold it.
#pragma once

#include <cstdint>
#include <cstdlib>

#include "game/port.h"

namespace stratos::game::clip {

inline int x(std::uint32_t point) { return std::int16_t(point >> 16); }
inline int y(std::uint32_t point) { return std::int16_t(point); }

// The distance the clipper picks a first point by: |X| + |Y|.
inline int distance(std::uint32_t point) { return std::abs(x(point)) + std::abs(y(point)); }

// The command `cmd`'s four points from `p`, with the point `first` (0-3) made the first by mirroring the polygon:
// 1 swaps the points in pairs (1, 0, 3, 2) and flips the texture horizontally (bit 4 of the control word), 2 turns
// it half round (2, 3, 0, 1) and flips both ways, 3 reverses them (3, 2, 1, 0) and flips it vertically.
inline void put_points(std::uint32_t cmd, int first, const std::uint32_t (&p)[4]) {
    static constexpr int order[4][4] = {{0, 1, 2, 3}, {1, 0, 3, 2}, {2, 3, 0, 1}, {3, 2, 1, 0}};
    static constexpr std::uint8_t flip[4] = {0, 0x10, 0x30, 0x20};
    for (std::uint32_t i = 0; i < 4; ++i) G<std::uint32_t>(cmd + 12 + 4 * i) = p[order[first][i]];
    if (first != 0) G<std::uint8_t>(cmd + 1) = std::uint8_t(G<std::uint8_t>(cmd + 1) ^ flip[first]);
}

}  // namespace stratos::game::clip
