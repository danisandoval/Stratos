// Ported functions at 0x0600C000-0x0600CFFF.
#include "game/fixed.h"
#include "game/functions.h"
#include "game/hw.h"
#include "game/rate.h"

namespace stratos::game {

namespace {
// SH-2 neg: wraps at 0x80000000.
std::int32_t neg32(std::int32_t v) { return std::int32_t(0u - std::uint32_t(v)); }

// 0x0600c118's unit vector of the vector at `v` (r0, r1, r2 on the SH-2), read back from the port stack.
Sh2Vec unit_dc(uint v) {
    SatStack stack;
    const Ptr<int> u = stack.alloc<int>(3);
    f_0600c118(P<int>(v), u);
    return {u[0].get(), u[1].get(), u[2].get()};
}

// One row of a matrix times a vector (MAC sum, middle 32 bits) plus the row's translation.
std::int32_t row_dc(uint row, uint v) {
    return sh2::mid(std::int64_t(G<int>(row)) * G<int>(v) + std::int64_t(G<int>(row + 4)) * G<int>(v + 4) +
                    std::int64_t(G<int>(row + 8)) * G<int>(v + 8)) +
           G<int>(row + 12);
}

// The MAC sum of the squares of a 3-vector (dmuls.l then two mac.l): 64 bits, wrapping.
std::int64_t sum_of_squares(std::int32_t x, std::int32_t y, std::int32_t z) {
    const std::uint64_t s = std::uint64_t(std::int64_t(x) * x) + std::uint64_t(std::int64_t(y) * y) +
                            std::uint64_t(std::int64_t(z) * z);
    return std::int64_t(s);
}

// Swap the 3 x 3 part of the matrix `m` about its diagonal (longwords 1 / 4, 2 / 8, 6 / 9), as 0x0600c198 and
// 0x0600c368 do in place.
void transpose3(Ptr<int> m) {
    auto swap = [&](int a, int b) {
        const int va = m[a], vb = m[b];
        m[a] = vb;
        m[b] = va;
    };
    swap(1, 4);
    swap(2, 8);
    swap(6, 9);
}

// The race-position value of a race object: its lap word (+202) times 128 plus its course point (+240).
std::int32_t race_position(std::uint32_t object) {
    return (std::int32_t(std::uint32_t(std::int32_t(G<short>(object + 202))) << 8) >> 1) + G<std::int8_t>(object + 240);
}

// The index of the course point `point` in the byte list at `list` (`count`: the 16-bit word at `count_at`, a
// dt loop), or -1.
std::int32_t find_point(std::uint32_t list, std::uint32_t count_at, std::int32_t point) {
    std::uint32_t count = std::uint32_t(std::int32_t(G<short>(count_at)));
    std::int32_t i = 0;
    do {
        if (G<std::int8_t>(list++) == point) return i;
        ++i;
    } while (--count != 0);
    return -1;
}

// The draw callback (+4) of the race object `object`: 0x06006988 when its course point is in the list of drawn
// course blocks (0x060AA140, count 0x060AA002), else 0x06006990; bit 0 of the old value kept.
void set_draw_callback(std::uint32_t object) {
    const std::uint32_t cb =
        find_point(0x060aa140, 0x060aa002, G<std::int8_t>(object + 240)) >= 0 ? 0x06006988u : 0x06006990u;
    G<uint>(object + 4) = cb | (G<uint>(object + 4) & 1);
}
}  // namespace

// 0x0600c038: 0x0600c04c for the point (`x`, `y`, `z`: r1, r2, r3) put on the stack, with the matrix `m` (r4).
// Returns its r1-r3.
Sh2Vec f_0600c038(int x, int y, int z, Ptr<int> m) {
    SatStack frame;
    const Ptr<int> v = frame.alloc<int>(3);
    v[0] = x;
    v[1] = y;
    v[2] = z;
    return f_0600c04c(m, v);
}

// 0x0600c04c: the point `v` (r5) through the matrix `m` (r4), left in r1, r2, r3 (returned; r4 restored).
Sh2Vec f_0600c04c(Ptr<int> m, Ptr<int> v) {
    return {row_dc(m.addr, v.addr), row_dc(m.addr + 16, v.addr), row_dc(m.addr + 32, v.addr)};
}

// 0x0600c08c: the point (`x`, `y`, `z`: r1, r2, r3, put on the stack) through rows 0 and 2 of the matrix `m` (r4) (0x0600c0a0; r1, r3 returned).
Sh2XZ f_0600c08c(int x, int y, int z, Ptr<int> m) {
    SatStack frame;
    const Ptr<int> v = frame.alloc<int>(3);
    v[0] = x;
    v[1] = y;
    v[2] = z;
    return f_0600c0a0(m, v);
}

// 0x0600c0a0: the X and Z of the point `v` (r5) through the matrix `m` (r4), left in r1 and r3 (returned; r2 untouched).
Sh2XZ f_0600c0a0(Ptr<int> m, Ptr<int> v) { return {row_dc(m.addr, v.addr), row_dc(m.addr + 32, v.addr)}; }

// 0x0600c0ce: the point (`x`, `y`, `z`: r1, r2, r3, put on the stack) through rows 0 and 2 of the matrix `m` (r4) into `out` (r6) +0 / +8 (0x0600c0e4).
void f_0600c0ce(int x, int y, int z, Ptr<int> m, Ptr<int> out) {
    SatStack frame;
    const Ptr<int> v = frame.alloc<int>(3);
    v[0] = x;
    v[1] = y;
    v[2] = z;
    f_0600c0e4(m, v, out);
}

// 0x0600c0e4: the X and Z of the point `v` (r5) through the matrix `m` (r4) into `out` (r6) +0 and +8 (+4 untouched; also left in r1, r3, unused).
void f_0600c0e4(Ptr<int> m, Ptr<int> v, Ptr<int> out) {
    const std::int32_t x = row_dc(m.addr, v.addr), z = row_dc(m.addr + 32, v.addr);
    out[0] = x;
    out[2] = z;
}

// 0x0600c118: the unit vector of `v` (r4), 16.16, which the SH-2 code returns in r0, r1, r2; here it goes to
// `unit`. A zero vector gives (0, 0, 1).
void f_0600c118(Ptr<int> v, Ptr<int> unit) {
    const std::int64_t x = v[0], y = v[1], z = v[2];
    const std::int32_t length = sh2::sqrt_of_sum(x * x + y * y + z * z, 127);
    if (length == 0) {
        unit[0] = 0;
        unit[1] = 0;
        unit[2] = 0x10000;
        return;
    }
    unit[0] = sh2::div64(sh2::widen(v[0]), length);
    unit[1] = sh2::div64(sh2::widen(v[1]), length);
    unit[2] = sh2::div64(sh2::widen(v[2]), length);
}

// 0x0600c198: push the car `block` (r14 / gbr) out of `other` (r12) when they are close: their offset, its length
// and direction (0x0601b8cc, 0x0600c118); each car's box (scaled 0xE666, 0x3333, 0x1E666 and turned by minus its
// Z, X and Y angles) measured along the line (0x0600bff0, 0x0600bcbc); when the two extents pass the distance, half
// the overlap along the line pushed into a vector, and with any overlap that vector turned back to the car's own
// axes (0x0600c04c) and added to its +100..+108, bit 1 of +198 set.
// At tick 60 (D0007) these pushes (0x0600c198, 0x0600c368, 0x0600c550) are made at every step with half their size: the
// overlap is measured between the cars' poses now, a state, so the push it gives each tick is a spring's, and a half
// step takes half of it. (0x06007954 gathers the player's pushes until their size passes its threshold: with halves
// it passes it at the same time.)
void f_0600c198(uint block, uint other) {
    SatStack frame;
    const Ptr<int> s = frame.alloc<int>(27);  // 0x6C bytes: offset +0, push +24, unit +36, distance +48,
                                               // extent +52, deepest +56, matrix +60
    s[14] = 0;
    s[6] = 0;
    s[7] = 0;
    s[8] = 0;
    const std::int32_t dx = std::int32_t(G<uint>(block + 24) - G<uint>(other + 24));
    const std::int32_t dy = std::int32_t(G<uint>(block + 28) - G<uint>(other + 28));
    const std::int32_t dz = std::int32_t(G<uint>(block + 32) - G<uint>(other + 32));
    const std::int64_t sum = sum_of_squares(dx, dy, dz);
    if (std::int32_t(sum >> 32) >= 9) return;
    s[0] = dx;
    s[1] = dy;
    s[2] = dz;
    s[12] = std::int32_t(f_0601b8cc(uint(sh2::mid(sum))));
    const Ptr<int> unit = s + 9;
    f_0600c118(s, unit);
    const Ptr<int> m = s + 15;
    f_06017d24(m);
    f_06017ebc(m, 0xe666, 0x3333, 0x1e666);
    f_0601800c(m, neg32(G<int>(other + 20)));
    f_06017f70(m, neg32(G<int>(other + 12)));
    f_06017fbc(m, neg32(G<int>(other + 16)));
    f_0600bff0(m, unit, s);
    s[13] = f_0600bcbc(s);
    s[9] = neg32(s[9]);
    s[10] = neg32(s[10]);
    s[11] = neg32(s[11]);
    f_06017d24(m);
    f_0601800c(m, neg32(G<int>(block + 20)));
    f_06017f70(m, neg32(G<int>(block + 12)));
    f_06017fbc(m, neg32(G<int>(block + 16)));
    f_0600bff0(m, unit, unit);
    s[0] = sh2::fixmul(0xe666, s[9]);
    s[1] = sh2::fixmul(0x3333, s[10]);
    s[2] = sh2::fixmul(0x1e666, s[11]);
    const std::int32_t extents = std::int32_t(std::uint32_t(s[13]) + std::uint32_t(f_0600bcbc(s)));
    if (extents > s[12]) {
        const std::int32_t depth = std::int32_t((std::uint32_t(extents) - std::uint32_t(s[12].get())) >> 1);
        if (depth > s[14]) s[14] = depth;
        s[6] = std::int32_t(std::uint32_t(s[6].get()) - std::uint32_t(sh2::fixmul(depth, s[9])));
        s[7] = std::int32_t(std::uint32_t(s[7].get()) - std::uint32_t(sh2::fixmul(depth, s[10])));
        s[8] = std::int32_t(std::uint32_t(s[8].get()) - std::uint32_t(sh2::fixmul(depth, s[11])));
    }
    if (s[14] > 0) {
        transpose3(m);
        const Sh2Vec p = f_0600c04c(m, s + 6);
        G<uint>(block + 100) = G<uint>(block + 100) + std::uint32_t(rate::half(p.x));
        G<uint>(block + 104) = G<uint>(block + 104) + std::uint32_t(rate::half(p.y));
        G<uint>(block + 108) = G<uint>(block + 108) + std::uint32_t(rate::half(p.z));
        G<byte>(block + 198) = byte(G<byte>(block + 198) | 2);
    }
}

// 0x0600c368: as 0x0600c198 for the car `block` (r14 / gbr) and one race object `other` (r12), without the deepest
// value: half the overlap (arithmetic shift) along the line, turned back by 0x0600c038 and added to +100..+108,
// bit 1 of +198 set.
void f_0600c368(uint block, uint other) {
    SatStack frame;
    const Ptr<int> s = frame.alloc<int>(23);  // 0x5C bytes: offset +0, unit +24, distance +36, extent +40,
                                               // matrix +44
    const std::int32_t dx = std::int32_t(G<uint>(block + 24) - G<uint>(other + 24));
    const std::int32_t dy = std::int32_t(G<uint>(block + 28) - G<uint>(other + 28));
    const std::int32_t dz = std::int32_t(G<uint>(block + 32) - G<uint>(other + 32));
    const std::int64_t sum = sum_of_squares(dx, dy, dz);
    if (std::int32_t(sum >> 32) >= 9) return;
    s[0] = dx;
    s[1] = dy;
    s[2] = dz;
    s[9] = std::int32_t(f_0601b8cc(uint(sh2::mid(sum))));
    const Ptr<int> unit = s + 6;
    f_0600c118(s, unit);
    const Ptr<int> m = s + 11;
    f_06017d24(m);
    f_06017ebc(m, 0xe666, 0x3333, 0x1e666);
    f_0601800c(m, neg32(G<int>(other + 20)));
    f_06017f70(m, neg32(G<int>(other + 12)));
    f_06017fbc(m, neg32(G<int>(other + 16)));
    f_0600bff0(m, unit, s);
    s[10] = f_0600bcbc(s);
    s[6] = neg32(s[6]);
    s[7] = neg32(s[7]);
    s[8] = neg32(s[8]);
    f_06017d24(m);
    f_0601800c(m, neg32(G<int>(block + 20)));
    f_06017f70(m, neg32(G<int>(block + 12)));
    f_06017fbc(m, neg32(G<int>(block + 16)));
    f_0600bff0(m, unit, unit);
    s[0] = sh2::fixmul(0xe666, s[6]);
    s[1] = sh2::fixmul(0x3333, s[7]);
    s[2] = sh2::fixmul(0x1e666, s[8]);
    const std::int32_t extents = std::int32_t(std::uint32_t(s[10]) + std::uint32_t(f_0600bcbc(s)));
    if (extents > s[9]) {
        const std::int32_t depth = std::int32_t(std::uint32_t(extents) - std::uint32_t(s[9].get())) >> 1;
        transpose3(m);
        const std::int32_t k = neg32(depth);
        const Sh2Vec p = f_0600c038(sh2::fixmul(k, s[6]), sh2::fixmul(k, s[7]), sh2::fixmul(k, s[8]), m);
        G<uint>(block + 100) = G<uint>(block + 100) + std::uint32_t(rate::half(p.x));
        G<uint>(block + 104) = G<uint>(block + 104) + std::uint32_t(rate::half(p.y));
        G<uint>(block + 108) = G<uint>(block + 108) + std::uint32_t(rate::half(p.z));
        G<byte>(block + 198) = byte(G<byte>(block + 198) | 2);
    }
}

// 0x0600c510: the car `block` (r14) against each race object (0x060B0600.., 0x400 apart, count 0x060B02B0) whose
// course point (+240) is within 1 of the car's (0x060B00F0): 0x0600c368.
void f_0600c510(uint block) {
    const std::int32_t point = G<std::int8_t>(0x060b00f0);
    std::uint32_t count = std::uint32_t(std::int32_t(G<short>(0x060b02b0)));
    std::uint32_t object = 0x060b0600;
    do {
        std::int32_t d = G<std::int8_t>(object + 240) - point;
        if (d < 0) d = -d;
        if (d < 2) f_0600c368(block, object);
        object += 0x400;
    } while (--count != 0);
}

// 0x0600c550: push apart neighbours in the sorted list at 0x060B07A0 (count 0x060B02B0): for each entry and the
// next, neither the car `block` (r14) and the first not in state 3 (+0x102), course points (+240) within 2 and
// squared distance under 4 * 2^32: the first's +100..+108 gets the unit offset (0x0600c118) times (2.0 - distance)
// / 2.
void f_0600c550(uint block) {
    SatStack frame;
    const Ptr<int> d = frame.alloc<int>(3);
    const Ptr<int> unit = frame.alloc<int>(3);
    std::uint32_t count = std::uint32_t(std::int32_t(G<short>(0x060b02b0)));
    std::uint32_t list = 0x060b07a0;
    do {
        const std::uint32_t a = G<uint>(list);
        list += 4;
        if (a == block) continue;
        if (G<short>(a + 0x102) == 3) continue;
        const std::uint32_t b = G<uint>(list);
        if (b == block) continue;
        std::int32_t gap = G<std::int8_t>(a + 240) - G<std::int8_t>(b + 240);
        if (gap < 0) gap = -gap;
        if (gap > 2) continue;
        const std::int32_t dx = std::int32_t(G<uint>(a + 24) - G<uint>(b + 24));
        const std::int32_t dy = std::int32_t(G<uint>(a + 28) - G<uint>(b + 28));
        const std::int32_t dz = std::int32_t(G<uint>(a + 32) - G<uint>(b + 32));
        d[0] = dx;
        d[1] = dy;
        d[2] = dz;
        const std::int64_t sum = sum_of_squares(dx, dy, dz);
        if (std::int32_t(sum >> 32) >= 4) continue;
        const std::int32_t distance = std::int32_t(f_0601b8cc(uint(sh2::mid(sum))));
        const std::int32_t push = std::int32_t(0x20000u - std::uint32_t(distance)) >> 1;
        f_0600c118(d, unit);
        G<uint>(a + 100) = G<uint>(a + 100) + std::uint32_t(rate::half(sh2::fixmul(unit[0], push)));
        G<uint>(a + 104) = G<uint>(a + 104) + std::uint32_t(rate::half(sh2::fixmul(unit[1], push)));
        G<uint>(a + 108) = G<uint>(a + 108) + std::uint32_t(rate::half(sh2::fixmul(unit[2], push)));
    } while (--count != 0);
}

// 0x0600c628: the two players' cars against each other: 0x0600c198 (car 0 in r14, car 1 in r12), then the push +0x64
// (three longwords) halved for car 0 and its negation for car 1.
// At tick 60 in 2 Player Battle (D0007 step 6) it runs at every step as it is: 0x0600c198 makes half the push a step
// (step 2's rule for car against car), and the store is halved and shared at every step. Car 0's +0x64 is a leaky store
// (what 0x06007954 has not taken under its threshold 0x0B73 is halved with the next push), so two other forms that keep
// its tick map were measured against 30 on four scripted contacts (rate_battle_contact.inp and three steering timings):
// 3/4 of the store plus half the step's push, and the exact map (sqrt(1/2) of the store plus (2 - sqrt(2)) of it). The
// plain halving followed the 30 Hz cars best: mean RMS lateral error over 26 ticks 0.25 / 0.25 / 0.29 units (plain /
// 3/4 / exact), and car 0's rebound within 0.07 units of 30's on three of the four (the 3/4 form rebounds 0.4 units more
// on three).
void f_0600c628() {
    constexpr std::uint32_t car0 = 0x060b0000, car1 = 0x060b0600;
    f_0600c198(car0, car1);
    for (std::uint32_t i = 0; i < 12; i += 4) {
        const std::int32_t half = G<int>(car0 + 0x64 + i) >> 1;
        G<int>(car0 + 0x64 + i) = half;
        G<int>(car1 + 0x64 + i) = -half;
    }
}

// 0x0600c664: grid start: place the objects 0x060B0600.. (0x0600c78a) behind (spacing 0x0600D064) and ahead of the player's grid slot 0x060B00B6 (1 on course 12) from the slot lists 0x0600D0C4 by course offset 0x060AA882 and 0x060AA808 / 0x060AA80C; counts to 0x060B02B0 / 0x060B02B2, course line to 0x060B02B8; 0x0600c93a.
void f_0600c664() {
    G<short>(0x060b02b0) = 0;
    G<short>(0x060b07e0) = 0;
    const int course = G<short>(0x060aa882);
    const int alt = G<std::int8_t>(0x060aa80c) == 3 ? 1 : 0;
    const uint spacings = 0x0600d064 + uint((G<std::int8_t>(0x060aa808) + alt * 3) << 4);
    const int spacing = G<int>(spacings + uint(course));
    G<uint>(0x060b02b8) = G<uint>(0x0600cdb8 + uint(course)).get();
    int grid = G<std::int8_t>(0x060b00b6);
    if (course == 12) {
        grid = 1;
        G<short>(0x060b00b6) = 1;
    }
    uint object = 0x060b0600;
    int along = 0;
    int slot = grid - 1;
    const uint lists = G<uint>(0x0600d0c4 + uint((G<std::int8_t>(0x060aa808) * 2 + alt) << 2));
    uint entry = G<uint>(lists + uint(course) * 2);
    while (G<short>(entry) >= 0 && slot > 0) {
        along += spacing;
        const int index = short(uint(along) >> 16) + G<short>(entry + 2);
        object = f_0600c78a(object, slot, entry, index);
        --slot;
        entry += 4;
    }
    G<short>(0x060b02b2) = short(slot + 1);
    along = 0;
    slot = grid + 1;
    entry = G<uint>(lists + 4 + uint(course) * 2);
    while (G<short>(entry) >= 0 && !(slot > 15)) {
        const uint placed = object;
        along -= spacing;
        const int index = short(uint(along) >> 16) + G<short>(entry + 2);
        object = f_0600c78a(object, slot, entry, index);
        if (grid == 1 && slot == 2) G<std::int8_t>(placed + 92) = G<std::int8_t>(0x060b005c) == 0 ? 1 : 0;
        ++slot;
        entry += 4;
    }
    f_0600c93a();
}

// 0x0600c78a: place the object `block` (r14 / gbr) in grid slot `slot` (r11; model byte 0x0600CDC8, 0 = 1 unless 0x060B005C) on the course line at `index` (r13; below 0 wraps by 300 and counts a lap back on +202), 0.3 up, state 3, its eight boost words from the slot entry `entry` (r12), callback 0x0600c958, speed sets 0x0600D1B0; count 0x060B02B0; returns the next object (r14 + 0x400).
uint f_0600c78a(uint block, int slot, uint entry, int index) {
    std::int8_t model = G<std::int8_t>(0x0600cdc8 + uint(slot));
    if (model == 0) model = G<std::int8_t>(0x060b005c) == 0 ? 1 : 0;
    G<std::int8_t>(block + 92) = model;
    const uint path = G<uint>(0x0600cdb8 + uint(std::int32_t(G<short>(0x060aa882))));
    int at = index;
    if (at < 0) {
        at += 300;
        G<short>(block + 202) = short(G<short>(block + 202) - 1);
    }
    G<short>(block + 266) = short(at);
    const uint p = path + uint(at) * 16;
    const int x = G<int>(p), y = G<int>(p + 4), z = G<int>(p + 8);
    G<int>(block + 24) = x;
    G<int>(block + 28) = y + 0x4ccc;
    G<int>(block + 32) = z;
    G<short>(block + 260) = 3;
    G<short>(block + 258) = 3;
    const uint boost = uint(std::int32_t(G<short>(entry))) << 16;
    for (uint i = 0; i < 8; ++i) G<uint>(block + 0x170 + 4 * i) = boost;
    G<uint>(block) = 0x0600c958;
    G<uint>(block + 400) = 0x0600d1b0;
    G<short>(0x060b02b0) = short(G<short>(0x060b02b0) + 1);
    return block + 0x400;
}

// 0x0600c824: place the objects 0x060B0600.. from the list 0x0600CDDC by course offset 0x060AA882 (a header pointer, +0x18 mirrored, and X, Y, Z each): mirror flag 0x060AA82D (kept in mode 0x060AA810 == 2, else set by pad 1 holding 0x0210 with bit 2 of 0x06040062), model byte +92 (10 mirrored; also written to the object after the last), boost words, callback 0x0600c958 (bit 0 kept), speed sets 0x0600D1C0 + 4 x course, rivals 0x060B0000; 0x0600c93a.
void f_0600c824() {
    G<short>(0x060b07e0) = 0;
    std::int8_t mirror;
    if (G<std::int8_t>(0x060aa810) == 2) {
        mirror = G<std::int8_t>(0x060aa82d);
    } else {
        mirror = 0;
        if ((G<std::uint8_t>(0x06040062) & 4) != 0 && G<short>(0x060aa990) == 0x0210) mirror = 1;
    }
    G<std::int8_t>(0x060aa82d) = mirror;
    const int course = G<short>(0x060aa882);
    G<uint>(0x060b02b8) = G<uint>(0x0600cdb8 + uint(course)).get();
    uint object = 0x060b0600;
    uint list = G<uint>(0x0600cddc + uint(course));
    for (;;) {
        const std::int8_t model = mirror != 0 ? 10 : (G<std::int8_t>(0x060b005c) == 0 ? 1 : 0);
        G<std::int8_t>(object + 92) = model;
        uint header = G<uint>(list);
        list += 4;
        if (!(std::int32_t(header) > 0)) break;
        if (mirror != 0) header += 0x18;
        const uint boost = uint(std::int32_t(G<short>(header + uint(std::int32_t(G<std::int8_t>(0x060aa808))) * 2))) << 16;
        for (uint i = 0; i < 8; ++i) G<uint>(object + 0x170 + 4 * i) = boost;
        G<short>(object + 266) = 0;
        const int x = G<int>(list), y = G<int>(list + 4), z = G<int>(list + 8);
        list += 12;
        G<int>(object + 24) = x;
        G<int>(object + 28) = y;
        G<int>(object + 32) = z;
        G<short>(object + 260) = 0;
        G<short>(object + 258) = 0;
        G<short>(object + 202) = -1;
        G<uint>(object) = 0x0600c958u | (G<uint>(object) & 1);
        G<uint>(object + 400) = 0x0600d1c0u + uint(course) * 4;
        G<uint>(object + 340) = 0x060b0000;
        G<uint>(object + 344) = 0x060b0000;
        object += 0x400;
    }
    f_0600c93a();
}

// 0x0600c93a: the player's race position word 0x060B02B6 = its course point +240 + 128 x its lap +202 (r14 / gbr left at 0x060B0000).
void f_0600c93a() {
    const int laps = int(uint(std::int32_t(G<short>(0x060b0000 + 202))) << 8) >> 1;
    G<short>(0x060b02b6) = short(G<std::int8_t>(0x060b0000 + 240) + laps);
}

// 0x0600c958: the first frame of an object (callback; `object` r14 / gbr): course line +0x160, direction +0x11C, angles from the ground (0x060083b4, 0x0600adcc), state cleared, lateral offset +280 from the view (0x0600c04c), 0x0600a3f0, mass +124, inertia +128..+136 (0x0600CAB8, +12 for mode 2 of 0x060AA87E), ground (0x06008360), +144 = 0x060A1490; then callback 0x06009e8c (bit 0 kept), run at once.
void f_0600c958(uint out, uint object) {
    const uint block = object;
    {
        SatStack stack;
        const uint f = stack.alloc<int>(0x5c / 4).addr;
        const uint path = G<uint>(0x0600cdb8 + uint(std::int32_t(G<short>(0x060aa882))));
        G<uint>(block + 0x160) = path;
        G<short>(block + 256) = 0;
        const uint seg = path + uint(std::int32_t(G<short>(block + 266))) * 16;
        const int x = G<int>(seg), y = G<int>(seg + 4), z = G<int>(seg + 8);
        G<int>(f + 32) = neg32(x);
        G<int>(f + 40) = neg32(z);
        G<int>(f) = G<int>(seg + 16) - x;
        G<int>(f + 4) = G<int>(seg + 20) - y;
        G<int>(f + 8) = G<int>(seg + 24) - z;
        const Sh2Vec u = unit_dc(f);
        G<int>(block + 0x11c) = u.x;
        G<int>(block + 0x120) = u.y;
        G<int>(block + 0x124) = u.z;
        f_060083b4(block, block + 24, f + 12);
        f_0600adcc(P<int>(f + 12), P<int>(block + 0x11c), P<int>(block + 12));
        G<int>(block + 48) = 0;
        for (uint o = 100; o <= 120; o += 4) G<int>(block + o) = 0;
        G<int>(block + 312) = 0;
        G<int>(block + 316) = 0;
        G<int>(f + 4) = 0;
        G<int>(f + 36) = 0;
        const Ptr<int> m = P<int>(f + 44);
        f_06017d24(m);
        f_0600bd0c(m, P<int>(f));
        f_06017dd0(m, P<int>(f + 32));
        G<int>(block + 280) = f_0600c04c(m, P<int>(block + 24)).x;
        f_0600a3f0(block, m.addr);
        G<int>(block + 52) = 0;
        G<int>(block + 56) = 0;
        G<int>(block + 300) = 0;
        G<int>(block + 304) = 0;
        G<int>(block + 308) = 0;
        G<int>(block + 36) = 0;
        G<int>(block + 40) = 0;
        G<int>(block + 44) = 0;
        G<int>(block + 76) = 0;
        G<int>(block + 80) = 0;
        G<int>(block + 84) = 0;
        G<int>(block + 88) = 0;
        G<int>(block + 60) = 0x33333;
        G<int>(block + 64) = 0x33333;
        G<int>(block + 68) = 0x33333;
        G<int>(block + 72) = 0x33333;
        G<int>(block + 124) = 0x03e80000;
        const uint inertia = 0x0600cab8u + (G<short>(0x060aa87e) == 2 ? 12u : 0u);
        G<uint>(block + 128) = G<uint>(inertia).get();
        G<uint>(block + 132) = G<uint>(inertia + 4).get();
        G<uint>(block + 136) = G<uint>(inertia + 8).get();
        f_06008360(block, block + 24);
        G<uint>(block + 144) = G<uint>(0x060a1490).get();
        G<uint>(block) = 0x06009e8cu | (G<uint>(block) & 1);
    }
    f_06009e8c(out, block);
}

// 0x0600cad0: the race order and the race objects' interactions of the car 0x060B0000 (r14 / gbr). With +245 == 8
// the eight objects' callbacks (+0, +4) are cleared. Otherwise the frame counter 0x060B07E0 goes up and by the mode
// 0x060AA860 (16-bit offsets at 0x0600CAEC): mode 0 the car's place +182 (objects ahead of its progress 0x0600cccc,
// ties by 0x0600ccf8; more than 2 places of change stops the SH-2, trapa #9), from the second frame each object's
// +260 (its point's index in 0x060AA154 through the bytes at 0x0600CC30, else 3) and draw callback, then
// 0x0600cd20, 0x0600c550 and 0x0600c510; mode 2 (from the second frame) the car's place against the one object and
// its draw callback, +340 / +344 of the car (the object from the second frame) set to the car, then 0x0600c198.
void f_0600cad0() {
    constexpr std::uint32_t block = 0x060b0000;
    if (G<std::int8_t>(block + 245) == 8) {
        std::uint32_t object = 0x060b0600;
        for (int i = 0; i < 8; ++i, object += 0x400) {
            G<uint>(object) = 0;
            G<uint>(object + 4) = 0;
        }
        return;
    }
    const std::uint32_t at =
        0x0600caec + std::uint32_t(std::int32_t(G<short>(0x0600caec + std::uint32_t(std::int32_t(G<short>(0x060aa860))))));
    // At tick 60 (D0007) the frame counter, the places, +260, the draw callbacks and the order list are the even
    // sub-step's (whole 30 Hz frames); the pushes run at every step. The car's progress 0x0600cccc runs at every step
    // too: it adds the change of the course point +240 since +183, and 0x06007eac moves +183 on at every step, so an
    // odd step's change counted on the even step only was lost (the player's progress fell to about half the course
    // points and the place stayed last; owner, 2026-12-07).
    const bool whole = rate::full();
    if (whole) G<uint>(0x060b07e0) = G<uint>(0x060b07e0) + 1;
    switch (at) {
    case 0x0600cb1c: {
        if (!whole) {
            f_0600cccc(block);
            f_0600c550(block);
            f_0600c510(block);
            break;
        }
        const std::int32_t progress = f_0600cccc(block);
        std::uint32_t count = std::uint32_t(std::int32_t(G<short>(0x060b02b0)));
        std::int32_t place = G<short>(0x060b02b2);
        std::uint32_t object = 0x060b0600;
        do {
            const std::int32_t position = race_position(object);
            if (!(progress > position)) {
                if (position > progress) ++place;
                else if (f_0600ccf8(block, object) != block) ++place;
            }
            object += 0x400;
        } while (--count != 0);
        std::int32_t change = G<std::int8_t>(block + 182) - place;
        if (change < 0) change = neg32(change);
        if (change > 2) sat::fatal("0x0600cad0: the car's place changed by more than 2 (trapa #9)");
        G<byte>(block + 182) = byte(place);
        if (std::int32_t(G<uint>(0x060b07e0).get()) >= 2) {
            count = std::uint32_t(std::int32_t(G<short>(0x060b02b0)));
            object = 0x060b0600;
            do {
                const std::int32_t i = find_point(0x060aa154, 0x060aa01c, G<std::int8_t>(object + 240));
                G<short>(object + 260) = short(i >= 0 ? std::int32_t(G<std::int8_t>(0x0600cc30 + std::uint32_t(i))) : 3);
                object += 0x400;
            } while (--count != 0);
            count = std::uint32_t(std::int32_t(G<short>(0x060b02b0)));
            object = 0x060b0600;
            do {
                set_draw_callback(object);
                object += 0x400;
            } while (--count != 0);
        }
        f_0600cd20(block);
        f_0600c550(block);
        f_0600c510(block);
        break;
    }
    case 0x0600cc40: {
        std::uint32_t target = block;  // gbr at the +340 / +344 stores
        if (!whole) {
            if (std::int32_t(G<uint>(0x060b07e0).get()) >= 2) f_0600cccc(block);  // (every step, as above)
            f_0600c198(block, 0x060b0600);
            break;
        }
        if (std::int32_t(G<uint>(0x060b07e0).get()) >= 2) {
            const std::int32_t progress = f_0600cccc(block);
            constexpr std::uint32_t object = 0x060b0600;
            const std::int32_t position = race_position(object);
            byte place;
            if (progress > position) place = 1;
            else if (position > progress) place = 2;
            else place = f_0600ccf8(block, object) == object ? 2 : 1;
            G<byte>(block + 182) = place;
            set_draw_callback(object);
            target = object;
        }
        G<uint>(target + 340) = 0x060b0000u;
        G<uint>(target + 344) = 0x060b0000u;
        f_0600c198(block, 0x060b0600);
        break;
    }
    default: unported(at);
    }
}

// 0x0600cccc: the progress counter 0x060B02B6 of the car `block` (gbr): plus the change of its course point (+240)
// since +183, or minus / plus 1 across the course's wrap (a change of more than 64). Returns the new value (r8, not
// cut to 16 bits).
int f_0600cccc(uint block) {
    constexpr std::uint32_t counter = 0x060b02b6;
    const std::int32_t change = G<std::int8_t>(block + 240) - G<std::int8_t>(block + 183);
    std::int32_t step = change;
    std::int32_t size = change, wrap = -1;
    if (change < 0) {
        size = -change;
        wrap = 1;
    }
    if (size > 64) step = wrap;
    const std::int32_t progress = std::int32_t(std::uint32_t(std::int32_t(G<short>(counter))) + std::uint32_t(step));
    G<short>(counter) = short(progress);
    return progress;
}

// 0x0600ccf8: which of the car `block` (r14, gbr) and `other` (r13) is ahead: the high half of the dot product of
// their X / Z offset with the car's direction (+184, and 0x060B00BC). Returns `block` when not negative, else `other`.
uint f_0600ccf8(uint block, uint other) {
    const std::int32_t dx = std::int32_t(G<uint>(block + 24) - G<uint>(other + 24));
    const std::int32_t dz = std::int32_t(G<uint>(block + 32) - G<uint>(other + 32));
    const std::uint64_t sum = std::uint64_t(std::int64_t(G<int>(block + 184)) * dx) +
                              std::uint64_t(std::int64_t(G<int>(0x060b00bc)) * dz);
    return std::int32_t(sum >> 32) >= 0 ? block : other;
}

// 0x0600cd20: the race order list at 0x060B07A0: the car `block` (r14) and the race objects (0x060B0600.., count
// 0x060B02B0), sorted by course point (+240) from the highest (exchange sort), the first two repeated after the last;
// each object gets the entries before and after it at +340 / +344. The car's neighbours are left in r12 / r13 (not
// used by the caller).
void f_0600cd20(uint block) {
    constexpr std::uint32_t list = 0x060b07a0;
    const std::uint32_t n = std::uint32_t(std::int32_t(G<short>(0x060b02b0)));
    G<uint>(list) = block;
    {
        std::uint32_t p = list, object = 0x060b0600, k = n;
        do {
            p += 4;
            G<uint>(p) = object;
            object += 0x400;
        } while (--k != 0);
    }
    const std::uint32_t last = n << 2;
    const std::uint32_t outer_last = last - 4;
    std::uint32_t i = 0;
    for (;;) {
        std::uint32_t j = i + 4;
        for (;;) {
            const std::uint32_t a = G<uint>(list + i), b = G<uint>(list + j);
            if (G<std::int8_t>(b + 240) > G<std::int8_t>(a + 240)) {
                G<uint>(list + i) = b;
                G<uint>(list + j) = a;
            }
            if (j == last) break;
            j += 4;
        }
        if (i == outer_last) break;
        i += 4;
    }
    const std::uint32_t first = G<uint>(list), second = G<uint>(list + 4);
    G<uint>(list + last + 4) = first;
    G<uint>(list + last + 8) = second;
    std::uint32_t p = list, k = n + 1;
    do {
        const std::uint32_t object = G<uint>(p + 4);
        if (object != block) {
            G<uint>(object + 340) = G<uint>(p).get();
            G<uint>(object + 344) = G<uint>(p + 8).get();
        }
        p += 4;
    } while (--k != 0);
}

}  // namespace stratos::game
