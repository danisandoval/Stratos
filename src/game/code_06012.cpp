// Ported functions at 0x06012000-0x06012FFF: the race screen's per-frame parts (speed, time, lap times).
#include "game/fixed.h"
#include "game/functions.h"

namespace stratos::game {

namespace {
// 0x06012224's sequence: the three BCD bytes at `digits` + 1..3, both digits of each, at `a` / `b` (+6 apart).
void three_pairs(std::uint32_t digits, int base, uint mask, uint a, uint b) {
    f_0601223c(G<std::int8_t>(digits + 1), base, mask, a, b);
    a += 6;
    b += 6;
    f_0601223c(G<std::int8_t>(digits + 2), base, mask, a, b);
    a += 6;
    b += 6;
    f_0601223c(G<std::int8_t>(digits + 3), base, mask, a, b);
}
// The race screen's digits: 0x060A1000 holds the BCD value of each number (16-bit), 0x06011F90 the cell offset of
// each digit (bytes).
constexpr std::uint32_t kBcd = 0x060a1000, kDigitCells = 0x06011f90;
std::int32_t bcd(std::int32_t n) { return G<short>(kBcd + std::uint32_t(n * 2)); }
std::int32_t digit_cell(std::uint32_t d) { return G<std::int8_t>(kDigitCells + d); }
void time_at(uint digits, uint a, uint b);
}  // namespace

// 0x06012084: the speed of the car `car` (GBR; +148) in three digits at 0x25E3AC98 / 0x25E3AD18 (base 0x2090, 4 x
// digit): the high half of its product with 0x6C0000 (0x430000 when bit 0 of 0x0604000D is set) by 0x06012098.
void f_06012084(uint car) {
    const std::int32_t scale = (G<byte>(0x0604000d) & 1) ? 0x00430000 : 0x006c0000;
    f_06012088(car, 0x25e3ac98, 0x25e3ad18);
}

// 0x06012088: as 0x06012084 at `a` / `b` (r9 / r10).
void f_06012088(uint car, uint a, uint b) {
    const std::int32_t scale = (G<byte>(0x0604000d) & 1) ? 0x00430000 : 0x006c0000;
    f_06012098(sh2::mul_high(G<int>(car + 148), scale), a, b);
}

// 0x06012098: the number `value` (mach, 0..999) as BCD in three digits at `a` / `b` (r9 / r10; base 0x2090, 4 x digit,
// +2 at `b`); leading zeros blank.
void f_06012098(int value, uint a, uint b) {
    constexpr std::int32_t base = 0x2090;
    const std::uint32_t v = std::uint32_t(bcd(value));
    auto digit = [&](std::uint32_t at, std::uint32_t d) {
        G<undefined2>(a + at) = undefined2(std::int32_t(d) + base);
        G<undefined2>(b + at) = undefined2(std::int32_t(d) + base + 2);
    };
    if (std::int32_t(v) >= 0x100) {
        digit(0, ((v >> 8) << 2) & 60);
        digit(2, (v >> 2) & 60);
    } else {
        G<undefined2>(a) = 0;
        G<undefined2>(b) = 0;
        if (std::int32_t(v) >= 0x10) {
            digit(2, (v >> 2) & 60);
        } else {
            G<undefined2>(a + 2) = 0;
            G<undefined2>(b + 2) = 0;
        }
    }
    digit(4, (v << 2) & 60);
}

// 0x060120f0: the time left of the car `car` (+0x534: seconds << 8 | frames, at most 99 s) in two digits at
// 0x25E3A128 / 0x25E3A1A8 / 0x25E3A228 (base 0x21C2; the first blank under 10 s). At 5 s or less the digits use base
// 0x223A, and at frame 29 of each second the sound 19 is queued at 0x060AAA24 (count byte, at most 15).
void f_060120f0(uint car) {
    const std::uint32_t top = 0x25e3a128, middle = 0x25e3a1a8, bottom = 0x25e3a228;
    const std::uint32_t t = G<uint>(car + 0x534);
    const std::uint32_t frames = t & 0xff;
    std::int32_t seconds = std::int32_t(t >> 8);
    if (seconds > 99) seconds = 99;
    const std::int32_t v = bcd(seconds);
    std::int32_t base = 0x21c2;
    if (v >= 16) {
        f_06012166(digit_cell(std::uint32_t(v) >> 4), top, base, middle, bottom);
    } else {
        for (std::uint32_t at : {top, middle, bottom}) {
            G<undefined2>(at) = 0;
            G<undefined2>(at + 2) = 0;
        }
        if (v <= 5) {
            if (frames == 29) {
                constexpr std::uint32_t kQueue = 0x060aaa24;
                std::int32_t n = G<std::int8_t>(kQueue);
                if (n != 15) {
                    ++n;
                    G<byte>(kQueue) = byte(n);
                    G<byte>(kQueue + std::uint32_t(n)) = 19;
                }
            }
            base = 0x223a;
        }
    }
    f_06012166(digit_cell(std::uint32_t(v) & 0xf), top + 4, base, middle + 4, bottom + 4);
}

// 0x06012166: a digit `cell` (r0) plus `base` (r4) as six cells, two each at `top` (r3), `middle` (r5) and
// `bottom` (r7), stepping by 2 (as 0x06011f76).
void f_06012166(int cell, uint top, int base, uint middle, uint bottom) {
    std::int32_t v = cell + base;
    for (std::uint32_t a : {top, middle, bottom}) {
        G<undefined2>(a) = undefined2(v);
        G<undefined2>(a + 2) = undefined2(v + 2);
        v += 4;
    }
}

// 0x060121bc: the lap times of the car `car` (GBR): the current lap's (+200) record at +0x510 + 4 x lap at the
// screen words listed at 0x00298570 (two per lap) by 0x0601220a; then the total at +0x50C by 0x06012304 (in mode 0
// with 0x060AA87E == 3 a blinking block instead).
void f_060121bc(uint car) { f_060121be(car, uint(std::int32_t(G<short>(car + 200)))); }

// 0x060121be: as 0x060121bc for the lap `lap_index` (r0) of the car `car` (r14); r13 = car + 0x500 is left.
void f_060121be(uint car, uint lap_index) {
    const std::int32_t lap = std::int32_t(lap_index);
    const std::uint32_t record = car + 0x500;
    const std::uint32_t digits = record + 16 + std::uint32_t(lap * 4);
    const std::uint32_t where = 0x00298570 + std::uint32_t(lap * 8);
    f_0601220a(G<std::int8_t>(digits + 1), digits, 0x2090, 0xf0, G<uint>(where), G<uint>(where + 4));
    if (G<short>(0x060aa860) == 0 && G<short>(0x060aa87e) == 3) {
        // 0x06012258: Championship, last course: no total; the block 11 x 2 at 0x25E3A104 blinks with bit 4 of the
        // race counter (filled from 0x333C, else cleared to 0x80 by 0x06005840).
        if (G<uint>(0x060aa168) & 0x10) f_06005714(0, P<undefined2>(0x25e3a104), 11, 2, 0x333c);
        else f_06005840(0, P<undefined2>(0x25e3a104), 11, 2, 0x80);
        return;
    }
    f_06012304(record + 12);
}

// 0x0601220a: a time from the BCD bytes at `digits` (r2) + 1..3 (`value` (r0) is the first): the low digit of the
// first, then both digits of the other two, at the screen words `a` / `b` (r9 / r10, 6 bytes on per byte), each
// digit 4 x its value plus `base` (r4) (+2 at `b`).
void f_0601220a(int value, uint digits, int base, uint mask, uint a, uint b) {
    f_0601224a(value, base, a, b);
    a += 6;
    b += 6;
    f_0601223c(G<std::int8_t>(digits + 2), base, mask, a, b);
    a += 6;
    b += 6;
    f_0601223c(G<std::int8_t>(digits + 3), base, mask, a, b);
}

// 0x0601223c: both digits of the BCD byte `value` (r0): the high one ((value & `mask` (r5)) >> 2, plus `base` (r4))
// at `a` (r9) and +2 at `b` (r10), then the low one (0x0601224a).
void f_0601223c(int value, int base, uint mask, uint a, uint b) {
    const std::uint32_t high = ((std::uint32_t(value) & mask) >> 2) + std::uint32_t(base);
    G<undefined2>(a) = undefined2(high);
    G<undefined2>(b) = undefined2(high + 2);
    f_0601224a(value, base, a, b);
}

// 0x0601224a: the low digit of the BCD byte `value` (r0): 4 x it plus `base` (r4) at `a` + 2 (r9) and +2 at `b` + 2
// (r10).
void f_0601224a(int value, int base, uint a, uint b) {
    const std::uint32_t low = ((std::uint32_t(value) & 0xf) << 2) + std::uint32_t(base);
    G<undefined2>(a + 2) = undefined2(low);
    G<undefined2>(b + 2) = undefined2(low + 2);
}

// 0x06012278: the ghost run's times of the car `car` (r14 / gbr; rec = car + 0x500): unless the lap shown byte +0x57D
// is 1, the time +0x510 at the screen pointer pair from 0x00298570 for the checkpoint byte +0x57C - 1 (0x0601220a,
// base 0x2090; not when that equals the laps 0x060AA006), then the time +0x50C at 0x25E3A106 / 0x25E3A186 (0x06012308).
void f_06012278(uint car) {
    const std::uint32_t rec = car + 0x500;
    if (G<std::int8_t>(rec + 125) == 1) return;
    const std::int32_t index = G<std::int8_t>(rec + 124) - 1;
    if (G<short>(0x060aa006) != index) {
        const std::uint32_t where = 0x00298570u + std::uint32_t(index) * 8u;
        f_0601220a(G<std::int8_t>(rec + 17), rec + 16, 0x2090, 0xf0, G<uint>(where), G<uint>(where + 4));
    }
    f_06012304(rec + 12);
}

// 0x060122b8: 0x060122bc at 0x25E3A106 / 0x25E3A186.
void f_060122b8(uint car) { f_060122bc(car, 0x25e3a106, 0x25e3a186); }

// 0x060122bc: unless the lap shown byte +0x57D is 1, the current lap's time (+0x510 + 4 x lap +200) of the car `car`
// (r14 / gbr) at `a` / `b` (r9 / r10; 0x060121fa, the body of 0x0601230c).
void f_060122bc(uint car, uint a, uint b) {
    const std::uint32_t rec = car + 0x500;
    if (G<std::int8_t>(rec + 125) == 1) return;
    time_at(rec + 16 + std::uint32_t(std::int32_t(G<short>(car + 200))) * 4, a, b);
}

// 0x060122dc: the leading total time of the two cars (+0x50C: car 1's when it is less than car 0's) on both halves,
// at 0x25E3A106 / 0x25E3A186 and 0x25E3A806 / 0x25E3A886 (0x060121fa, the body of 0x0601230c).
void f_060122dc() {
    std::uint32_t total = 0x060b050c;
    if (G<int>(0x060b0b0c) < G<int>(total)) total = 0x060b0b0c;
    time_at(total, 0x25e3a106, 0x25e3a186);
    time_at(total, 0x25e3a806, 0x25e3a886);
}

// 0x06012304: the time at `digits` (r2) at 0x25E3A106 / 0x25E3A186 (0x0601230c).
void f_06012304(uint digits) { time_at(digits, 0x25e3a106, 0x25e3a186); }

// 0x06012318: the time at `digits` (r2) on the half of the car `car` (r14): 0x25E3A106 / 0x25E3A186 for 0x060B0000,
// else 0x25E3A806 / 0x25E3A886 (0x0601230c).
void f_06012318(uint car, uint digits) {
    if (car == 0x060b0000) time_at(digits, 0x25e3a106, 0x25e3a186);
    else time_at(digits, 0x25e3a806, 0x25e3a886);
}

namespace {
// 0x0601230c: the time at `digits` (r2) at the screen words `a` / `b` (r9 / r10; base 0x2090): with a first byte
// under 0x10 its high digit blanked (0) and the rest by 0x0601220a, else all six digits.
void time_at(uint digits, uint a, uint b) {
    constexpr int base = 0x2090;
    constexpr uint mask = 0xf0;
    const int value = G<std::int8_t>(digits + 1);
    if (value >= 16) {
        three_pairs(digits, base, mask, a, b);
    } else {
        G<undefined2>(a) = 0;
        G<undefined2>(b) = 0;
        f_0601220a(value, digits, base, mask, a, b);
    }
}
}  // namespace

// 0x06012334: the split of the race state `rec` (r13, car + 0x500): the time at the record pointer +0x54C less one
// longword, at the screen words listed at 0x00298570 for the checkpoint byte +0x57C - 2 (0x0601220a, base 0x2090).
void f_06012334(uint rec) {
    const std::uint32_t digits = G<uint>(rec + 76) - 4;
    const std::uint32_t where =
        0x00298570u + std::uint32_t(std::int32_t(G<std::int8_t>(rec + 124)) - 2) * 8u;
    f_0601220a(G<std::int8_t>(digits + 1), digits, 0x2090, 0xf0, G<uint>(where), G<uint>(where + 4));
}

// 0x06012354: a time from the BCD bytes at `digits` (r2) + 1..3 as pattern names at `dst` (r5; 2 x digit plus
// 0x22B2): the first byte's high digit only when 0x10 or more, its low digit, then the separators 22 and 20 each
// followed by the next byte's two digits (0x06012384). Returns r2 (`digits` + 4).
uint f_06012354(uint digits, uint dst) {
    constexpr int base = 0x22b2;
    digits += 1;
    const int first = G<std::int8_t>(digits++);
    if (first >= 16) G<undefined2>(dst) = undefined2(((std::uint32_t(first) >> 4) << 1) + std::uint32_t(base));
    G<undefined2>(dst + 2) = undefined2(((std::uint32_t(first) & 0xf) << 1) + std::uint32_t(base));
    dst += 4;
    digits = f_06012384(22, digits, dst, base);
    dst += 6;
    return f_06012384(20, digits, dst, base);
}

// 0x06012384: `prefix` (r0) plus `base` (r7) at `dst` (r5), then both digits of the BCD byte at `digits` (r2; 2 x
// digit plus `base`) at `dst` + 2 and + 4. Returns r2 (`digits` + 1).
uint f_06012384(int prefix, uint digits, uint dst, int base) {
    G<undefined2>(dst) = undefined2(prefix + base);
    const std::uint32_t v = std::uint32_t(std::int32_t(G<std::int8_t>(digits++)));
    G<undefined2>(dst + 2) = undefined2(((v & 0xf0) >> 3) + std::uint32_t(base));
    G<undefined2>(dst + 4) = undefined2(((v & 0xf) << 1) + std::uint32_t(base));
    return digits;
}

namespace {
// 0x0601278e / 0x06012796: the rest of a split time from the minutes' low digit (`minutes` true) or the colon on:
// the low minutes digit, the colon (cell 11), both seconds digits, the dot (cell 10), both hundredths digits.
void split_rest(uint digits, int base, uint mask, uint a, uint b, bool minutes) {
    if (minutes) f_0601224a(G<std::int8_t>(digits + 1), base, a, b);
    a += 2;
    b += 2;
    f_0601224a(11, base, a, b);
    a += 4;
    b += 4;
    f_0601223c(G<std::int8_t>(digits + 2), base, mask, a, b);
    a += 2;
    b += 2;
    f_0601224a(10, base, a, b);
    a += 4;
    b += 4;
    f_0601223c(G<std::int8_t>(digits + 3), base, mask, a, b);
}
}  // namespace

// 0x06012664: the split display of the car `car` (r14 / gbr; r3 = rec = car + 0x500) against a record (kind +0x501
// not 0), by the state +0x502 (16-bit offsets at 0x06012680): 0 nothing; 2 the split shown (0x06012718); 4, 8, .. 20
// the window off for 10 frames and 6, 10, .. 22 on (0x88) for 8 (0x060127dc), each then the next state; 24 back to 0.
void f_06012664(uint car) {
    const std::uint32_t rec = car + 0x500;
    if (G<std::int8_t>(rec + 1) == 0) return;
    const std::int32_t state = G<std::int8_t>(rec + 2);
    const std::uint32_t at = 0x0601267a + std::uint32_t(std::int32_t(G<short>(0x06012680 + std::uint32_t(state))));
    switch (at) {
    case 0x060126f8: return;
    case 0x06012718: return f_06012718(rec);
    case 0x060127f8: return f_060127f8(rec);
    case 0x060127d8: return f_060127dc(rec, 0x88, 8);
    case 0x06012800: G<byte>(rec + 2) = 0; return;
    default: unported(at);
    }
}

namespace {
// 0x0601282c: the last split state of a ghost run: with the lap shown byte +0x57D set it is cleared, the next state
// and the lap time rows again (0x06011d4c); else 0x06012840: the window on (0x88), then state 0.
void ghost_split_end(std::uint32_t rec, bool last) {
    if (!last && G<std::int8_t>(rec + 125) != 0) {
        G<byte>(rec + 125) = 0;
        G<byte>(rec + 2) = byte(G<std::int8_t>(rec + 2) + 2);
        f_06011d4c();
        return;
    }
    G<byte>(rec + 3) = 1;
    f_060127dc(rec, 0x88, 1);
    G<byte>(rec + 2) = 0;
}
}  // namespace

// 0x0601269c: the split display of a ghost run (mode 6) of the car `car` (r14 / gbr; r3 = rec = car + 0x500) by the
// state +0x502. With a record kind (+0x501; offsets at 0x060126C0): 0 nothing; 2 the split (0x06012718); 4, 8, .. 20
// the window off for 10 frames; 6, 10, .. 22 on (0x88; 0x0A while the lap shown byte +0x57D is set) for 8; 24 / 26 the
// end (ghost_split_end). Without one (offsets at 0x060126DC): 0 the kind becomes 2 when 0x060AA80E is 2 and its
// record (+0x558) is saved; 2 state 4, count 1; 4, 8, .. on (0x88) for 10; 6, 10, .. 0x02 for 8; 24 / 26 the end.
void f_0601269c(uint car) {
    const std::uint32_t rec = car + 0x500;
    const std::int32_t state = G<std::int8_t>(rec + 2);
    const bool lap_shown = G<std::int8_t>(rec + 125) != 0;
    if (G<std::int8_t>(rec + 1) != 0) {
        const std::uint32_t at = 0x060126b2 + std::uint32_t(std::int32_t(G<short>(0x060126c0 + std::uint32_t(state))));
        switch (at) {
        case 0x060126f8: return;
        case 0x06012718: return f_06012718(rec);
        case 0x0601281c: return f_060127dc(rec, 0, 10);
        case 0x06012808: return f_060127dc(rec, lap_shown ? 0x0a : 0x88, 8);
        case 0x0601282c: return ghost_split_end(rec, false);
        case 0x06012840: return ghost_split_end(rec, true);
        default: unported(at);
        }
    }
    const std::uint32_t at = 0x060126be + std::uint32_t(std::int32_t(G<short>(0x060126dc + std::uint32_t(state))));
    switch (at) {
    case 0x060126fc:
        if (G<std::int8_t>(0x060aa80e) == 2 && G<uint>(G<uint>(rec + 88)) != 0) G<byte>(rec + 1) = 2;
        return;
    case 0x06012850:
        G<byte>(rec + 2) = 4;
        G<byte>(rec + 3) = 1;
        return;
    case 0x06012868: return f_060127dc(rec, 0x88, 10);
    case 0x0601285c: return f_060127dc(rec, 2, 8);
    case 0x0601282c: return ghost_split_end(rec, false);
    case 0x06012840: return ghost_split_end(rec, true);
    default: unported(at);
    }
}

// 0x06012718: show the split of the race state `rec` (r3): state 4, count 1; the signed time at +100 (kind 1) or +104
// at 0x25E3A4A0 / 0x25E3A520 with the sign cell by its sign (12 and base 0x0090 below 0, 14 and 0x2090 at 0, 13 and
// 0x1090 above; 0x06012780). Outside the arcade mode (0x060AA860) the ten cells are cleared instead when the time
// +12 is 0x95999 or more, the over-time byte +0x57E is set, or the split's magnitude is 0x95999.
void f_06012718(uint rec) {
    G<byte>(rec + 2) = 4;
    G<byte>(rec + 3) = 1;
    const std::uint32_t digits = rec + (G<std::int8_t>(rec + 1) == 1 ? 100u : 104u);
    const std::int32_t split = G<int>(digits);
    std::uint32_t a = 0x25e3a4a0, b = 0x25e3a520;
    int sign = 13, base = 0x1090;
    if (split == 0) {
        sign = 14;
        base = 0x2090;
    } else if (split < 0) {
        sign = 12;
        base = 0x0090;
    }
    constexpr std::int32_t kMax = 0x00095999;
    const std::int32_t magnitude = std::int32_t(std::uint32_t(split) & 0x7fffffffu);
    if (G<short>(0x060aa860) != 0 &&
        (G<int>(rec + 12) >= kMax || G<std::int8_t>(rec + 126) != 0 || magnitude == kMax)) {
        for (int i = 0; i < 10; ++i, a += 2, b += 2) {
            G<undefined2>(a) = 0;
            G<undefined2>(b) = 0;
        }
        return;
    }
    f_06012780(digits, sign, base, 0xf0, a, b);
}

// 0x06012780: a signed split time at `a` / `b` (r9 / r10): the sign cell `sign` (r3: 12 minus, 13 plus, 14 even),
// then the BCD time at `digits` (r2) as m:ss.hh (base r4, high-digit mask r5).
void f_06012780(uint digits, int sign, int base, uint mask, uint a, uint b) {
    f_0601224a(sign, base, a, b);
    split_rest(digits, base, mask, a + 4, b + 4, true);
}

// 0x060127bc: the BCD time at `digits` (r2) as mm:ss.hh at `a` / `b` (r9 / r10), the first digit blank under 10
// minutes.
void f_060127bc(uint digits, int base, uint mask, uint a, uint b) {
    const int minutes = G<std::int8_t>(digits + 1);
    if (minutes >= 16) {
        f_0601223c(minutes, base, mask, a, b);
        split_rest(digits, base, mask, a, b, false);
    } else {
        G<undefined2>(a) = 0;
        G<undefined2>(b) = 0;
        split_rest(digits, base, mask, a, b, true);
    }
}

// 0x060127dc (entered at 0x060127d8 with 0x88 and 8): count the split's frames (+0x503 of `rec`, r3) down; at 0 the
// window control 0x25F800D2 = `window` (r5), the count `frames` (r6) and the next state (+0x502 + 2).
void f_060127dc(uint rec, int window, int frames) {
    std::int32_t count = G<std::int8_t>(rec + 3) - 1;
    if (count == 0) {
        G<undefined2>(0x25f800d2) = undefined2(window);
        count = frames;
        G<byte>(rec + 2) = byte(G<std::int8_t>(rec + 2) + 2);
    }
    G<byte>(rec + 3) = byte(count);
}

// 0x060127f8: the split's window off (0) for 10 frames (0x060127dc).
void f_060127f8(uint rec) { f_060127dc(rec, 0, 10); }

namespace {
// The flash state 0x060AA301 (r13; +1 the records to flash, bit 0 the best lap, 1 the total, 2 the record kind; +2
// the frame count).
constexpr std::uint32_t kFlash = 0x060aa301;

// 0x0601289c: the new-record flash of the car `car` (r14; r3 = car + 0x500) by the state 0x060AA301 (16-bit offsets
// at 0x060128AC): 0 nothing; 2 start: state 4, count 1, the flagged times shown (0x06012354; the record kind's cells
// too, 0x060118fc at 0x25E2C984); 4, 8, .. 20 (shown) and 6, 10, .. 18 (blank): when the count runs out the next
// state, the times shown (0x0601295c, count 10) or blanked (0x0601298c, count 8); 22: with +245 at 8 (the race over)
// again from state 4, else state 0, the times shown and the flags cleared.
void record_flash(std::uint32_t car) {
    const std::uint32_t rec = car + 0x500;
    const std::int32_t state = G<std::int8_t>(kFlash);
    if (state == 0) return;
    if (state == 2) {
        G<byte>(kFlash) = byte(state + 2);
        G<byte>(kFlash + 2) = 1;
        const std::uint32_t flags = std::uint32_t(std::int32_t(G<std::int8_t>(kFlash + 1)));
        if ((flags & 1) != 0) f_06012354(rec + 48, 0x25e3a2c2);
        if ((flags & 2) != 0) f_06012354(rec + 12, 0x25e3a442);
        if ((flags & 4) != 0) {
            f_060118fc(0x25e2c984);
            f_06012354(rec + 112, 0x25e3a5c2);
        }
        return;
    }
    bool shown = (state & 2) == 0;
    if (state == 22) {
        if (G<std::int8_t>(car + 245) != 8) {
            G<byte>(kFlash) = 0;
            f_0601295c(rec);
            G<byte>(kFlash + 1) = 0;
            return;
        }
        G<byte>(kFlash) = 4;
        G<byte>(kFlash + 2) = 1;
        shown = true;
    }
    const std::int32_t count = G<std::int8_t>(kFlash + 2) - 1;
    if (count != 0) {
        G<byte>(kFlash + 2) = byte(count);
        return;
    }
    G<byte>(kFlash) = byte(G<std::int8_t>(kFlash) + 2);
    if (shown) {
        f_0601295c(rec);
        G<byte>(kFlash + 2) = 10;
    } else {
        f_0601298c();
        G<byte>(kFlash + 2) = 8;
    }
}

// 0x0601244c (arcade) / 0x060124b0 (Time Attack): the race screen's parts in a replay (car +8 == 2): the replay sign
// 0x06013a84, then before the finish (+245 under 8) the cells 0x06011ef8, the number 0x06011f2c (arcade only) and
// the speed 0x06012084; after it the replay's end 0x06014138. Tail calls: no record flash.
void replay_frame(std::uint32_t car, bool arcade) {
    f_06013a84(car);
    if (G<std::int8_t>(car + 245) >= 8) {
        f_06014138();
        return;
    }
    f_06011ef8(car);
    if (arcade) f_06011f2c(car);
    f_06012084(car);
}

// 0x06012470: the race screen's parts in Time Attack (modes 4 and 8): before the finish the blink 0x06011ecc, the
// cells 0x06011ef8, the speed 0x06012084, the lap times 0x060121bc, the message 0x0601308c, the record's state
// (0x06012664) and the new-record flash (0x0601289c); from +245 = 8 the finish (0x0601249c: table 0x06012F84 of
// 0x06012d18). A replay (+8 == 2) has its own parts (replay_frame).
void time_attack_frame(std::uint32_t car) {
    if (G<short>(car + 8) == 2) return replay_frame(car, false);
    if (G<std::int8_t>(car + 245) >= 8) {  // 0x0601249c: the race is over
        f_06011ef8(car);
        f_06012084(car);
        // State 0x06012fcc leaves its pr on the stack: the bra to 0x0601289c pops it and comes back once more.
        const bool twice = 0x06012d24u + std::uint32_t(std::int32_t(G<short>(0x06012f84 + G<uint>(0x060aa178)))) ==
                           0x06012fccu;
        f_06012d18(0x06012f84, car);
        record_flash(car);
        if (twice) record_flash(car);
        return;
    }
    f_06011ecc(car);
    f_06011ef8(car);
    f_06012084(car);
    f_060121bc(car);
    f_0601308c(car);
    f_06012664(car);
    record_flash(car);
}

// 0x060124d0: the race screen's parts in a ghost run (mode 6): the blink 0x06011ecc, the cells 0x06011ef8, the speed
// 0x06012084, the times 0x06012278, the message 0x0601308c, the split 0x0601269c and the new-record flash (0x0601289c).
void ghost_run_frame(std::uint32_t car) {
    f_06011ecc(car);
    f_06011ef8(car);
    f_06012084(car);
    f_06012278(car);
    f_0601308c(car);
    f_0601269c(car);
    record_flash(car);
}

// 0x060124f0: the race screen's parts in 2 Player Battle (mode 10), on both halves. Without the win count
// (0x060AA80E 0) and with neither car finished (+245 under 8): for car 0 the lap counter 0x06013a4c at 0x25E28290,
// the speed at 0x25E3A598 (0x06012088), the lap time 0x060122b8, the cells at 0x25E3A510 (0x06011efa), the lap
// number 0x06011f9c, the split 0x06013508, the best-lap flash 0x060129c4 (0x060AA301 at 0x25E3A644) and the
// positions 0x06013830; for car 1 the same at the lower half's places (no 0x06013830).
void battle_frame() {
    constexpr std::uint32_t car0 = 0x060b0000, car1 = 0x060b0600;
    const bool wins = G<std::int8_t>(0x060aa80e) != 0;
    if (G<std::int8_t>(car0 + 245) >= 8 || G<std::int8_t>(car1 + 245) >= 8) {
        if (wins) f_06013994(car0);
        else f_06013874(car0);
        return;
    }
    if (wins) {
        // 0x0601257c: with the win count, the lap time is the leading total (0x060122dc) and the split flash
        // 0x06013744 (r4 = 1 / 2) replaces the lap number and the split. Its clear takes the rows r7 that 0x06013a4c
        // left: 3 when it returned at once (first place on an odd race frame), else 0 from its row loop.
        const auto rows_left = [](std::uint32_t car) {
            return G<std::int8_t>(car + 182) == 1 && (G<uint>(0x060aa168) & 1) != 0 ? 3 : 0;
        };
        f_06013a4c(car0, 0x25e28290);
        int rows = rows_left(car0);
        f_06012088(car0, 0x25e3a598, 0x25e3a618);
        f_060122dc();
        f_06011efa(car0, 0x25e3a510);
        f_06013744(car0, 1, rows);
        f_060129c4(car0, 0x060aa301, 0x25e3a644);
        f_06013830(car0);
        f_06013a4c(car1, 0x25e29090);
        rows = rows_left(car1);
        f_06011ef8(car1);
        f_06012084(car1);
        f_06013744(car1, 2, rows);
        f_060129c4(car1, 0x060aa304, 0x25e3ad44);
        return;
    }
    f_06013a4c(car0, 0x25e28290);
    f_06012088(car0, 0x25e3a598, 0x25e3a618);
    f_060122b8(car0);
    f_06011efa(car0, 0x25e3a510);
    f_06011f9c(car0, 0x25e3a3c6, 0x25e3a446, 0x25e3a4c6);
    f_06013508(car0);
    f_060129c4(car0, 0x060aa301, 0x25e3a644);
    f_06013830(car0);
    f_06013a4c(car1, 0x25e29090);
    f_06011ef8(car1);
    f_06012084(car1);
    f_060122bc(car1, 0x25e3a806, 0x25e3a886);
    f_06011f9c(car1, 0x25e3aac6, 0x25e3ab46, 0x25e3abc6);
    f_06013508(car1);
    f_060129c4(car1, 0x060aa304, 0x25e3ad44);
}
}  // namespace

// 0x0601295c: the flagged records (0x060AA302: bit 0 the best lap +0x530, 1 the total +0x50C, 2 +0x570) of `rec`
// (r3) shown as times at 0x25E3A2C2, 0x25E3A442 and 0x25E3A5C2 (0x06012354).
void f_0601295c(uint rec) {
    const std::uint32_t flags = std::uint32_t(std::int32_t(G<std::int8_t>(kFlash + 1)));
    if ((flags & 1) != 0) f_06012354(rec + 48, 0x25e3a2c2);
    if ((flags & 2) != 0) f_06012354(rec + 12, 0x25e3a442);
    if ((flags & 4) != 0) f_06012354(rec + 112, 0x25e3a5c2);
}

// 0x0601298c: the flagged records' cells blanked (0x060129b8) at the same places.
void f_0601298c() {
    const std::uint32_t flags = std::uint32_t(std::int32_t(G<std::int8_t>(kFlash + 1)));
    if ((flags & 1) != 0) f_060129b8(0x25e3a2c2);
    if ((flags & 2) != 0) f_060129b8(0x25e3a442);
    if ((flags & 4) != 0) f_060129b8(0x25e3a5c2);
}

// 0x060129b8: an 8 x 1 run of cells at `dst` (r5) cleared (0x06005840, rows 0x80 bytes apart).
void f_060129b8(uint dst) { f_06005840(0, P<undefined2>(dst), 8, 1, 0x80); }

// 0x060129c4: a two-player best-lap flash (car `car` r14, flash state `flash` r13: 0x060AA301 / 0x060AA304, +2 the
// count; 16-bit offsets at 0x060129D4) of the best lap +0x530 at `dst` (r5): 2 start (shown, count 1); 4, 8, .. 20
// shown and 6, 10, .. 18 blank when the count runs out (counts 10 and 8); 22 again from 4 while +245 is 8, else off
// (state and flags cleared) and shown.
void f_060129c4(uint car, uint flash, uint dst) {
    const std::uint32_t best = car + 0x500 + 48;
    const std::int32_t state = G<std::int8_t>(flash);
    const std::uint32_t at = 0x060129d2 + std::uint32_t(std::int32_t(G<short>(0x060129d4 + std::uint32_t(state))));
    const auto step = [flash, best, dst](bool show) {
        const std::int32_t count = G<std::int8_t>(flash + 2) - 1;
        if (count != 0) {
            G<byte>(flash + 2) = byte(count);
            return;
        }
        G<byte>(flash) = byte(G<std::int8_t>(flash) + 2);
        if (show) f_06012354(best, dst);
        else f_060129b8(dst);
        G<byte>(flash + 2) = byte(show ? 10 : 8);
    };
    switch (at) {
    case 0x060128c4: return;
    case 0x060129ec:
        G<byte>(flash) = byte(state + 2);
        G<byte>(flash + 2) = 1;
        f_06012354(best, dst);
        return;
    case 0x060129fc: return step(true);
    case 0x06012a18: return step(false);
    case 0x06012a30:
        if (G<std::int8_t>(car + 245) == 8) {
            G<byte>(flash) = 4;
            G<byte>(flash + 2) = 1;
            return step(true);
        }
        G<byte>(flash) = 0;
        G<byte>(flash + 1) = 0;
        f_06012354(best, dst);
        return;
    default: unported(at);
    }
}

// 0x060123f8: the race screen's per-frame parts by the mode 0x060AA860 (16-bit offsets at 0x06012408), with the
// player's car 0x060B0000 in r14 and GBR. Mode 0 (arcade), before the finish (+8 not 2) and with +245 under 8: the
// blink 0x06011ecc, the cells 0x06011ef8, the number 0x06011f2c, the speed 0x06012084, the time 0x060120f0, the lap
// times 0x060121bc, the message 0x0601308c, then the split against a record (0x06012664: nothing while +0x501 is 0).
// With +245 at 8 or more: the finish sequence 0x06012d18 (table 0x06012D24) instead. Mode 6 (the ghost run):
// ghost_run_frame.
void f_060123f8() {
    constexpr std::uint32_t car = 0x060b0000;
    const std::uint32_t at = 0x06012406 + std::uint32_t(std::int32_t(G<short>(0x06012408 + std::uint32_t(G<short>(0x060aa860)))));
    if (at == 0x06012470) return time_attack_frame(car);
    if (at == 0x060124f0) return battle_frame();
    if (at == 0x060124d0) return ghost_run_frame(car);
    if (at != 0x06012414) unported(at);
    if (G<short>(car + 8) == 2) return replay_frame(car, true);
    if (G<std::int8_t>(car + 245) >= 8) {
        f_06012d18(0x06012d24, car);
        return;
    }
    f_06011ecc(car);
    f_06011ef8(car);
    f_06011f2c(car);
    f_06012084(car);
    f_060120f0(car);
    f_060121bc(car);
    f_0601308c(car);
    f_06012664(car);
}

// At tick 60 (D0007) 0x060123f8 runs on the even sub-step (its counts, flashes and sequences are in 30 Hz frames; the
// clocks it shows change only there). On the odd one the speed, the one part that follows the car every step, is
// shown wherever 0x060123f8 shows it.
void race_screen_odd_step() {
    constexpr std::uint32_t car = 0x060b0000;
    const std::uint32_t at = 0x06012406 + std::uint32_t(std::int32_t(G<short>(0x06012408 + std::uint32_t(G<short>(0x060aa860)))));
    const bool replay = G<short>(car + 8) == 2;
    const bool over = G<std::int8_t>(car + 245) >= 8;
    if (at == 0x06012470) {
        if (!(replay && over)) f_06012084(car);
    } else if (at == 0x060124d0) {
        f_06012084(car);
    } else if (at == 0x06012414) {
        if (!over) f_06012084(car);
    } else if (at == 0x060124f0) {
        // 2 Player Battle (battle_frame): both players' speeds, with or without the win count, until a car finishes.
        constexpr std::uint32_t car1 = 0x060b0600;
        if (G<std::int8_t>(car + 245) >= 8 || G<std::int8_t>(car1 + 245) >= 8) return;
        f_06012088(car, 0x25e3a598, 0x25e3a618);
        f_06012084(car1);
    }
}

// 0x06012a6c: the results title (0x06012a96) at the VDP2 address picked by the byte offset 0x060AA882 in the
// longword list at 0x06012A78.
void f_06012a6c(uint car) { f_06012a96(car, G<uint>(0x06012a78 + std::uint32_t(std::int32_t(G<short>(0x060aa882))))); }

// 0x06012a88: the results title (0x06012a96) at 0x25E2A550.
void f_06012a88(uint car) { f_06012a96(car, 0x25e2a550); }

// 0x06012a8e: the results title (0x06012a96) at 0x25E2E550.
void f_06012a8e(uint car) { f_06012a96(car, 0x25e2e550); }

// 0x06012a94: the results title (0x06012a96) at 0x25E2A550.
void f_06012a94(uint car) { f_06012a96(car, 0x25e2a550); }

// 0x06012a96: the 10 x 5 cells of the list 0x002987DC chosen by the car's byte +182 (GBR) at `dst` (r5), plus
// 0x00100062 (0x060056b4).
void f_06012a96(uint car, uint dst) {
    const std::int32_t which = G<std::int8_t>(car + 182);
    f_060056b4(P<short>(G<uint>(0x002987dc + std::uint32_t(which << 2))), P<int>(dst), 10, 5, 0x00100062);
}

// 0x06012aa8: one line per call of the course times (record r13 = car + 0x500: byte +0 the next line, -1 when done):
// line n (n up to the course count 0x060AA87E) is the time at +56 + 4n, drawn at the cell pair n of the list
// chosen by the course count (0x002986D4); after the last one the byte is -1.
void f_06012aa8(uint car) {
    const std::uint32_t rec = car + 0x500;
    const std::int32_t courses = G<short>(0x060aa87e);
    const std::int32_t line = G<std::int8_t>(rec);
    if (line == -1) return;
    if (line == courses) {
        G<std::int8_t>(rec) = -1;
        return;
    }
    G<std::int8_t>(rec) = std::int8_t(line + 1);
    const std::uint32_t cells = G<uint>(0x002986d4 + std::uint32_t(courses << 2)) + std::uint32_t(line << 3);
    f_06012c44(rec + 56 + std::uint32_t(line << 2), cells, 0);
}

// 0x06012ae4: like 0x06012aa8 with one line more: line n < courses + 1 by the word offsets at 0x06012B24 (from
// 0x06012B06) for the course count 0x060AA87E: 0 / 2 the time at +56 + 4n at the cell pair n of the list
// 0x00298684 + 4 x count; 1 the time at +60 at the pair 0x00298688 (the byte then 2); 3 the time at +68 at the pair
// 0x00298690 (the byte then -1). Line courses + 1: the total at +12 at the pair 0x002986BC + 8 x courses.
void f_06012ae4(uint car) {
    const std::uint32_t rec = car + 0x500;
    const std::int32_t courses = G<short>(0x060aa87e);
    const std::int32_t line = G<std::int8_t>(rec);
    if (line == -1) return;
    if (line == courses + 1) {
        G<std::int8_t>(rec) = -1;
        f_06012c44(rec + 12, 0x002986bc + std::uint32_t(courses << 3), 0);
        return;
    }
    const std::uint32_t at = 0x06012b06 + std::uint32_t(std::int32_t(G<short>(0x06012b24 + std::uint32_t(courses << 1))));
    switch (at) {
    case 0x06012b2c:
        G<std::int8_t>(rec) = std::int8_t(line + 1);
        f_06012c44(rec + 56 + std::uint32_t(line << 2),
                   G<uint>(0x00298684 + std::uint32_t(courses << 2)) + std::uint32_t(line << 3), 0);
        break;
    case 0x06012b48:
        G<std::int8_t>(rec) = 2;
        f_06012c44(rec + 60, G<uint>(0x00298688), 0);
        break;
    case 0x06012b58:
        G<std::int8_t>(rec) = -1;
        f_06012c44(rec + 68, G<uint>(0x00298690), 0);
        break;
    default: unported(at);
    }
}

// 0x06012b68: one line per call of the lap times (record r13 = car + 0x500, byte +0 the next line): line n up to
// the lap +200 (GBR) is the lap time at +16 + 4n at the cell pair n of 0x00298714 (+24 past lap 2), 0x4000 bytes
// lower; at the last one the byte is -1 and the pair's cells get blanks (0x06005704, 14 x 2 from 0x00100386). Then
// the 15 x 2 cells from the list 0x00298598 (by the lap, pair n) plus 0x001003BE (0x060056bc).
void f_06012b68(uint car) {
    const std::uint32_t rec = car + 0x500;
    const std::int32_t lap = G<short>(car + 200);
    const std::int32_t line = G<std::int8_t>(rec);
    if (line == -1) return;
    const std::uint32_t pairs = 0x00298714 + (lap > 2 ? 24u : 0u);
    if (line != lap) {
        G<std::int8_t>(rec) = std::int8_t(line + 1);
        f_06012c44(rec + 16 + std::uint32_t(line << 2), pairs + std::uint32_t(line << 3), -0x4000);
    } else {
        G<std::int8_t>(rec) = -1;
        f_06005704(0, P<int>(G<uint>(pairs + std::uint32_t(lap << 3)) - 0x4000), 14, 2, 0x00100386);
    }
    const std::uint32_t names = G<uint>(0x00298598 + std::uint32_t(lap << 2)) + std::uint32_t(line << 3);
    f_060056bc(P<byte>(G<uint>(names)), P<int>(G<uint>(names + 4) - 0x4000), 15, 2, 0x001003be);
}

// 0x06012bf4: one line per call of the lap times of the 0x060AA006 laps (record r13 = car + 0x500): line n is the
// time at +16 + 4n at the cell pair n of 0x00298714 (+24 past 3 laps); the line equal to the lap count is the total
// at +12 at the pair 0x00298754 + 8 x (laps - 1), and the byte becomes -1.
void f_06012bf4(uint car) {
    const std::uint32_t rec = car + 0x500;
    const std::int32_t laps = G<short>(0x060aa006);
    const std::int32_t line = G<std::int8_t>(rec);
    if (line == -1) return;
    if (line == laps) {
        G<std::int8_t>(rec) = -1;
        f_06012c44(rec + 12, 0x00298754 + std::uint32_t((laps - 1) << 3), 0);
        return;
    }
    G<std::int8_t>(rec) = std::int8_t(line + 1);
    const std::uint32_t pairs = 0x00298714 + (laps > 3 ? 24u : 0u);
    f_06012c44(rec + 16 + std::uint32_t(line << 2), pairs + std::uint32_t(line << 3), 0);
}

namespace {

// 0x06012ca4: one 2 x 2 digit: the longwords `name`, +2 at the top row `top` (r9) and +4, +6 at the bottom row
// `bottom` (r10); both move on 8 bytes.
void put_digit(std::uint32_t name, std::uint32_t& top, std::uint32_t& bottom) {
    G<uint>(top) = name;
    G<uint>(top + 4) = name + 2;
    G<uint>(bottom) = name + 4;
    G<uint>(bottom + 4) = name + 6;
    top += 8;
    bottom += 8;
}

// 0x06012c8c: both digits of the BCD byte `value` (r0) plus `base` (r4).
void put_pair(std::int32_t value, std::uint32_t base, std::uint32_t& top, std::uint32_t& bottom) {
    const std::uint32_t v = std::uint32_t(value);
    put_digit(((v & 0xf0) >> 1) + base, top, bottom);
    put_digit(((v & 0xf) << 3) + base, top, bottom);
}

}  // namespace

// 0x06012c44: the time at `time` (r2; BCD bytes +1 minutes, +2 seconds, +3 hundredths) as 2 x 2 digits (names
// 0x00100002 + 8 x digit) at the cell rows `cells` (r3: two longwords, top and bottom) plus `offset` (r4): the
// minutes' high digit only from 0x10 on (then 8 bytes further left), the separators 0x50 and 0x58 after the minutes
// and the seconds.
void f_06012c44(uint time, uint cells, int offset) {
    std::uint32_t top = G<uint>(cells) + std::uint32_t(offset);
    std::uint32_t bottom = G<uint>(cells + 4) + std::uint32_t(offset);
    constexpr std::uint32_t base = 0x00100002;
    const std::int32_t minutes = G<std::int8_t>(time + 1);
    if (minutes >= 16) {
        top -= 8;
        bottom -= 8;
        put_digit(((std::uint32_t(minutes) & 0xf0) >> 1) + base, top, bottom);
    }
    put_digit(((std::uint32_t(minutes) & 0xf) << 3) + base, top, bottom);
    put_digit(0x50 + base, top, bottom);
    put_pair(G<std::int8_t>(time + 2), base, top, bottom);
    put_digit(0x58 + base, top, bottom);
    put_pair(G<std::int8_t>(time + 3), base, top, bottom);
}

namespace {
// The Time Attack finish (table 0x06012F84 of 0x06012d18; state 0x060AA178, +4 its timer).
constexpr std::uint32_t kFinish = 0x060aa178;

// 0x06012f8c: state 0: bit 6 of 0x060AA803 cleared, sound 16 queued, 0x060AA864 = 0x400, state 2 for 210 frames,
// sound byte 36, BGON 0x15, CD track 6, then volume -64.
void ta_finish_start() {
    G<byte>(0x060aa803) = byte(G<byte>(0x060aa803) & 0xbf);
    f_06016f10(16);
    G<undefined2>(0x060aa864) = 0x400;
    G<uint>(kFinish) = 2;
    G<uint>(kFinish + 4) = 0xd2;
    G<byte>(0x060aaa45) = 36;
    G<undefined2>(0x25f80020) = 0x15;
    G<undefined2>(0x060aa8e6) = 0x15;
    f_0600f756(6, 0);
    f_06016fa4(undefined1(-64));
}

// 0x06012fcc: state 2 (once): the next state, the timer counted; a total (record +12) under the course's best
// (+36) with 0x060AA82E clear is a new record: flash state 2, flag bit 1, and when it also beats the table at
// 0x060AA184 (+0, then +8, then +4) the total with the kind 0, 0x80 or 0x40 in its top byte at +112 and flag bit 2.
// The SH-2 code pushes pr and returns without popping it, so its caller's tail (0x0601289c) runs twice that frame
// (time_attack_frame).
void ta_finish_record(std::uint32_t car, std::uint32_t current) {
    const std::uint32_t rec = car + 0x500;
    G<uint>(kFinish) = current + 2;
    G<uint>(kFinish + 4) = G<uint>(kFinish + 4) - 1;
    const std::int32_t total = G<int>(rec + 12);
    if (total >= G<int>(rec + 36) || G<char>(0x060aa82e) != 0) return;
    G<byte>(0x060aa301) = 2;
    G<byte>(0x060aa302) = byte(G<byte>(0x060aa302) | 2);
    std::uint32_t kind;
    if (total < G<int>(0x060aa184)) kind = 0;
    else if (total < G<int>(0x060aa18c)) kind = 0x80;
    else if (total < G<int>(0x060aa188)) kind = 0x40;
    else return;
    G<uint>(rec + 112) = std::uint32_t(total) | (kind << 24);
    G<byte>(0x060aa302) = byte(G<byte>(0x060aa302) | 4);
}

// 0x06013034: state 4: when the timer runs out the next state and fade 2 (0x0600585c).
void ta_finish_wait(std::uint32_t current) {
    const std::uint32_t left = G<uint>(kFinish + 4) - 1;
    G<uint>(kFinish + 4) = left;
    if (left != 0) return;
    G<uint>(kFinish) = current + 2;
    f_0600585c(2);
}
}  // namespace

// 0x06012d18: the race finish sequence (car `car` in r14 / GBR, record r13 = car + 0x500): the state at 0x060AA178
// (+0 a byte offset into the 16-bit offsets at `table` (r0), from 0x06012D24; +4 its timer). The arcade table
// 0x06012D24 (from 0x060123f8 when the car's +245 is 8 or more): 0 start (sound 16 queued, bit 6 of 0x060AA803
// cleared, BGON 0x10, CD track 7 with +245 == 10 and state 2, else track 6, the record 0x060AA864 = 0x400, sound
// byte 36 and state 16; then volume -64), 2 / 16 the title (state 4 / 18 in mode 0, else 10 / 22; BGON 0x11),
// 4 / 10 / 18 / 22 a line of times each frame until the timer ends (then the next state, 0x060AA868 = 0x100 and
// 120 frames; 18 and 22 also stop the sound 0x06017548), 20 the window blink, 6 / 12 / 20 / 24 fade 2 at the end
// and state 26, 26 set bit 1 of 0x060AA803 (end of the race scene) unless bit 5 is set.
void f_06012d18(uint table, uint car) {
    constexpr std::uint32_t state = 0x060aa178;
    const std::uint32_t current = G<uint>(state);
    const std::uint32_t at = 0x06012d24 + std::uint32_t(std::int32_t(G<short>(table + current)));
    // The timer at +4: true when it runs out.
    const auto tick = [&]() {
        const std::uint32_t left = G<uint>(state + 4) - 1;
        G<uint>(state + 4) = left;
        return left == 0;
    };
    // At the end of a line state: the next state, 0x060AA868 = 0x100 and 120 frames.
    const auto next = [&]() {
        G<uint>(state) = current + 2;
        G<undefined2>(0x060aa868) = 0x100;
        G<uint>(state + 4) = 0x78;
    };
    const auto bgon = [](undefined2 value) {
        G<undefined2>(0x25f80020) = value;
        G<undefined2>(0x060aa8e6) = value;
    };
    switch (at) {
    case 0x06012d40:
        G<byte>(0x060aa803) = byte(G<byte>(0x060aa803) & 0xbf);
        f_06016f10(16);
        if (G<std::int8_t>(car + 245) == 10) {
            G<uint>(state) = 2;
            G<uint>(state + 4) = 90;
            bgon(0x10);
            f_0600f756(7, 0);
        } else {
            G<undefined2>(0x060aa864) = 0x400;
            G<uint>(state) = 16;
            G<uint>(state + 4) = 90;
            G<byte>(0x060aaa45) = 36;
            bgon(0x10);
            f_0600f756(6, 0);
        }
        f_06016fa4(undefined1(-64));
        break;
    case 0x06012da8:
        if (G<short>(0x060aa860) == 0) {
            G<uint>(state) = 4;
            f_06012a88(car);
        } else {
            G<uint>(state) = 10;
            f_06012a94(car);
        }
        bgon(0x11);
        break;
    case 0x06012de0:
        if (G<short>(0x060aa860) == 0) {
            G<uint>(state) = 18;
            f_06012a6c(car);
        } else {
            G<uint>(state) = 22;
            f_06012a8e(car);
        }
        bgon(0x11);
        break;
    case 0x06012e18:
        f_06012aa8(car);
        if (tick()) next();
        break;
    case 0x06012e2e:
        f_06012b68(car);
        if (tick()) next();
        break;
    case 0x06012e5c:
        if (G<short>(0x060aa87e) == 2 && G<std::int8_t>(car + 182) != 1) G<undefined2>(0x25f800d0) = 0x82;
        f_06012ae4(car);
        if (tick()) {
            next();
            f_06017548();
        }
        break;
    case 0x06012e86:
        f_06012bf4(car);
        if (tick()) {
            next();
            f_06017548();
        }
        break;
    case 0x06012eb8:
    case 0x06012f6c:
        if (tick()) {
            G<uint>(state) = 26;
            f_0600585c(2);
        }
        break;
    case 0x06012f1c: break;
    case 0x06012f20: {
        const std::uint32_t left = G<uint>(state + 4);
        const std::int32_t courses = G<short>(0x060aa87e);
        if (courses != 3 && (courses != 2 || G<std::int8_t>(car + 182) == 1)) {
            G<undefined2>(0x25f800d0) = ((left + 16) & 0x10) != 0 ? 0x82 : 0;
        }
        G<uint>(state + 4) = left - 1;
        if (left - 1 == 0) {
            G<uint>(state) = 26;
            f_0600585c(2);
        }
        break;
    }
    case 0x06012f58:
        if ((G<byte>(0x060aa803) & 0x20) == 0) G<byte>(0x060aa803) = byte(G<byte>(0x060aa803) | 2);
        break;
    case 0x06012f8c: ta_finish_start(); break;
    case 0x06012fcc: ta_finish_record(car, current); break;
    case 0x06013034: ta_finish_wait(current); break;
    default: unported(at);
    }
}

}  // namespace stratos::game
