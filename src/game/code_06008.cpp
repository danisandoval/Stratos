// Ported functions at 0x06008000-0x06008FFF: the ground polygon lookup, the course draw list, the pads and the car's
// engine and gearbox.
#include "game/fixed.h"
#include "game/functions.h"
#include "game/hw.h"
#include "game/lib.h"
#include "game/rate.h"
#include "game/wide.h"

namespace stratos::game {

namespace {
// SH-2 neg / absolute value (cmp/pz then neg): wraps at 0x80000000 instead of overflowing.
std::int32_t wrap_neg(std::int32_t v) { return std::int32_t(0u - std::uint32_t(v)); }
}  // namespace

// 0x06008008: the ground polygon under the point (`x`, `z`: r4, r5): its grid cell (128 x 128 cells of 0x2000000
// from -0x40000000, pointers at 0x00240000) searched by 0x060080a8 (r14 = `block` for its error stop). Returns r6.
uint f_06008008(uint block, int x, int z) {
    const uint col = (uint(x) + 0x40000000u) >> 25;
    const uint row = (((0x40000000u - uint(z)) >> 18) & 0xffffff80u) >> 1;
    return f_060080a8(block, x, z, 0x00240000u + (row + col) * 4);
}

// 0x0600802c: the height of the polygon `poly` (r6) at (`x`, `z`: r4, r5, times 16): its plane (+36..+44 normal,
// +48 distance) solved for Y on the division unit (the quotient, read by the caller from 0xFFFFFF1C, returned);
// the normal to `out` (r7).
int f_0600802c(int x, int z, uint poly, uint out) {
    const std::int64_t s = std::int64_t(G<int>(poly + 48)) * 0x00400000 +
                           std::int64_t(wrap_neg(x)) * G<int>(poly + 36) + std::int64_t(wrap_neg(z)) * G<int>(poly + 44);
    const std::int32_t ny = G<int>(poly + 40);
    const std::int32_t height = sh2::div64(s, ny);
    G<uint>(out) = G<uint>(poly + 36).get();
    G<uint>(out + 4) = G<uint>(poly + 40).get();
    G<uint>(out + 8) = G<uint>(poly + 44).get();
    return height;
}

// 0x06008060: the distance of the point (`x`, `z`: r4, r5) from the first edge of the wall polygon `poly` (r6): the
// edge's cross product over its length +48, its size >> 6 (r0); the normal to `out` (r7).
int f_06008060(int x, int z, uint poly, uint out) {
    const std::int32_t ax = std::int32_t(G<uint>(poly + 4) - uint(x)), az = std::int32_t(G<uint>(poly + 8) - uint(z));
    const std::int32_t bx = std::int32_t(G<uint>(poly + 12) - uint(x)), bz = std::int32_t(G<uint>(poly + 16) - uint(z));
    const std::int64_t s = std::int64_t(ax) * bz + std::int64_t(wrap_neg(bx)) * az;
    const std::int32_t q = sh2::div64(s, G<int>(poly + 48));
    G<uint>(out) = G<uint>(poly + 36).get();
    G<uint>(out + 4) = G<uint>(poly + 40).get();
    G<uint>(out + 8) = G<uint>(poly + 44).get();
    std::uint32_t size = std::uint32_t(q);
    if (q < 0) size = 0u - size;
    return std::int32_t(size >> 6);
}

// 0x060080a8: the first polygon of the grid cell `cell` (r6: a pointer to a word count and word indices of 52-byte
// records at 0x00248000; corners' X / Z at +4..+32, a triangle when bit 0 of +0 is set) that contains (`x`, `z`):
// every edge cross product (high half) non-negative. One with all of them negative, or none found, gives 0; none
// found for `block` (r14) at or below 0x060B0000 stops the SH-2 (trapa #9, tag at +236). Returns r6.
uint f_060080a8(uint block, int x, int z, uint cell) {
    uint list = G<uint>(cell);
    uint count = uint(std::int32_t(G<short>(list)));
    list += 2;
    std::uint32_t index = G<ushort>(list);
    list += 2;
    for (;;) {
        const uint r = 0x00248000u + (index & 0xffff) * 52;
        auto edge = [&](uint a, uint b) {  // corner offsets (X; Z at +4)
            const std::int32_t ax = std::int32_t(G<uint>(r + a) - uint(x)), az = std::int32_t(G<uint>(r + a + 4) - uint(z));
            const std::int32_t bx = std::int32_t(G<uint>(r + b) - uint(x)), bz = std::int32_t(G<uint>(r + b + 4) - uint(z));
            return std::int32_t((std::int64_t(ax) * bz + std::int64_t(wrap_neg(bx)) * az) >> 32);
        };
        const std::int32_t e0 = edge(4, 12), e1 = edge(12, 20);
        std::int32_t e2, e3 = 0;
        if (G<uint>(r) & 1) {
            e2 = edge(20, 4);
        } else {
            e2 = edge(20, 28);
            e3 = edge(28, 4);
        }
        if ((e3 | e0 | e1 | e2) >= 0) return r;
        if ((e3 & e0 & e1 & e2) < 0) return 0;
        if (--count == 0) break;
        index = G<ushort>(list);
        list += 2;
    }
    if (std::int32_t(block) <= std::int32_t(0x060b0000) && std::int32_t(block) < std::int32_t(0x060b2600)) {
        G<undefined4>(block + 236) = G<undefined4>(0x06008190).get();
        sat::fatal("0x060080a8: point outside every listed ground polygon (trapa #9)");
    }
    return 0;
}

// 0x060083ec: the ground under the object `object` (r14; X +24, Y +28, Z +32): the grid cell's list (0x00240000,
// as 0x06008008, none: r0 = 0) searched by 0x060080aa. A floor polygon (kind word +0 not 0) gives its kind (r0)
// and the height of the object above it (r1: Y less the plane's height, 0x0600802c's quotient >> 4); else r0 = 0.
// `poly` gets r6 (the polygon or 0). r1 when r0 is 0 is what the search left: the cell offset for an empty cell,
// the polygon for kind 0 (not modelled when no polygon is found: 0).
GroundAt f_060083ec(uint object) {
    const int x = int(G<uint>(object + 24) << 4), z = int(G<uint>(object + 32) << 4);
    const uint col = (uint(x) + 0x40000000u) >> 25;
    const uint row = (((0x40000000u - uint(z)) >> 18) & 0xffffff80u) >> 1;
    const uint cell = 0x00240000u + (row + col) * 4;
    GroundAt g{0, 0, 0};
    if (G<uint>(cell) == 0) {
        g.dy = int((row + col) * 4);
        return g;
    }
    g.poly = f_060080a8(object, x, z, cell);
    if (g.poly == 0) return g;
    g.dy = int(g.poly);
    const short kind = G<short>(g.poly);
    if (kind == 0) return g;
    // 0x0600802c's plane solve without its normal copy.
    const std::uint32_t p = g.poly;
    const std::int64_t s = std::int64_t(G<int>(p + 48)) * 0x00400000 +
                           std::int64_t(wrap_neg(x)) * G<int>(p + 36) + std::int64_t(wrap_neg(z)) * G<int>(p + 44);
    const std::int32_t height = sh2::div64(s, G<int>(p + 40));
    g.kind = kind;
    g.dy = G<int>(object + 28) - (height >> 4);
    return g;
}

// 0x060081b8: build the list of course blocks to draw around the block `block` (GBR): from the view sector (+199)
// a byte list (pointers at 0x0600821C: a flag, a first offset, then signed offsets ended by -1), offsets from the
// ground index (+240) into the 128-entry pointer table at 0x06048000. At most the count in +241 (its high nibble
// when the flag is set) and until the blocks' sizes (low word of each block's first longword) pass 1500. The block
// pointers go to 0x060AA104, their indices to 0x060AA140, the count to 0x060AA000 and 0x060AA002.
void f_060081b8(uint block) {
    std::uint32_t out = 0x060aa104, index_out = 0x060aa140;
    const std::uint32_t base = std::uint32_t(G<std::uint8_t>(block + 240)) << 2;
    wide::selection(out, G<std::uint8_t>(block + 199), base, G<std::uint8_t>(block + 241), 0x5dc);
    std::uint32_t s = G<std::uint32_t>(0x0600821c + (std::uint32_t(G<std::uint8_t>(block + 199)) << 2));
    std::uint32_t limit = G<std::uint8_t>(block + 241);
    if (G<std::int8_t>(s++) != 0) limit >>= 4;
    limit &= 0xf;
    std::uint32_t offset = std::uint32_t(std::int32_t(G<std::int8_t>(s++)));
    std::uint32_t total = 0;
    short count = 0;
    for (;;) {
        const std::uint32_t slot = (offset + base) & 0x1fc;
        const std::uint32_t entry = G<std::uint32_t>(0x06048000 + slot);
        total += G<std::uint32_t>(entry) & 0xffff;
        if (std::int32_t(total) > 0x5dc) break;
        G<std::uint32_t>(out) = entry;
        G<std::uint8_t>(index_out) = std::uint8_t(slot >> 2);
        const std::int8_t next = G<std::int8_t>(s++);
        ++count;
        if (next == -1) break;
        offset = std::uint32_t(std::int32_t(next));
        ++index_out;
        out += 4;
        if (--limit == 0) break;
    }
    G<short>(0x060aa002) = count;
    G<short>(0x060aa000) = count;
}

// 0x0600829c: the ten course points ahead of the car `block` (gbr): 0x060AA154.. = its point (+240) plus the bytes at
// 0x060082C0, modulo 0x80; 0x060AA01C = 10.
void f_0600829c(uint block) {
    const std::int32_t point = G<std::int8_t>(block + 240);
    for (std::uint32_t i = 0; i < 10; ++i)
        G<byte>(0x060aa154 + i) = byte((G<std::int8_t>(0x060082c0 + i) + point) & 0x7f);
    G<short>(0x060aa01c) = 10;
}

// 0x060082cc: player 1's course blocks in the 2P race (0x060082fc into 0x060AA104 / 0x060AA140); the count to
// 0x060AA000 and 0x060AA002.
void f_060082cc(uint block) {
    const short count = short(f_060082fc(block, 0x060aa104, 0x060aa140));
    G<short>(0x060aa002) = count;
    G<short>(0x060aa000) = count;
}

// 0x060082e4: player 2's course blocks (into 0x060AA198 / 0x060AA1D4); the count to 0x060AA020 and 0x060AA022.
void f_060082e4(uint block) {
    const short count = short(f_060082fc(block, 0x060aa198, 0x060aa1d4));
    G<short>(0x060aa022) = count;
    G<short>(0x060aa020) = count;
}

// 0x060082fc: as 0x060081b8 for the 2P race: the block pointers to `out` (r9), their indices to `index_out` (r13),
// until the blocks' sizes pass 0x300 (0x4B0 past the first course); returns the count (r6).
uint f_060082fc(uint block, uint out, uint index_out) {
    const std::int32_t size_limit = G<short>(0x060aa87e) != 0 ? 0x4b0 : 0x300;
    const std::uint32_t base = std::uint32_t(std::int32_t(G<std::int8_t>(block + 240))) << 2;
    wide::selection(out, G<std::uint8_t>(block + 199), base, G<std::uint8_t>(block + 241), size_limit);
    std::uint32_t s =G<std::uint32_t>(0x0600821c + (std::uint32_t(G<std::uint8_t>(block + 199)) << 2));
    std::uint32_t limit = G<std::uint8_t>(block + 241);
    if (G<std::int8_t>(s++) != 0) limit >>= 4;
    limit &= 0xf;
    std::uint32_t offset = std::uint32_t(std::int32_t(G<std::int8_t>(s++)));
    std::int32_t total = 0;
    uint count = 0;
    for (;;) {
        const std::uint32_t slot = (offset + base) & 0x1fc;
        const std::uint32_t entry = G<std::uint32_t>(0x06048000 + slot);
        total += std::int32_t(G<std::uint32_t>(entry) & 0xffff);
        if (total > size_limit) break;
        G<std::uint32_t>(out) = entry;
        G<std::uint8_t>(index_out) = std::uint8_t(slot >> 2);
        const std::int8_t next = G<std::int8_t>(s++);
        ++count;
        if (next == -1) break;
        offset = std::uint32_t(std::int32_t(next));
        ++index_out;
        out += 4;
        if (--limit == 0) break;
    }
    return count;
}

// 0x06008360: the course polygon under the point `pos` (r12; X +0, Z +8) for `block` (gbr): ground index to +240, the second lookup's byte 3 to +96 (old +96 to +98) and its normal pair to +184 / +188.
void f_06008360(uint block, uint pos) {
    const int x = G<int>(pos), z = G<int>(pos + 8);
    const uint col = (uint(x) + 0x04000000u) >> 21;
    const uint row = (((0x04000000u - uint(z)) >> 16) & 0xffffffe0u) << 1;
    const uint poly = f_06007f3c(x, z, 0x00244000u + (row + col) * 4, 0x00290000, 36, block);
    const std::int8_t ground = G<std::int8_t>(poly + 3);
    G<std::int8_t>(block + 240) = ground;
    const uint rec = f_06007f3c(x, z, 0x00296000u + uint(std::int32_t(ground)) * 4, 0x00293000, 44, block);
    G<short>(block + 98) = G<short>(block + 96).get();
    G<short>(block + 96) = short(G<std::uint8_t>(rec + 3).get());
    G<int>(block + 184) = G<int>(rec + 36).get();
    G<int>(block + 188) = G<int>(rec + 40).get();
}

// 0x060083b4: the ground polygon under the point `pos` (r12, x16) for `block` (r14 / gbr): its kind word to `out` (r13) +16, the normal to +0..+8, and to +12 the height above it (floor: 0x0600802c's height less Y x16) or the wall distance (0x06008060).
void f_060083b4(uint block, uint pos, uint out) {
    const int x = int(G<uint>(pos) << 4), z = int(G<uint>(pos + 8) << 4);
    const uint poly = f_06008008(block, x, z);
    const short kind = G<short>(poly);
    G<short>(out + 16) = kind;
    int distance;
    if (kind == 0) distance = f_06008060(x, z, poly, out);
    else distance = f_0600802c(x, z, poly, out) - int(G<uint>(pos + 4) << 4);
    G<int>(out + 12) = distance;
}

// 0x060084d0: the two players' places (+182: 1 or 2): more laps (+202) first, then the course point (+96), then
// which is ahead along car 0's course direction (+184 / +188 against the X / Z difference, the high longword of the
// 64-bit sum: car 0 first when it is not negative).
void f_060084d0() {
    constexpr std::uint32_t car0 = 0x060b0000, car1 = 0x060b0600;
    bool car0_first;
    const short laps0 = G<short>(car0 + 202), laps1 = G<short>(car1 + 202);
    const short point0 = G<short>(car0 + 96), point1 = G<short>(car1 + 96);
    if (laps0 != laps1) {
        car0_first = !(laps1 > laps0);
    } else if (point0 != point1) {
        car0_first = !(point1 > point0);
    } else {
        const std::int64_t dx = std::int32_t(G<uint>(car0 + 24) - G<uint>(car1 + 24));
        const std::int64_t dz = std::int32_t(G<uint>(car0 + 32) - G<uint>(car1 + 32));
        const std::int64_t sum = std::int64_t(G<int>(car0 + 184)) * dx + std::int64_t(G<int>(car0 + 188)) * dz;
        car0_first = std::int32_t(std::uint64_t(sum) >> 32) >= 0;
    }
    G<byte>(car0 + 182) = byte(car0_first ? 1 : 2);
    G<byte>(car1 + 182) = byte(car0_first ? 2 : 1);
}

// 0x06008568: the controls of the car `block` (r14 / gbr) by its kind +8 (16-bit offsets at 0x06008578): 0 the
// pad 1 (held 0x060AA990, pressed 0x060AA00A, layout 0x060AA80F, analog 0x060AA99C) packed into +276 by 0x0600862c
// and recorded at +0x574 (up to +0x578); 2 / 4 replayed from +0x574; 6 pad 1 without recording; 8 pad 2 (0x060AA996,
// 0x060AA00C, 0x060AA814, 0x060AA9A0).
// At tick 60 (D0007) the pad is read every step. The game's buffer keeps one word a 30 Hz frame: the even sub-step's,
// with the gear presses of the odd step before it OR'd in (kept meanwhile in +279, which 0x0600862c always writes 0
// and nothing reads), so a playback at 30 keeps every gear change. The odd step's own word goes to the host-side store
// (lib.h, odd_pad_*), keyed by the even word's address. A playback at 60 takes the odd step's word from there and
// takes the merged presses out of the even word (a press is an edge: no bit is pressed on two fields in a row); where
// there is none (recorded at 30) each word plays on both steps, its presses on the even one only. A recording at 30
// clears the store's entry of each word it writes.
void f_06008568(uint block) {
    const std::uint32_t r8 = block + 0x500;
    const std::uint32_t at = 0x06008576 + std::uint32_t(std::int32_t(G<short>(0x06008578 + std::uint32_t(G<short>(block + 8)))));
    constexpr std::uint16_t kPresses = 0x0030;  // the recorded word's presses: gear up / down (0x0600975c)
    switch (at) {
    case 0x06008584: {
        const std::uint16_t odd_presses = rate::halves() ? std::uint16_t(G<std::uint8_t>(block + 279) & kPresses) : 0;
        f_0600862c(block, 4, G<uint>(0x060aa99c), G<std::int8_t>(0x060aa80f), G<short>(0x060aa00a), G<short>(0x060aa990));
        const std::uint32_t p = G<uint>(r8 + 116);
        if (!rate::full()) {
            const std::uint16_t word = G<ushort>(block + 276);
            G<std::uint8_t>(block + 279) = std::uint8_t(word & kPresses);
            odd_pad_set_odd(p - 2, word);
            break;
        }
        if (std::int32_t(p) < std::int32_t(G<uint>(r8 + 120).get())) {
            const std::uint16_t word = G<ushort>(block + 276);
            G<undefined2>(p) = undefined2(word | odd_presses);
            G<uint>(r8 + 116) = p + 2;
            if (rate::halves()) odd_pad_record(p, odd_presses, std::uint16_t(word & ~kPresses));
            else odd_pad_clear(p, 2);
        }
        break;
    }
    case 0x060085b4: {
        const std::uint32_t p = G<uint>(r8 + 116);
        OddPad side;
        if (!rate::full()) {
            if (odd_pad_find(p - 2, side)) G<undefined2>(block + 276) = side.odd;
            else G<undefined2>(block + 276) = undefined2(G<ushort>(p - 2) & ~std::uint32_t(kPresses));
            break;
        }
        std::uint16_t word = G<ushort>(p);
        if (rate::halves() && odd_pad_find(p, side)) word = std::uint16_t(word & ~side.merged);
        G<undefined2>(block + 276) = word;
        G<uint>(r8 + 116) = p + 2;
        break;
    }
    case 0x060085c4:
        f_0600862c(block, 4, G<uint>(0x060aa99c), G<std::int8_t>(0x060aa80f), G<short>(0x060aa00a), G<short>(0x060aa990));
        break;
    case 0x060085d8:
        f_0600862c(block, 8, G<uint>(0x060aa9a0), G<std::int8_t>(0x060aa814), G<short>(0x060aa00c), G<short>(0x060aa996));
        break;
    default: unported(at);
    }
}

// 0x060085ec: keep `value` (r0, the presses of pad 1) at 0x060AA00A.
void f_060085ec(ushort value) { G<ushort>(0x060aa00a) = value; }

// 0x060085f4: keep `value` (r0, the presses of pad 2) at 0x060AA00C.
void f_060085f4(ushort value) { G<ushort>(0x060aa00c) = value; }

namespace {
// 0x06008612: with any of bits 0x7000 of the controls +276 (the pressed byte), toggle bit 1 of the byte `view`
// ((byte + 2) & 2). Returns the controls >> 8 (r0).
uint toggle_view(uint block, std::uint32_t view) {
    const std::uint32_t controls = G<uint>(block + 276) >> 8;
    if ((controls & 0x70) != 0) G<byte>(view) = byte((G<byte>(view) + 2) & 2);
    return controls;
}
}  // namespace

// 0x060085fc: the view change of player 2 (0x060AA01F).
uint f_060085fc(uint block) { return toggle_view(block, 0x060aa01f); }

// 0x06008604: the view change of player 1 (0x060AA01B), not with 0x060AA810 == 2.
uint f_06008604(uint block) {
    if (G<std::int8_t>(0x060aa810) == 2) return 2;
    return toggle_view(block, 0x060aa01b);
}

// 0x0600862c: pack a pad into the controls +276 of the car `block` (gbr): `held` (r13), `pressed` (r12), the button
// layout `layout` (r11: 8 words per layout at 0x060086C8, the second set 64 bytes on when bit `bit` (r9) of
// 0x060AA803 is set, which also makes the top bits 8), the analog byte from `analog` (r10, its top byte). Top byte:
// the held bits 0xC0 of the high pad byte, 1 / 2 for the first two held buttons; next byte: 0x20 / 0x10 / 0x40 / 0x20 /
// 0x10 for the next pressed buttons (the first two in the top byte before the shift).
void f_0600862c(uint block, int bit, uint analog, int layout, int pressed, int held) {
    std::uint32_t table = 0x060086c8 + (std::uint32_t(layout) & 0x7f) * 16;
    std::uint32_t r0 = (std::uint32_t(held) >> 8) & 0xc0;
    if ((G<byte>(0x060aa803) & std::uint32_t(bit)) != 0) {
        r0 = 8;
        table += 64;
    }
    auto word = [&]() {
        const std::int32_t w = G<short>(table);
        table += 2;
        return std::uint32_t(w);
    };
    if (std::uint32_t(held) & word()) r0 |= 0x01;
    if (std::uint32_t(held) & word()) r0 |= 0x02;
    if (std::uint32_t(pressed) & word()) r0 |= 0x20;
    if (std::uint32_t(pressed) & word()) r0 |= 0x10;
    std::uint32_t w = word();
    r0 <<= 8;
    if (std::uint32_t(pressed) & w) r0 |= 0x40;
    if (std::uint32_t(pressed) & word()) r0 |= 0x20;
    w = word();
    if (std::uint32_t(pressed) & w) r0 |= 0x10;
    r0 <<= 8;
    G<uint>(block + 276) = r0 | (analog & 0xff000000u);
}

// 0x06008748: nothing (an empty hook).
void f_06008748(uint) {}

// 0x0600874c: +168 of the car `block` (gbr) times 0xD70A (r0).
int f_0600874c(uint block) { return sh2::fixmul(G<int>(block + 168), 0xd70a); }

// 0x06008770: nothing (an empty hook; 0x06009124 calls it at low speed).
void f_06008770() {}

// 0x06008774: +808 of the car `block` (gbr) moves 0xE666 of the way to 0x0600874c's value; returns it negated (r0).
// (at tick 60 the share a half step takes, rate::ease; D0007)
int f_06008774(uint block) {
    const std::int32_t target = f_0600874c(block);
    const std::int32_t now = G<int>(block + 808);
    const std::int32_t next =
        std::int32_t(uint(now) + uint(rate::ease(0xe666, std::int32_t(uint(target) - uint(now)))));
    G<int>(block + 808) = next;
    return wrap_neg(next);
}

// 0x06008798: nothing (an empty hook; 0x06009124 calls it at speed, with values in r4..r6 that it ignores).
void f_06008798() {}

// 0x0600879c: the gearbox state of the car `block` (gbr): +832 = 60, +860 / +864 / +848 / +852 = 0, +840 =
// 0x03200000; 0x06008bb8 (nothing) and the counters 0x06008bc0; the torque curve +856 (0x06008DD4, 0x06008F68 with
// +244 set); +884 = 0x11000 for model sets 10 / 13 (+92), else 0x10000, with the gear table +904 0x06008DBC, else
// 0x06008DA4; +888 = 0x30000.
void f_0600879c(uint block) {
    G<uint>(block + 832) = 60u;
    G<uint>(block + 860) = 0u;
    G<uint>(block + 864) = 0u;
    f_06008bb8();
    f_06008bc0(block);
    G<uint>(block + 840) = 0x03200000u;
    G<uint>(block + 848) = 0u;
    G<uint>(block + 852) = 0u;
    G<uint>(block + 856) = G<std::int8_t>(block + 244) != 0 ? 0x06008f68u : 0x06008dd4u;
    const std::int32_t set = G<std::int8_t>(block + 92);
    const bool heavy = set == 10 || set == 13;
    G<uint>(block + 884) = heavy ? 0x00011000u : 0x00010000u;
    G<uint>(block + 904) = heavy ? 0x06008dbcu : 0x06008da4u;
    G<uint>(block + 888) = 0x00030000u;
}

// 0x06008810: the engine and gearbox of the car `block` (r14 / gbr; `slip` r4 = block + 152, the wheel slip): the
// throttle +160 (0x4CCC while the shift timer +860 runs, 0 from race state +10 >= 2), the gear +176 (automatic
// 0x06008ce8, manual +244 keeps it), the ratio +844 (+888 times the gear table +904) and the inertia +880; the
// direction along the car's heading (+48 + +16) of the velocity +36 (on the master's / slave's matrix stack + 48);
// the engine speed +140 towards the target +840 (in gear) or the target itself, the slip, +52 / +56, the throttle
// factor +852, the torque (0x06008b38) and its sounds (0x06008bcc), the new target +840. Result r0: the drive force
// less the drag (0x06008d64, against the motion).
// At tick 60 (D0007): the timers +860 / +864 and the sound state count on the even sub-step; the engine speed's step
// limit is halved, and a free engine (no gear) and the wheel angle +56 take half of their per-tick change.
int f_06008810(uint block, uint slip) {
    std::int32_t throttle = G<int>(block + 160);
    const std::int32_t hold = G<int>(block + 860);
    if (hold > 0) {
        if (rate::full()) G<int>(block + 860) = hold - 1;
        throttle = 0x4ccc;
    }
    const std::int32_t wait = G<int>(block + 864);
    if (wait < 0 && rate::full()) G<int>(block + 864) = wait + 1;
    if (G<short>(block + 10) >= 2) throttle = 0;
    // The automatic shift decision runs once per tick, after the original
    // pedal update. Estimate its endpoint from the held input. The torque
    // calculation below still uses the live half-step throttle.
    const bool automatic = G<std::int8_t>(block + 244) == 0;
    int shift_throttle = throttle;
    if (automatic && rate::halves() && rate::full() && hold <= 0 && G<short>(block + 10) == 1) {
        const uint table = (G<short>(block + 276) & 1) != 0 ? 0x06009914u : 0x0600991cu;
        shift_throttle += rate::half_b(f_060098c8(table, throttle));
        if (shift_throttle < 0) shift_throttle = 0;
        if (shift_throttle > 0x10000) shift_throttle = 0x10000;
    }
    const int selected = automatic ? f_06008ce8(block, shift_throttle) : f_06008ca4(G<short>(block + 176));
    G<short>(block + 176) = short(selected);
    std::int32_t gear = 0;
    if (G<short>(block + 10) != 0 && G<int>(block + 860) == 0) gear = G<short>(block + 176);
    if ((G<uint>(0x060aa168) & 1) == 0) f_06008bbc();

    const std::int32_t ratio =
        sh2::fixmul(G<int>(block + 888), G<int>(G<uint>(block + 904) + std::uint32_t(gear + 1) * 4));
    G<int>(block + 844) = ratio;
    const std::int32_t inertia = 0x00346dc6 + sh2::div64(sh2::widen(0x00346dc6), ratio);
    G<int>(block + 880) = inertia;

    // The SH-2 reads BCR1's low word as signed: above 0 on the master (matrix 0x060D1000), else the slave's.
    const std::uint32_t m = (hw::on_slave() ? 0x060d1800u : 0x060d1000u) + 48;
    f_06017d24(P<int>(m));
    f_06017fbc(P<int>(m), G<int>(block + 48) + G<int>(block + 16));
    std::int32_t along;
    {
        SatStack frame;
        const Ptr<int> forward = frame.alloc<int>(3);
        f_0601b9c4(P<int>(m), P<int>(0x06008aec), forward);
        along = f_0601b910(P<int>(block + 36), forward);
    }
    std::int32_t resist = 0;
    if (along >= 0)
        resist = sh2::fixmul(G<int>(block + 844), sh2::fixmul(G<int>(block + 148), G<int>(0x060aa174)));

    if (gear != 0) {
        std::int32_t target = G<int>(block + 836) + resist;
        if (target < 0) target = 0;
        else if (!(0x22600000 > target)) target = 0x22600000;
        G<int>(block + 840) = target;
        std::int32_t step = target - G<int>(block + 140);
        const std::int32_t limit = rate::half_a(0x01900000);
        if (!(limit > step)) step = limit;
        else if (!(step > -limit)) step = -limit;
        std::int32_t rpm = G<int>(block + 140) + step;
        G<int>(block + 140) = rpm;
        if (G<std::int8_t>(block + 95) == 2) rpm = sh2::fixmul(sh2::fixmul(G<int>(slip), 0xf333) + 0x10000, rpm);
        std::int32_t s = sh2::div64(sh2::widen(rpm - resist), rpm);
        if (!(s > 0)) s = wrap_neg(s);
        if (!(0x10000 >= s)) s = 0x10000;
        G<int>(slip) = s;
        // (overwritten below, as on the SH-2)
        G<int>(block + 52) = sh2::mul_high(
            0x002468ac, sh2::div64(std::int64_t(G<int>(block + 140).get()) * 0x0006487e, G<int>(block + 844)));
    } else {
        G<int>(block + 140) = G<int>(block + 840).get();
        G<int>(block + 52) = sh2::fixmul(G<int>(block + 148), 0x35555);
        G<int>(slip) = 0;
    }
    G<int>(block + 52) = sh2::fixmul(G<int>(block + 148), 0x35555);
    G<int>(block + 56) =
        std::int32_t(std::uint32_t(rate::half(G<int>(block + 52).get())) + std::uint32_t(G<int>(block + 56).get()));
    if (!(G<int>(block + 140) > 0x03e80000 && along > 0)) G<int>(slip) = 0;

    std::int32_t factor = 0x10000;
    if (throttle > 0xcccc) {
        const std::int32_t rpm = G<int>(block + 140);
        if (0x17700000 > rpm) factor -= sh2::mul_high(0x000aec33, 0x17700000 - rpm);
    }
    G<int>(block + 852) = factor;
    G<int>(block + 848) = G<int>(slip).get();

    const std::int32_t torque = f_06008b38(block, G<int>(block + 140), throttle);
    if (rate::full()) f_06008bcc(block, torque);
    const std::int32_t change = sh2::div64(std::int64_t(torque - 0x147b) * (std::int64_t(1) << 32), inertia);
    const auto clamp_rpm = [](std::int32_t v) { return v < 0 ? 0 : !(0x22600000 > v) ? 0x22600000 : v; };
    const std::int32_t target = clamp_rpm(G<int>(block + 140) + change);
    // (the free engine's next speed: half the change a step at tick 60; the pull keeps the per-tick target)
    G<int>(block + 840) = clamp_rpm(G<int>(block + 140) + rate::half(change));
    const std::int32_t pull = sh2::mul_high(inertia, target - resist);
    std::int32_t force = 0;
    if (gear != 0 && 1 >= G<short>(block + 10)) force = sh2::fixmul(sh2::fixmul(pull, G<int>(block + 844)), 0x35555);
    std::int32_t drag = f_06008d64(block);
    // At rest the first half of a brake impulse can cross zero. The original
    // samples the sign once. Reversing the second half would cancel that impulse.
    bool reverse = along < 0;
    if (rate::halves() && (block == 0x060b0000u || block == 0x060b0600u)) {
        auto& direction = rate::state().brake_direction[block == 0x060b0600u ? 1 : 0];
        if (rate::full()) direction = drag == 0 ? 0 : reverse ? -1 : 1;
        else if (direction != 0) reverse = direction < 0;
    }
    if (reverse) drag = wrap_neg(drag);
    return force - drag;
}

// 0x06008af8: the engine speed change +836 of the car `block` (gbr): (the drive force `drive` (r5) less `drive_sum`
// (r4, the wheels' share) times the throttle factor +852) times 0x5851, shifted up 32 bits, over the inertia +880 times
// the ratio +844.
// The caller samples this feedback once per original tick. Feeding the
// shortfall into both halves doubles the rate of the engine/slip loop.
void f_06008af8(uint block, int drive_sum, int drive) {
    const std::int32_t excess = wrap_neg(sh2::fixmul(drive_sum, G<int>(block + 852)) - drive);
    const std::int32_t divisor = sh2::fixmul(G<int>(block + 880), G<int>(block + 844));
    const std::int32_t high = sh2::fixmul(excess, 0x5851);
    G<int>(block + 836) = sh2::div64(std::int64_t(high) * (std::int64_t(1) << 32), divisor);
}

// 0x06008b38: the engine torque of the car `block` (gbr) at engine speed `rpm` (r4) and `throttle` (r5): the curve
// +856 (16.16 longwords, a step per rpm / 110, interpolated by (rpm's integer part mod 100) / 100: the 32-bit
// division unit's remainder), times +884, the throttle, 0x2C000 and the high half of its product with +684 (r0).
int f_06008b38(uint block, int rpm, int throttle) {
    const std::int32_t whole = std::int16_t(std::uint32_t(rpm) >> 16);
    const std::int32_t rest = whole % 100;  // DVDNT = whole, DVSR = 100, remainder read from 0xFFFFFF18
    const std::int32_t frac = sh2::mul_high(std::int32_t(std::uint32_t(rest) << 16), 0x028f5c28);
    const std::int32_t index = std::int16_t(std::uint32_t(sh2::mul_high(rpm, 0x0253c825)) >> 16);
    const std::uint32_t entry = G<uint>(block + 856) + std::uint32_t(index) * 4;
    std::int32_t v = G<int>(entry);
    v += sh2::fixmul(frac, G<int>(entry + 4) - v);
    v = sh2::fixmul(G<int>(block + 884), v);
    v = sh2::fixmul(throttle, v);
    v = sh2::fixmul(v, 0x2c000);
    return sh2::mul_high(G<int>(block + 684), v);
}

// 0x06008bb8: nothing.
void f_06008bb8() {}

// 0x06008bbc: nothing (an empty hook).
void f_06008bbc() {}

// 0x06008bc0: clear the counters +868 / +872 / +876 of the car `block` (gbr).
void f_06008bc0(uint block) {
    G<uint>(block + 868) = 0u;
    G<uint>(block + 872) = 0u;
    G<uint>(block + 876) = 0u;
}

// 0x06008bcc: the engine sound state +876 of the car `block` (gbr) by the `torque` (r4, kept; 16-bit offsets at
// 0x06008BDC): 0 counts +872 up while above 0x2666 (to state 1 past 30), else down to 0; 1 below 0x28F: sound 22
// (not for model sets 10 / 13, +92) when racing (+10) and the car kind's flag (+8 / 2 into the bytes at 0x06008C9C)
// is set, then +872 = 0 and state 2; 2: a random sound of the eight bytes at 0x06008C94 (0x0601d6cc) under the same
// conditions, then state 0.
void f_06008bcc(uint block, int torque) {
    const std::uint32_t state = G<uint>(block + 876);
    const std::uint32_t at = 0x06008bda + std::uint32_t(std::int32_t(G<short>(0x06008bdc + (state << 1))));
    auto sound_on = [&]() {
        if (G<short>(block + 10) == 0) return false;
        const std::uint32_t kind = std::uint32_t(std::int32_t(G<short>(block + 8))) >> 1;
        return G<std::int8_t>(0x06008c9c + kind) != 0;
    };
    switch (at) {
    case 0x06008be2:
        if (torque > 0x2666) {
            const std::int32_t n = G<int>(block + 872) + 1;
            G<int>(block + 872) = n;
            if (n > 30) G<int>(block + 876) = 1;
        } else {
            std::int32_t n = G<int>(block + 872) - 1;
            if (n < 0) n = 0;
            G<int>(block + 872) = n;
        }
        break;
    case 0x06008c0c:
        if (0x28f > torque) {
            if (sound_on()) {
                const std::int32_t set = G<std::int8_t>(block + 92);
                if (set != 10 && set != 13) f_06016fbc(22);
            }
            G<int>(block + 872) = 0;
            G<int>(block + 876) = 2;
        }
        break;
    case 0x06008c4a:
        if (sound_on()) {
            const std::uint32_t pick = std::uint32_t(f_0601d6cc()) & 7;
            f_06016fbc(undefined1(G<std::int8_t>(0x06008c94 + pick)));
        }
        G<int>(block + 876) = 0;
        break;
    default: unported(at);
    }
}

// 0x06008ca4: the manual gearbox's gear: `gear` (r4) unchanged (r0).
int f_06008ca4(int gear) { return gear; }

// 0x06008ce8: the automatic gear of the car `block` (gbr) with `throttle` (r4): 1 before the race (+10 == 0);
// otherwise after 15 frames (+832) up above engine speed 0x1EF00000 with slip +848 under 0x1999, down below
// 0x0CE40000 + throttle * 0x0ABE0000, within 1..4; a change restarts the count. Result r0.
int f_06008ce8(uint block, int throttle) {
    if (G<short>(block + 10) == 0) return 1;
    if (!rate::full()) return G<short>(block + 176);
    const std::int32_t rpm = G<int>(block + 140);
    std::int32_t gear = G<short>(block + 176);
    const std::int32_t count = G<int>(block + 832) + 1;
    G<int>(block + 832) = count;
    if (15 > count) return gear;
    if (rpm > 0x1ef00000 && 0x1999 > G<int>(block + 848)) ++gear;
    else if (sh2::fixmul(0x0abe0000, throttle) + 0x0ce40000 > rpm) --gear;
    if (1 > gear) gear = 1;
    else if (gear > 4) gear = 4;
    if (G<short>(block + 176) != gear) G<int>(block + 832) = 0;
    return gear;
}

// 0x06008d64: the brake drag of the car `block` (gbr): +93 = brake pedal +164 down; the pedal (0x8000 from race state
// +10 >= 2) times the high half of +684 * 0x05000000, not below 0 (r0).
int f_06008d64(uint block) {
    std::int32_t brake = G<int>(block + 164);
    G<std::int8_t>(block + 93) = std::int8_t(brake != 0 ? 1 : 0);
    if (G<short>(block + 10) >= 2) brake = 0x8000;
    const std::int32_t scale = sh2::mul_high(G<int>(block + 684), 0x05000000);
    std::int32_t drag = sh2::fixmul(scale, brake);
    if (drag < 0) drag = 0;
    return drag;
}

}  // namespace stratos::game
