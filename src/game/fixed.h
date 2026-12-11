// The game's fixed-point maths: SH-2 multiply/divide behaviour its 16.16 code is built on, and its 3 x 4 matrices
// and sine table. Game helpers, kept out of hw.h (hardware access only).
#pragma once

#include <cstdint>

#include "game/functions.h"
#include "game/port.h"

namespace stratos::game {

// SH-2 arithmetic the game's 16.16 fixed-point code is built on. The MAC unit runs with S = 0 (no saturation): a
// sum of products is a 64-bit sum.
namespace sh2 {

// dmuls.l a,b then xtrct MACH,MACL: the middle 32 bits of the 64-bit product (a 16.16 multiply).
inline std::int32_t fixmul(std::int32_t a, std::int32_t b) {
    return std::int32_t(std::uint32_t(std::uint64_t(std::int64_t(a) * b) >> 16));
}

// dmuls.l a,b then sts MACH: the high 32 bits of the product.
inline std::int32_t mul_high(std::int32_t a, std::int32_t b) { return std::int32_t((std::int64_t(a) * b) >> 32); }

// The middle 32 bits of a MAC sum (xtrct MACH,MACL).
inline std::int32_t mid(std::int64_t sum) { return std::int32_t(std::uint32_t(std::uint64_t(sum) >> 16)); }

// The division unit (DVSR 0xFFFFFF00, DVDNTH/DVDNTL 0xFFFFFF10/14): signed 64 / 32, quotient truncated towards
// zero. An overflow (or a zero divisor) leaves the largest value of the dividend's sign, as the unit does.
inline std::int32_t div64(std::int64_t dividend, std::int32_t divisor) {
    const bool negative = (dividend < 0) != (divisor < 0);
    if (divisor == 0) return negative ? INT32_MIN : INT32_MAX;
    const std::int64_t q = dividend / divisor;
    if (q > INT32_MAX) return INT32_MAX;
    if (q < INT32_MIN) return INT32_MIN;
    return std::int32_t(q);
}

// A 16.16 value shifted up 16 bits for the division unit (exts.w of its high half, its low half shifted up).
inline std::int64_t widen(std::int32_t v) { return std::int64_t(v) * 65536; }

// The square root (0x0601b8cc, 16.16) of a MAC sum of squares, as the game takes it: of the middle 32 bits while
// MACH < 0x8000, else of MACH alone, shifted up 8 bits, plus `round` (127 in most callers, 0 in some).
inline std::int32_t sqrt_of_sum(std::int64_t sum, std::int32_t round) {
    const std::int32_t high = std::int32_t(sum >> 32);
    if (high < 0x8000) return std::int32_t(f_0601b8cc(uint(mid(sum))));
    return std::int32_t(f_0601b8cc(uint(high)) << 8) + round;
}

}  // namespace sh2

// The game's matrices: three rows of four 16.16 longwords (16 bytes a row): X, Y and Z coefficients, translation.
namespace matrix {

// Rotate columns `a` and `b` of each row of the matrix at `m` by the angle with sine `s` and cosine `c`:
// a' = c*a - s*b, b' = s*a + c*b (64-bit sums of products, then their middle 32 bits).
inline void rotate_matrix(std::uint32_t m, std::uint32_t a, std::uint32_t b, std::int32_t s, std::int32_t c) {
    for (std::uint32_t row = 0; row < 3; ++row) {
        const std::uint32_t r = m + row * 16;
        const std::int32_t va = G<std::int32_t>(r + 4 * a), vb = G<std::int32_t>(r + 4 * b);
        G<std::int32_t>(r + 4 * a) = sh2::mid(std::int64_t(c) * va - std::int64_t(s) * vb);
        G<std::int32_t>(r + 4 * b) = sh2::mid(std::int64_t(s) * va + std::int64_t(c) * vb);
    }
}

struct SinCos {
    std::int32_t s, c;
};

// 0x06018058's lookup: a 16-bit angle (0x10000 a turn) to its sine and cosine (16.16), from the table of 16-bit
// pairs at 0x060A15A0 (4096 entries, values in 2.14).
inline SinCos sin_cos(std::uint32_t angle) {
    const std::uint32_t e = 0x060a15a0 + ((angle >> 2) & 0x3ffc);
    return {std::int32_t(G<short>(e)) * 4, std::int32_t(G<short>(e + 2)) * 4};
}

}  // namespace matrix

}  // namespace stratos::game
