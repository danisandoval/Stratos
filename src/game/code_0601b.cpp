// Ported functions at 0x0601B000-0x0601BFFF: the angle of a vector and the square root.
#include <utility>

#include "game/fixed.h"
#include "game/functions.h"
#include "game/hw.h"
#include "game/quirks.h"
#include "game/wide.h"

namespace stratos::game {

// The VDP1 command list of a frame (commands at 0x060C0000, 32 bytes each, numbered in 8-byte units): the polygons
// each CPU queued in its depth buckets (counts: one byte per bucket, two per entry, at 0x060E0000 master /
// 0x060E2000 slave; entries: 16 bytes per bucket at 0x2020xxxx / 0x2022xxxx) linked from the farthest bucket to the
// nearest. A polygon may span consecutive commands (the clipper's splits); its last has jump bits (control word
// bits 12-14) and gets the link.
namespace {

constexpr std::uint32_t kCommandLinks = 0x060c0002;
constexpr std::uint32_t kMasterCounts = 0x060e1ffc, kMasterEntries = 0x2021fff0;
constexpr std::uint32_t kSlaveCounts = 0x060e3ffc, kSlaveEntries = 0x2023fff0;
constexpr int kBucketWords = 0x800;

// The link word of the first command from unit `index` on with jump bits.
std::uint32_t link_of(std::uint32_t index) {
    std::uint32_t at = kCommandLinks + index * 8;
    while ((G<byte>(at - 2) & 0x70) == 0) at += 32;
    return at;
}

}  // namespace

// 0x0601b074: link the queued polygons after command `index` (r8): the `count` (r7) longwords of bucket counts
// from `counts` (r10) down, each cleared, its four buckets (low byte first) with entries `stride` (r6) bytes apart
// from `entries` (r11) down; each entry linked from the last command (link_of). Returns the last entry (r8).
uint f_0601b074(uint index, uint counts, uint entries, int stride, int count) {
    std::uint32_t last = index;
    do {
        std::uint32_t c = G<uint>(counts);
        if (c != 0) {
            G<uint>(counts) = 0u;
            c >>= 1;
            for (int b = 0; b < 4; ++b, c >>= 8, entries -= std::uint32_t(stride)) {
                std::uint32_t at = entries;
                for (uint n = c & 0xff; n != 0; --n, at += 2) {
                    const ushort e = G<ushort>(at);
                    G<ushort>(link_of(last)) = e;
                    last = e;
                }
            }
        } else {
            entries -= std::uint32_t(stride) * 4;
        }
        counts -= 4;
    } while (--count != 0);
    return last;
}

// 0x0601b148: as 0x0601b074 for the two-player split screen, where each count longword holds the buckets of both
// views alternately: its bytes 0 and 2 are linked on from `b` (r9), bytes 1 and 3 from `a` (r8). Returns the last
// entries (r8, r9).
Sh2Pair f_0601b148(uint a, uint b, uint counts, uint entries, int stride, int count) {
    do {
        std::uint32_t c = G<uint>(counts);
        if (c != 0) {
            G<uint>(counts) = 0u;
            c >>= 1;
            for (int k = 0; k < 4; ++k, c >>= 8, entries -= std::uint32_t(stride)) {
                uint& last = (k & 1) != 0 ? a : b;
                std::uint32_t at = entries;
                for (uint n = c & 0xff; n != 0; --n, at += 2) {
                    const ushort e = G<ushort>(at);
                    G<ushort>(link_of(last)) = e;
                    last = e;
                }
            }
        } else {
            entries -= std::uint32_t(stride) * 4;
        }
        counts -= 4;
    } while (--count != 0);
    return {a, b};
}

// 0x0601b284: build the frame's VDP1 command list: the frame commands (0x0601b594, 0x0601b604 from the values at
// 0x0601B364), the slave's polygons linked after command 0x28 (job 0x0601b328), the master's after 0x3C ending at
// 0x2C (return), and the slave's last linked to the master's first (0x0601b4ec, 0x2C when it has none).
void f_0601b284() {
    wide::seal();
    f_06017bac();
    G<undefined1>(0xfffffe92) = 0x11;
    f_0601b594();
    f_0601b604(0x060c0100, 0x0601b364);
    G<uint>(0x202a4000 + 4) = 0x28u;
    f_06017b90(0x0601b328);
    const int first = f_0601b4ec(kMasterCounts, kMasterEntries, kBucketWords);
    const std::uint32_t last = f_0601b074(0x3c, kMasterCounts, kMasterEntries, 16, kBucketWords);
    G<ushort>(link_of(last)) = ushort(0x2c);
    f_06017bac();
    G<undefined1>(0xfffffe92) = 0x11;
    f_0601b4d0(G<uint>(0x202a4000 + 4), uint(first));
}

// 0x0601b328 (slave job posted by 0x0601b284): link the slave's polygons after the command in the mailbox (+4),
// which gets the last.
void f_0601b328() {
    hw::AsSlave slave;
    G<undefined1>(0xfffffe92) = 0x11;
    const uint start = G<uint>(0x202a4000 + 4);
    G<uint>(0x202a4000 + 4) = f_0601b074(start, kSlaveCounts, kSlaveEntries, 16, kBucketWords);
}

// 0x0601b370: the two-player frame's VDP1 command list: the frame commands (0x0601b5b8), the two views' clipping and
// local coordinates (0x0601b604 at 0x060C0100 / 0x060C0200 from 0x0601B4B8 / 0x0601B4C4) and 0x0601b63a at
// 0x060C0300; the slave links its polygons after commands 0x28 / 0x48 (job 0x0601b458), the master after 0x3C / 0x5C
// ending at 0x2C / 0x4C (returns), and the slave's last are linked to the master's first of each view (0x0601b528).
void f_0601b370() {
    wide::seal(true);
    f_06017bac();
    G<undefined1>(0xfffffe92) = 0x11;
    f_0601b5b8();
    f_0601b604(0x060c0100, 0x0601b4b8);
    f_0601b604(0x060c0200, 0x0601b4c4);
    f_0601b63a(0x060c0300);
    G<uint>(0x202a4000 + 4) = 0x28u;
    G<uint>(0x202a4000 + 8) = 0x48u;
    f_06017b90(0x0601b458);
    const Sh2Pair first = f_0601b528(kMasterCounts, kMasterEntries, kBucketWords);
    const Sh2Pair last = f_0601b148(0x3c, 0x5c, kMasterCounts, kMasterEntries, 16, kBucketWords);
    G<ushort>(link_of(last.a)) = ushort(0x2c);
    G<ushort>(link_of(last.b)) = ushort(0x4c);
    f_06017bac();
    G<undefined1>(0xfffffe92) = 0x11;
    f_0601b4d0(G<uint>(0x202a4000 + 4), first.a);
    f_0601b4d0(G<uint>(0x202a4000 + 8), first.b);
}

// 0x0601b458 (slave job posted by 0x0601b370): link the slave's polygons of both views after the commands in the
// mailbox (+4, +8), which get the last.
void f_0601b458() {
    hw::AsSlave slave;
    G<undefined1>(0xfffffe92) = 0x11;
    const Sh2Pair last = f_0601b148(G<uint>(0x202a4000 + 4), G<uint>(0x202a4000 + 8), kSlaveCounts, kSlaveEntries, 16,
                                    kBucketWords);
    G<uint>(0x202a4000 + 4) = last.a;
    G<uint>(0x202a4000 + 8) = last.b;
}

// 0x0601b4d0: link the first command from unit `index` (r4) on with jump bits to `link` (r5).
void f_0601b4d0(uint index, uint link) { G<ushort>(link_of(index)) = ushort(link); }

// 0x0601b4ec: the first polygon the list draws: the first entry of the farthest bucket with any (from `counts`
// (r10) and `entries` (r11) down over `count` (r7) longwords; the counts are left as they are), or 0x2C when there
// is none.
int f_0601b4ec(uint counts, uint entries, int count) {
    do {
        std::uint32_t c = G<uint>(counts);
        counts -= 4;
        if (c != 0) {
            c >>= 1;
            for (int b = 0; b < 3; ++b, c >>= 8, entries -= 16)
                if (c & 0xff) return G<short>(entries);
            return G<short>(entries);
        }
        entries -= 64;
    } while (--count != 0);
    return 0x2c;
}

// 0x0601b528: the first polygon of each two-player view (counts `counts` r10 and entries `entries` r11 down over
// `count` r7 longwords, left as they are): view A (bytes 1 and 3, entries from -16) in r0, 0x2C when it has none;
// view B (bytes 0 and 2) in r1, 0x4C when none.
Sh2Pair f_0601b528(uint counts, uint entries, int count) {
    const auto first = [counts, entries, count](uint low_mask, uint high_mask, std::uint32_t at, int none) {
        std::uint32_t c = counts;
        for (int n = count; n != 0; --n) {
            const std::uint32_t v = G<uint>(c);
            c -= 4;
            if (v & low_mask) return int(G<short>(at));
            at -= 32;
            if (v & high_mask) return int(G<short>(at));
            at -= 32;
        }
        return none;
    };
    const uint a = uint(first(0x0000ff00u, 0xff000000u, entries - 16, 0x2c));
    const uint b = uint(first(0x000000ffu, 0x00ff0000u, entries, 0x4c));
    return {a, b};
}

// 0x0601b594: the frame's first commands: system clipping (0x15F x 0xDF) at unit 0, a call of unit 0x20 at unit
// 4 (skipped command), the end at unit 8.
void f_0601b594() {
    G<ushort>(0x060c0000) = ushort(9);
    G<uint>(0x060c0014) = 0x015f00dfu;
    G<ushort>(0x060c0020) = ushort(0x6000);
    G<ushort>(0x060c0022) = ushort(0x20);
    G<ushort>(0x060c0040) = ushort(0x8000);
}

// 0x0601b5b8: the two-player frame's first commands: system clipping (0x15F x 0xDF) at unit 0, calls of units 0x60,
// 0x20 and 0x40 at units 4, 8 and 0xC (the two views' order flips each frame with the byte 0x060D0088, inverted
// here: 0x40 then 0x20 when its bit 0 is set), the end at unit 0x10.
void f_0601b5b8() {
    const byte flip = byte(~G<byte>(0x060d0088).get());
    G<byte>(0x060d0088) = flip;
    ushort first = 0x20, second = 0x40;
    if ((flip & 1) != 0) std::swap(first, second);
    G<ushort>(0x060c0000) = ushort(9);
    G<uint>(0x060c0014) = 0x015f00dfu;
    G<ushort>(0x060c0020) = ushort(0x6000);
    G<ushort>(0x060c0022) = ushort(0x60);
    G<ushort>(0x060c0040) = ushort(0x6000);
    G<ushort>(0x060c0042) = first;
    G<ushort>(0x060c0060) = ushort(0x6000);
    G<ushort>(0x060c0062) = second;
    G<ushort>(0x060c0080) = ushort(0x8000);
}

// 0x0601b604: the commands at `cmd` (r4) from the values at `values` (r5): user clipping (+12, +20 from the first
// two), local coordinates (+12 from the third), a jump (link 0) for the slave's polygons, a return, and at +0xE0
// the jump the master's polygons start from.
void f_0601b604(uint cmd, uint values) {
    G<ushort>(cmd) = ushort(8);
    G<uint>(cmd + 12) = G<uint>(values).get();
    G<uint>(cmd + 20) = G<uint>(values + 4).get();
    G<ushort>(cmd + 32) = ushort(0x0a);
    G<uint>(cmd + 32 + 12) = G<uint>(values + 8).get();
    G<ushort>(cmd + 64) = ushort(0x5000);
    G<ushort>(cmd + 66) = ushort(0);
    G<ushort>(cmd + 96) = ushort(0x7000);
    G<ushort>(cmd + 224) = ushort(0x5000);
}

// 0x0601b63a: the commands at `cmd` (r4) for the split screen's shared part: user clipping to the whole screen
// (0 to 0x15F x 0xDF), local coordinates 0, the command at 0x0601B698 (six longwords at +0, +4, +12..+24), a return.
void f_0601b63a(uint cmd) {
    G<ushort>(cmd) = ushort(8);
    G<uint>(cmd + 12) = 0u;
    G<uint>(cmd + 20) = 0x015f00dfu;
    G<ushort>(cmd + 32) = ushort(0x0a);
    G<uint>(cmd + 32 + 12) = 0u;
    const std::uint32_t src = 0x0601b698, dst = cmd + 64;
    G<uint>(dst) = G<uint>(src).get();
    G<uint>(dst + 4) = G<uint>(src + 4).get();
    G<uint>(dst + 12) = G<uint>(src + 8).get();
    G<uint>(dst + 16) = G<uint>(src + 12).get();
    G<uint>(dst + 20) = G<uint>(src + 16).get();
    G<uint>(dst + 24) = G<uint>(src + 20).get();
    G<ushort>(cmd + 96) = ushort(0x7000);
}

// 0x0601b6b0: the cosine of `radians` (r4, 16.16): the sine (0x0601b6b4) a quarter turn on (r0).
int f_0601b6b0(int radians) { return f_0601b6b4(std::int32_t(uint(radians) + 0x19220u)); }

// 0x0601b6b4: the sine of `radians` (r4, 16.16) by a series (r0): the angle brought into -pi..pi, x = |a| - pi/2,
// 1 - x^2 / 2 plus the high half of the coefficients at 0x0601B750 times x^12, x^10, x^8, x^6, x^4; negated for a
// negative angle; 0 for 0.
int f_0601b6b4(int radians) {
    if (radians == 0) return 0;
    std::int32_t a = radians;
    while (a > 0x3243f) a -= 0x6487f;
    while (a < -0x3243f) a += 0x6487f;
    const std::int32_t x = std::int32_t(uint(a >= 0 ? a : std::int32_t(0u - uint(a))) - 0x19220u);
    const std::int32_t x2 = sh2::fixmul(x, x);
    std::int32_t powers[5];  // x^12, x^10, x^8, x^6, x^4 (the stack from its new top up)
    std::int32_t p = sh2::fixmul(x2, x2);
    for (int i = 4; i >= 0; --i) {
        powers[i] = p;
        if (i > 0) p = sh2::fixmul(x2, p);
    }
    std::int64_t sum = 0;
    for (uint i = 0; i < 5; ++i) sum += std::int64_t(G<int>(0x0601b750 + 4 * i)) * powers[i];
    const std::int32_t r = std::int32_t(0x10000u + (uint(std::int32_t(sum >> 32)) - uint(x2 >> 1)));
    return a < 0 ? std::int32_t(0u - uint(r)) : r;
}

// 0x0601b764: the sine (16.16) of `radians` (r4, 16.16): the 16-bit angle is the high half of its product with
// 0x28BE60DC, the sine the 2.14 table at 0x060A15A0 times 4 (r0).
int f_0601b764(int radians) { return f_0601b76c(std::uint32_t(sh2::mul_high(radians, 0x28be60dc))); }

// 0x0601b76c: the sine (16.16) of the 16-bit angle `angle` (r4): the 2.14 table at 0x060A15A0 times 4 (r0).
int f_0601b76c(uint angle) { return std::int32_t(G<short>(0x060a15a0 + ((angle >> 2) & 0x3ffc))) * 4; }

// 0x0601b794: the angle of (`x`, `y`) (r4, r5; 0x0601b7c0) in 16.16 radians (r0).
int f_0601b794(int x, int y) { return sh2::fixmul(f_0601b7c0(x, y), 0x6487f); }

// 0x0601b7c0: the angle (0x10000 a turn) of the vector (`x`, `y`) measured from the X axis towards Y: the octant
// from the signs and the larger component, the arctangent of smaller / larger from the table at 0x060A55A0
// (513 entries over 0..1). 0 for a zero vector.
int f_0601b7c0(int x, int y) {
    if ((x | y) == 0) return 0;
    int octant = 0;
    if (x < 0) {
        x = -x;
        octant = 8;
    }
    if (y < 0) {
        y = -y;
        octant += 4;
    }
    if (x < y) {
        std::swap(x, y);
        octant += 2;
    }
    const std::uint32_t q = std::uint32_t(sh2::div64(sh2::widen(y), x));
    const int a = G<short>(0x060a55a0 + ((q >> 6) & ~1u));
    switch (octant) {
    case 0: return a;
    case 2: return 0x4000 - a;
    case 4: return -a;
    case 6: return a - 0x4000;
    case 8: return 0x8000 - a;
    case 10: return 0x4000 + a;
    case 12: return a - 0x8000;
    default: return -0x4000 - a;
    }
}

// 0x0601b8cc: the square root of the 16.16 value `x` (16.16), by Newton steps on the division unit from
// max(x, 1.0). Negative values give -1.0.
uint f_0601b8cc(uint x) {
    const std::int32_t v = std::int32_t(x);
    if (v < 0) return uint(-0x10000);
    if (v == 0) return 0;
    std::uint32_t guess = v > 0x10000 ? std::uint32_t(v) : 0x10000;
    std::uint32_t last;
    do {
        last = guess;
        const std::uint32_t q = std::uint32_t(sh2::div64(sh2::widen(v), std::int32_t(guess)));
        guess = (guess + q) >> 1;
    } while (std::int32_t(last) > std::int32_t(guess));
    return last;
}

// 0x0601b8a4: the distance between the points `a` and `b` (r4, r5): the square root (0x0601b8cc) of the middle
// 32 bits of the sum of squared differences (r0).
int f_0601b8a4(Ptr<int> a, Ptr<int> b) {
    std::int64_t sum = 0;
    for (std::int32_t i = 0; i < 3; ++i) {
        const std::int32_t d = a[i] - b[i];
        sum += std::int64_t(d) * d;
    }
    return std::int32_t(f_0601b8cc(uint(sh2::mid(sum))));
}

// 0x0601b910: the 16.16 dot product of the vectors `a` (r4) and `b` (r5): the middle 32 bits of the MAC sum (r0).
int f_0601b910(Ptr<int> a, Ptr<int> b) {
    const std::int64_t sum = std::int64_t(a[0].get()) * b[0].get() + std::int64_t(a[1].get()) * b[1].get() +
                             std::int64_t(a[2].get()) * b[2].get();
    return sh2::mid(sum);
}

// 0x0601b924: the cross product `a` x `b` (r4, r5) into `out` (r6), 16.16. Each negated term passes through the word
// below the stack pointer, where an interrupt can replace it with SR (quirks.h: replayed only for comparisons).
void f_0601b924(Ptr<int> a, Ptr<int> b, Ptr<int> out) {
    const int call = stack_quirk_call();
    auto neg = [&](int slot, std::int32_t v) { return stack_quirk_term(call, slot, std::int32_t(0u - std::uint32_t(v))); };
    out[0] = sh2::mid(std::int64_t(a[1]) * b[2] + std::int64_t(neg(0, a[2])) * b[1]);
    out[1] = sh2::mid(std::int64_t(a[2]) * b[0] + std::int64_t(neg(1, a[0])) * b[2]);
    out[2] = sh2::mid(std::int64_t(a[0]) * b[1] + std::int64_t(neg(2, a[1])) * b[0]);
}

// 0x0601b97c: the point `v` (r5) through the matrix `m` (r4): out (r6) = each row's 16.16 dot product with it plus
// the row's translation.
void f_0601b97c(Ptr<int> m, Ptr<int> v, Ptr<int> out) {
    for (std::int32_t row = 0; row < 3; ++row) {
        const std::int64_t sum = std::int64_t(m[row * 4].get()) * v[0].get() +
                                 std::int64_t(m[row * 4 + 1].get()) * v[1].get() +
                                 std::int64_t(m[row * 4 + 2].get()) * v[2].get();
        out[row] = std::int32_t(std::uint32_t(sh2::mid(sum)) + std::uint32_t(m[row * 4 + 3].get()));
    }
}

// 0x0601b9c4: the direction `v` (r5) turned by the matrix `m` (r4), without its translation, into `out` (r6).
void f_0601b9c4(Ptr<int> m, Ptr<int> v, Ptr<int> out) {
    for (std::int32_t row = 0; row < 3; ++row) {
        const std::int64_t sum = std::int64_t(m[row * 4].get()) * v[0].get() +
                                 std::int64_t(m[row * 4 + 1].get()) * v[1].get() +
                                 std::int64_t(m[row * 4 + 2].get()) * v[2].get();
        out[row] = sh2::mid(sum);
    }
}

// 0x0601ba04: the four cubic B-spline weights at `t` (r4, 0..1.0) into `out` (r5): (1-t)^3/6, t^3/2 - t^2 + 2/3,
// -t^3/2 + t^2/2 + t/2 + 1/6, t^3/6 (the sixths as high halves of products with 0x2AAAAAAA).
void f_0601ba04(int t, Ptr<int> out) {
    const std::int32_t t2 = sh2::fixmul(t, t);
    const std::int32_t t3 = sh2::fixmul(t, t2);
    const std::int32_t u = 0x10000 - t;
    const std::int32_t u3 = sh2::fixmul(u, sh2::fixmul(u, u));
    out[0] = sh2::mul_high(0x2aaaaaaa, u3);
    out[1] = (t3 >> 1) - t2 + 0xaaaa;
    out[2] = (std::int32_t(0u - std::uint32_t(t3)) >> 1) + (t2 >> 1) + (t >> 1) + 0x2aaa;
    out[3] = sh2::mul_high(t3, 0x2aaaaaaa);
}

// 0x0601ba6c: the angles from the point `from` (r4) to `to` (r5): returns minus the angle of (the horizontal
// distance, `from`'s height less `to`'s), both halved (0x0601b8a4, 0x0601b7c0; the SH-2 code pops r4 and r5 swapped
// before the height difference) in r0; the heading, the angle of (dx, dz) less a quarter turn, in r1 (here into
// `heading`).
int f_0601ba6c(Ptr<int> from, Ptr<int> to, Ptr<int> heading) {
    const int yaw = f_0601b7c0(to[0] - from[0], to[2] - from[2]);
    SatStack frame;
    const Ptr<int> a = frame.alloc<int>(3);
    const Ptr<int> b = frame.alloc<int>(3);
    a[0] = from[0] >> 1;
    a[1] = 0;
    a[2] = from[2] >> 1;
    b[0] = to[0] >> 1;
    b[1] = 0;
    b[2] = to[2] >> 1;
    const int distance = f_0601b8a4(a, b);
    const int pitch = f_0601b7c0(distance, (from[1] - to[1]) >> 1);
    *heading = yaw - 0x4000;
    return -pitch;
}

// The task blocks: 0x80 bytes each from `first` (r14): +0 the task (run with r14 = GBR = its block; 0 for none),
// +4 the previous block, +8 the next, +68 the task's state word, +70 its index.

// 0x0601bb02: run the `count` (r7) task blocks from `first` (r14): each block's task (+0) when set.
void f_0601bb02(uint first, int count) {
    std::uint32_t block = first;
    do {
        const std::uint32_t task = G<uint>(block);
        if (task != 0) call(task, 0, block);
        block += 0x80;
    } while (--count != 0);
}

// 0x0601bb5c: set up `count` (r7) task blocks from `first` (r14) for the task `task` (r4): +0 the task, +4 the
// previous block (0 for the first), +68 state 0, +70 the index, +8 the next block (0 after the last).
void f_0601bb5c(uint task, uint first, int count) {
    std::uint32_t block = first, prev = 0;
    std::int32_t index = 0;
    do {
        G<uint>(block) = task;
        G<uint>(block + 4) = prev;
        G<short>(block + 68) = 0;
        G<short>(block + 70) = short(index++);
        prev = block;
        G<uint>(block + 8) = block + 0x80;
        block += 0x80;
    } while (--count != 0);
    G<uint>(prev + 8) = 0;
}

// The scene's object list: 64-byte nodes taken from 0x060E4000 (+0 the handler, 0 for a free node; +4 the next
// node, +8 the previous), first at 0x060D0078 and last at 0x060D007C.
namespace {
constexpr std::uint32_t kListFirst = 0x060d0078, kListLast = 0x060d007c;
}  // namespace

// 0x0601bbdc: empty the scene's object list.
void f_0601bbdc() {
    G<uint>(kListFirst) = 0u;
    G<uint>(kListLast) = 0u;
}

// 0x0601bbe8: run the scene's object list in order: each node's handler with the node in r14 and GBR.
void f_0601bbe8() {
    for (std::uint32_t node = G<uint>(kListFirst); node != 0; node = G<uint>(node + 4)) call(G<uint>(node), 0, node);
}

// 0x0601bc04: the first free node (handler 0) from 0x060E4000 on (no limit).
uint f_0601bc04() {
    std::uint32_t node = 0x060e4000;
    while (G<uint>(node) != 0) node += 64;
    return node;
}

// 0x0601bc20: add a node for `handler` (r4) at the end of the scene's object list; returns it.
uint f_0601bc20(uint handler) {
    const std::uint32_t node = f_0601bc04();
    G<uint>(node) = handler;
    const std::uint32_t last = G<uint>(kListLast);
    if (last != 0) {
        G<uint>(last + 4) = node;
        G<uint>(kListLast) = node;
        G<uint>(node + 8) = last;
        G<uint>(node + 4) = 0u;
        return node;
    }
    G<uint>(kListFirst) = node;
    G<uint>(kListLast) = node;
    G<uint>(node + 8) = 0u;
    G<uint>(node + 4) = 0u;
    return node;
}

// 0x0601bc94: set up the course's scenery objects (`course`, r4, is passed on to 0x0601bf80, which ignores it):
// their data (0x0601bf80), the 128 object lists of the course (pointer table in work RAM-L at 0x00200000 by
// 0x060AA882) into the index at 0x060D0C00 and the objects at 0x060E4000 (0x0601bf18), then the course event
// (0x0601dc14).
void f_0601bc94(int course) {
    f_0601bf80();
    const std::uint32_t lists = G<std::uint32_t>(0x00200000 + std::uint32_t(std::int32_t(G<short>(0x060aa882))));
    f_0601bf18(lists, 0x060d0c00, 0x060e4000);
    f_0601dc14();
}

namespace {

// Run the scenery objects of the `count` lists whose ids (bytes) are at `ids`, with the view matrix `m`: of each
// list (index at 0x060D0C00: first object's offset at 0x060E4000, object count) every other object: the master
// starts at the first object when its parity word (+12) is 0, the slave when it is not, else both at the second;
// each object's handler (+0, none when 0) is called with it in r14 and GBR.
void run_scenery(std::uint32_t ids, int count, std::uint32_t m, bool master) {
    if (count == 0) sat::fatal("0x0601bcb8: no scenery lists (the SH-2 loop would not end)");
    do {
        const std::uint32_t index = 0x060d0c00 + std::uint32_t(G<byte>(ids)) * 4;
        ++ids;
        std::uint32_t n = G<ushort>(index + 2);
        if (n == 0) continue;
        std::uint32_t object = 0x060e4000 + std::uint32_t(G<ushort>(index));
        const bool odd = G<short>(object + 12) != 0;
        if (odd == master) {
            --n;
            object += 64;
        }
        n = (n >> 1) + (n & 1);
        for (; n != 0; --n, object += 128) {
            const std::uint32_t handler = G<uint>(object);
            if (handler != 0) call(handler, m, object);
        }
    } while (--count != 0);
}

}  // namespace

// 0x0601bcb8: draw the course's scenery of the `count` (r5) lists whose ids are at `ids` (r4): car 0's flag
// (0x0601bd3e), the slave's half (job 0x0601bd52: every other object, view matrix 0x060D1800), the master's half
// (0x060D1000); then the course event's handler at 0x060EFE00 when there is one.
void f_0601bcb8(Ptr<byte> ids, int count) {
    f_0601bd3e();
    f_06017bac();
    G<uint>(0x202a4000 + 4) = ids.addr;
    G<uint>(0x202a4000 + 8) = std::uint32_t(count);
    f_06017b90(0x0601bd52);
    run_scenery(ids.addr, count, 0x060d1000, true);
    const std::uint32_t event = G<uint>(0x060efe00);
    if (event != 0) call(event, 0x060d1000, 0x060efe00);
}

// 0x0601bd3e: 0x060D0114 = 1 when the byte at 0x060B00C5 is 0, else 0.
void f_0601bd3e() { G<byte>(0x060d0114) = byte(G<byte>(0x060b00c5) == 0 ? 1 : 0); }

// 0x0601bd52 (slave job posted by 0x0601bcb8): the slave's half of the scenery (lists and count from the mailbox,
// view matrix 0x060D1800).
void f_0601bd52() {
    hw::AsSlave slave;
    G<undefined1>(0xfffffe92) = 0x11;
    run_scenery(G<uint>(0x202a4000 + 4), G<int>(0x202a4000 + 8), 0x060d1800, false);
}

// 0x0601bdf8: the two-player course's scenery (r4, the course, ignored): 0x0601bf80, then the lists of the
// course (0x060AA882, a byte offset at 0x00200010) built twice: index 0x060D0C00 / objects 0x060E4000 for car 0's
// view, 0x060D0E00 / 0x060EA000 for car 1's.
void f_0601bdf8(int) {
    f_0601bf80();
    const std::uint32_t at = 0x00200010 + std::uint32_t(std::int32_t(G<short>(0x060aa882)));
    f_0601bf18(G<std::uint32_t>(at), 0x060d0c00, 0x060e4000);
    f_0601bf18(G<std::uint32_t>(at), 0x060d0e00, 0x060ea000);
}

namespace {
// The scenery of one two-player view: of each of the `count` lists whose ids (bytes) are at `ids`, every object (64
// bytes apart from `objects` + the list's offset at `index`; the count beside it) with a handler (+0) is run with
// it in r14 and GBR and the view matrix `m`.
void run_view_scenery(std::uint32_t ids, int count, std::uint32_t index, std::uint32_t objects, std::uint32_t m) {
    if (count == 0) sat::fatal("0x0601be3c: no scenery lists (the SH-2 loop would not end)");
    do {
        const std::uint32_t entry = index + std::uint32_t(G<byte>(ids)) * 4;
        ++ids;
        std::uint32_t n = G<ushort>(entry + 2);
        if (n == 0) continue;
        for (std::uint32_t object = objects + std::uint32_t(G<ushort>(entry)); n != 0; --n, object += 64) {
            const std::uint32_t handler = G<uint>(object);
            if (handler != 0) call(handler, m, object);
        }
    } while (--count != 0);
}
}  // namespace

// 0x0601be3c: the two-player course's scenery: car 0's view (lists `ids` r4, `count` r5; index 0x060D0C00, objects
// 0x060E4000, matrix 0x060D1000) on the master, car 1's (`ids2` r6, `count2` r7 through the mailbox; 0x060D0E00,
// 0x060EA000, 0x060D1800) on the slave (job 0x0601be9a).
void f_0601be3c(Ptr<byte> ids, int count, uint ids2, int count2) {
    f_06017bac();
    G<uint>(0x202a4000 + 4) = ids2;
    G<uint>(0x202a4000 + 8) = std::uint32_t(count2);
    f_06017b90(0x0601be9a);
    run_view_scenery(ids.addr, count, 0x060d0c00, 0x060e4000, 0x060d1000);
}

// 0x0601be9a (slave job posted by 0x0601be3c): car 1's view of the scenery.
void f_0601be9a() {
    hw::AsSlave slave;
    G<undefined1>(0xfffffe92) = 0x11;
    run_view_scenery(G<uint>(0x202a4000 + 4), G<int>(0x202a4000 + 8), 0x060d0e00, 0x060ea000, 0x060d1800);
}

// 0x0601bf18: build the scenery objects from the 128 lists at `lists` (r4, pointers): for each list, its first
// object's byte offset and its object count (two words) into `index` (r5); each record (a word, the type word, five
// longwords) becomes a 64-byte object at `objects` (r6): +0 the handler of its type (table at 0x0601BFEC), +12 a
// word alternating 1, 0, ... over all objects, +16 / +36 / +20 / +24 / +28 the five longwords.
void f_0601bf18(uint lists, uint index, uint objects) {
    std::uint32_t serial = 1, offset = 0;
    for (std::uint32_t list = 0; list < 0x80; ++list) {
        std::uint32_t rec = G<std::uint32_t>(lists + list * 4);
        const std::uint32_t count = G<std::uint32_t>(rec);
        rec += 4;
        G<undefined2>(index) = undefined2(offset);
        G<undefined2>(index + 2) = undefined2(count);
        index += 4;
        for (std::uint32_t i = 0; i < count; ++i, offset += 0x40, rec += 24) {
            const std::uint32_t obj = objects + offset;
            const std::int32_t type = G<short>(rec + 2);
            G<undefined4>(obj) = G<undefined4>(0x0601bfec + std::uint32_t(type) * 4).get();
            G<undefined2>(obj + 12) = undefined2(serial & 1);
            ++serial;
            G<undefined4>(obj + 16) = G<undefined4>(rec + 4).get();
            G<undefined4>(obj + 36) = G<undefined4>(rec + 8).get();
            G<undefined4>(obj + 20) = G<undefined4>(rec + 12).get();
            G<undefined4>(obj + 24) = G<undefined4>(rec + 16).get();
            G<undefined4>(obj + 28) = G<undefined4>(rec + 20).get();
        }
    }
}

// 0x0601bf80: the scenery data: from the disc (bit 4 of 0x060AA803: the file list at 0x0601BFD0, 0x0600f550),
// else copied from the cartridge (the copy list at 0x0601BF98, 0x0601d624).
void f_0601bf80() {
    if (G<byte>(0x060aa803) & 0x10) f_0600f550(0x0601bfd0);
    else f_0601d624(P<int>(0x0601bf98));
}

}  // namespace stratos::game
