// Ported functions at 0x0601D000-0x0601DFFF: SH-2 DMA and copy helpers, the dust pools, the on-screen test of a
// sphere, the frame's polygon statistics and the course event.
#include "game/fixed.h"
#include "game/functions.h"
#include "game/hw.h"
#include "game/rate.h"
#include "game/wide.h"

namespace stratos::game {

// 0x0601d074: reset the master's and the slave's sprite pools (0x060D0140 / 0x060D0160) with `value` (r4).
void f_0601d074(uint value) {
    f_0601d094(value, 0x060d0140, 0x060d3000, 0x060d3100, 0x060d3200);
    f_0601d094(value, 0x060d0160, 0x060d3080, 0x060d3180, 0x060d3900);
}

// 0x0601d094: reset one sprite pool `pool` (r13): +8 `value` (r4), +12 / +16 the used and slot tables (`used`, r8;
// `slots`, r9), +20 the first of 28 64-byte entries (`entries`, r1): slot i points at entry i, all marked free;
// +4 the free count (28), +0 nothing queued.
void f_0601d094(uint value, uint pool, uint used, uint slots, uint entries) {
    G<undefined4>(pool + 8) = value;
    G<undefined4>(pool + 12) = used;
    G<undefined4>(pool + 16) = slots;
    G<undefined4>(pool + 20) = entries;
    for (std::uint32_t i = 0; i < 28; ++i) {
        G<undefined4>(slots + i * 4) = entries + i * 64;
        G<undefined4>(used + i * 4) = 0u;
    }
    G<undefined4>(pool + 4) = 28u;
    G<undefined4>(pool + 0) = 0u;
}

// 0x0601d0dc: switch both sprite pools' wheels (+8: a byte per wheel) to `value` (r4).
void f_0601d0dc(uint value) {
    G<undefined4>(0x060d0140 + 8) = value;
    G<undefined4>(0x060d0160 + 8) = value;
}

// 0x0601d0e6: the dust the car `object` (GBR) throws up, into this CPU's pool (0x060D0140 master, 0x060D0160 slave)
// when the pool is on (+8) and the car moves (+236 > 0, kept at +988): its velocity (+36, +44) turned into the car's
// frame (0x0601b9c4, +972; then x0.6, its size at +976); then for each wheel the pool lets throw (bytes +8..+11)
// with positive lift (+60..), while the pool has room (28), an entry of the kind its surface (the wheel's nibble of
// +180, kept at +984) throws (table at 0x0601D328: 0x0601d1ea or 0x0601d296), from the wheel's mount (table at
// 0x0601D340 by +92) in the car's world matrix built at `m` + 48.
void f_0601d0e6(Ptr<int> m, uint object) {
    if (!rate::full()) return;  // (tick 60: thrown on the even sub-step, so the entries and random draws are as at 30)
    const std::uint32_t pool = hw::on_slave() ? 0x060d0160 : 0x060d0140;
    if (G<uint>(pool + 8) == 0u) return;
    const std::int32_t speed = G<int>(object + 236);
    if (!(speed > 0)) return;
    G<int>(object + 988) = speed;
    const Ptr<int> world = m + 12;
    f_06017d24(world);
    f_06017fbc(world, -G<int>(object + 16));
    {
        SatStack frame;
        const Ptr<int> v = frame.alloc<int>(3);
        v[0] = G<int>(object + 36).get();
        v[1] = 0;
        v[2] = G<int>(object + 44).get();
        f_0601b9c4(world, v, P<int>(object + 0x3cc));
    }
    const std::int32_t side = sh2::mid(std::int64_t(G<int>(object + 972).get()) * 0x9999);
    G<int>(object + 972) = side;
    G<int>(object + 976) = side > 0 ? side : -side;
    const std::uint32_t mounts = G<uint>(0x0601d340 + std::uint32_t(G<byte>(object + 92)) * 4);
    f_06017d24(world);
    f_06017dd0(world, P<int>(object + 24));
    f_06017fbc(world, G<int>(object + 16));
    f_06017f70(world, G<int>(object + 12));
    f_0601800c(world, G<int>(object + 20));
    std::uint32_t surfaces = G<ushort>(object + 180);
    for (int i = 0; i < 4; ++i, surfaces >>= 4) {
        if (G<byte>(pool + 8 + std::uint32_t(i)) == 0) continue;
        const std::uint32_t surface = surfaces & 0xf;
        G<int>(object + 984) = int(surface);
        std::int32_t lift = G<int>(object + 60 + std::uint32_t(i) * 4);
        if (!(lift > 0)) continue;
        lift >>= 4;
        const std::int32_t half = lift >> 1;
        G<int>(object + 992) = (i & 1) ? half : -half;
        if (!(28 > G<int>(pool))) continue;
        const short kind = G<short>(0x0601d328 + surface * 2);
        if (kind == 0) continue;
        const std::uint32_t free = G<uint>(pool + 4) - 1;
        G<uint>(pool + 4) = free;
        const std::uint32_t entry = G<uint>(G<uint>(pool + 16) + free * 4);
        const std::uint32_t count = G<uint>(pool);
        G<uint>(G<uint>(pool + 12) + count * 4) = entry;
        G<uint>(pool) = count + 1;
        switch (0x0601d1d6 + std::uint32_t(std::int32_t(kind))) {
        case 0x0601d1ea: f_0601d1ea(world, entry, mounts, i, lift, object); break;
        case 0x0601d296: f_0601d296(world, entry, mounts, i, lift, object); break;
        default: sat::fatal("0x0601d0e6: dust kind outside its table");
        }
    }
}

// 0x0601d1ea: throw a spray entry (kind 0, `entry` r8) from wheel `wheel` (r11) of the mounts `mounts` (r9) lifted
// by `lift` (r12), steered (+48), in the car's world matrix `m` (r4): its position the mount's; its motion towards
// the point (0x0601b97c into +960) the car's side speed (+972 + +992) and lift x speed (+988) away: X and Z the
// difference, Y half the height difference; its size the height difference x (1..4, 0x0601d6cc); sprite
// 0x060F9210.
void f_0601d1ea(Ptr<int> m, uint entry, uint mounts, int wheel, int lift, uint object) {
    const Ptr<int> at = m + 12;
    f_06017d4e(m, m);
    const std::uint32_t mount = mounts + std::uint32_t(wheel) * 12;
    f_06017dbc(at, G<int>(mount), G<int>(mount + 4) + lift, G<int>(mount + 8));
    f_06017fbc(at, G<int>(object + 48));
    G<int>(entry + 4) = at[3].get();
    G<int>(entry + 8) = at[7].get();
    G<int>(entry + 12) = at[11].get();
    {
        SatStack frame;
        const Ptr<int> v = frame.alloc<int>(3);
        v[0] = G<int>(object + 972) + G<int>(object + 992);
        v[1] = sh2::mid(std::int64_t(lift) * G<int>(object + 988));
        v[2] = 0;
        f_0601b97c(at, v, P<int>(object + 0x3c0));
    }
    std::int32_t rise = G<int>(object + 964) - G<int>(entry + 8);
    if (!(rise > 0)) rise = -rise;
    G<byte>(entry + 1) = 0;
    G<byte>(entry + 2) = byte(G<int>(object + 984));
    G<int>(entry + 16) = G<int>(object + 960) - G<int>(entry + 4);
    G<int>(entry + 20) = rise >> 1;
    G<int>(entry + 24) = G<int>(object + 968) - G<int>(entry + 12);
    G<int>(entry + 32) = 0;
    G<int>(entry + 28) = std::int32_t(std::uint32_t(rise) * std::uint32_t((f_0601d6cc() & 3) + 1));
    G<uint>(entry + 36) = 0x060f9210u;
}

// 0x0601d296: throw a dust cloud entry (kind 1, life 15) as 0x0601d1ea, not steered: aimed straight up by the
// car's speed / 10 + its side speed size (+976); rising at 0.3 of half the height difference.
void f_0601d296(Ptr<int> m, uint entry, uint mounts, int wheel, int lift, uint object) {
    const Ptr<int> at = m + 12;
    f_06017d4e(m, m);
    const std::uint32_t mount = mounts + std::uint32_t(wheel) * 12;
    f_06017dbc(at, G<int>(mount), G<int>(mount + 4) + lift, G<int>(mount + 8));
    G<int>(entry + 4) = at[3].get();
    G<int>(entry + 8) = at[7].get();
    G<int>(entry + 12) = at[11].get();
    {
        SatStack frame;
        const Ptr<int> v = frame.alloc<int>(3);
        v[0] = 0;
        v[2] = 0;
        v[1] = sh2::mul_high(G<int>(object + 988), 0x19999999) + G<int>(object + 976);
        f_0601b97c(at, v, P<int>(object + 0x3c0));
    }
    std::int32_t rise = G<int>(object + 964) - G<int>(entry + 8);
    if (!(rise > 0)) rise = -rise;
    rise >>= 1;
    G<byte>(entry + 1) = 1;
    G<byte>(entry + 2) = byte(G<int>(object + 984));
    G<byte>(entry + 3) = 15;
    G<int>(entry + 16) = 0;
    G<int>(entry + 24) = 0;
    G<int>(entry + 20) = sh2::mul_high(rise, 0x4ccccccd);
    G<int>(entry + 28) = std::int32_t(std::uint32_t(rise) * std::uint32_t((f_0601d6cc() & 3) + 1));
    G<uint>(entry + 36) = 0x060f91d8u;
}

// 0x0601d410: step and draw the dust of both pools: the slave's (job 0x0601d484), then the master's (0x060D0140,
// matrix 0x060D1000).
void f_0601d410() {
    f_06017b90(0x0601d484);
    f_0601d42a(P<int>(0x060d1000), 0x060d0140);
}

// 0x0601d42a: draw (0x0601d4fc) and step (0x0601d526) each live entry of the pool `pool` (GBR; +0 count, +4 free
// count, +12 the live entries, +16 the free ones), last first, with the view matrix `m`; an entry that dies is
// replaced by the last live one and goes back to the free list.
void f_0601d42a(Ptr<int> m, uint pool) {
    std::int32_t count = G<int>(pool);
    if (count == 0) return;
    std::uint32_t slot = G<std::uint32_t>(pool + 12) + std::uint32_t(count - 1) * 4;
    std::uint32_t last = slot;
    for (; count != 0; --count, slot -= 4) {
        const std::uint32_t entry = G<std::uint32_t>(slot);
        f_0601d4fc(m, entry);
        if (f_0601d526(entry)) continue;
        G<undefined4>(slot) = G<undefined4>(last).get();
        const std::uint32_t free = G<std::uint32_t>(pool + 4);
        G<undefined4>(G<std::uint32_t>(pool + 16) + free * 4) = entry;
        G<undefined4>(pool + 4) = free + 1;
        G<int>(pool) = G<int>(pool) - 1;
        last -= 4;
    }
}

// 0x0601d484 (slave job posted by 0x0601d410): the slave's dust pool (0x060D0160, matrix 0x060D1800).
void f_0601d484() {
    hw::AsSlave slave;
    f_0601d42a(P<int>(0x060d1800), 0x060d0160);
}

// 0x0601d4fc: draw the dust entry `entry` (r14): at its position (+4) when a sphere of radius 1.0 there is on
// screen, its sprite (+36) at its size (+28) (0x06019936).
void f_0601d4fc(Ptr<int> m, uint entry) {
    const Ptr<int> local = m + 12;
    f_06017d4e(m, m);
    f_06017dd0(local, P<int>(entry + 4));
    if (f_0601d8d4(local, 0x10000)) f_06019936(local, G<std::uint32_t>(entry + 36), G<int>(entry + 28));
    else wide::particle_culled(local.addr, entry, 0);  // (host-drawn in the strips)
}

// 0x0601d526: step the dust entry `entry` (r14); returns whether it lives on. Type 0 (+1): gravity on +20 (the
// growth of +28), +16 added to +4 and to +12, +32 to +8; it lives while +28 >= 0. Type 1: +20 falls by 0x51F
// (0x83 once it is not positive) and grows +28; while +28 >= 0 the life count (+3) falls and the entry lives while
// it is positive.
// At tick 60 (D0007) the per-tick changes of +20 and the life count run on the even sub-step, and each step adds half
// of the per-tick motion and growth (rate::half): over a pair the same as one 30 Hz step.
bool f_0601d526(uint entry) {
    const bool full = rate::full();
    if (G<byte>(entry + 1) == 0) {
        const int growth = full ? G<int>(entry + 20) - 0x51e : G<int>(entry + 20).get();
        G<int>(entry + 20) = growth;
        G<int>(entry + 4) = G<int>(entry + 4) + rate::half(G<int>(entry + 16));
        const int size = G<int>(entry + 28) + rate::half(growth);
        G<int>(entry + 28) = size;
        G<int>(entry + 12) = G<int>(entry + 12) + rate::half(G<int>(entry + 16));
        G<int>(entry + 8) = G<int>(entry + 8) + rate::half(G<int>(entry + 32));
        return size >= 0;
    }
    const int growth = full ? G<int>(entry + 20) - (G<int>(entry + 20) > 0 ? 0x51f : 0x83) : G<int>(entry + 20).get();
    G<int>(entry + 20) = growth;
    const int size = G<int>(entry + 28) + rate::half(growth);
    G<int>(entry + 28) = size;
    if (size < 0) return false;
    if (!full) return G<std::int8_t>(entry + 3) > 0;
    const std::int8_t life = std::int8_t(G<std::int8_t>(entry + 3) - 1);
    G<std::int8_t>(entry + 3) = life;
    return life > 0;
}

// 0x0601d5b8 (slave job): purge the slave's cache (CCR = 0x11; nothing written, as 0x0601d5c0).
void f_0601d5b8() {}

// 0x0601d5c0 (slave job): purge the slave's cache (its CCR; the port has no cache and the on-chip registers here
// are the master's, so nothing is written).
void f_0601d5c0() {}

// 0x0601d624: run the copy list at `list` (source, destination, longword count; ended by a source <= 0) with
// 0x0601d644.
void f_0601d624(Ptr<int> list) {
    for (;;) {
        const std::int32_t src = list[0];
        if (src <= 0) break;
        f_0601d644(undefined4(src), undefined4(list[1].get()), undefined4(list[2].get()));
        list += 3;
    }
}

// 0x0601d644: copy `param_3` longwords from `param_1` to `param_2` with SH-2 DMA channel 0 (auto request, both
// addresses incrementing), wait for the end, then purge and re-enable the cache (CCR = 0x11).
// The on-chip DMAC is not a device of the port: the transfer is done here, at the moment the channel starts.
undefined4 f_0601d644(undefined4 param_1, undefined4 param_2, undefined4 param_3) {
    G<undefined4>(0xffffff80) = param_1;  // SAR0
    G<undefined4>(0xffffff84) = param_2;  // DAR0
    G<undefined4>(0xffffff88) = param_3;  // TCR0
    G<undefined4>(0xffffff8c) = 0x5a01;   // CHCR0: longwords, auto request, enabled
    if (G<undefined4>(0xffffffb0).get() & 2) G<undefined4>(0xffffffb0) = 0;  // clear an address error
    G<undefined4>(0xffffffb0) = 1;  // DMAOR: DMA on
    for (std::uint32_t i = 0; i < param_3; ++i) G<std::uint32_t>(param_2 + 4 * i) = G<std::uint32_t>(param_1 + 4 * i);
    // What the channel leaves when done (the game reads DAR0 back as the end of the destination).
    G<undefined4>(0xffffff80) = param_1 + 4 * param_3;
    G<undefined4>(0xffffff84) = param_2 + 4 * param_3;
    G<undefined4>(0xffffff88) = 0;
    G<undefined4>(0xffffff8c) = G<undefined4>(0xffffff8c).get() | 2;  // TE: transfer end
    while ((G<undefined4>(0xffffff8c).get() & 2) == 0) {
    }
    G<undefined4>(0xffffff8c) = 0;
    G<undefined1>(0xfffffe92) = 0x11;
    return 0x11;
}

// 0x0601d674: copy `param_3` bytes from `param_1` to `param_2`; returns the last byte.
int f_0601d674(Ptr<char> param_1, Ptr<char> param_2, int param_3) {
    char c = 0;
    do {
        c = *param_1++;
        *param_2++ = c;
    } while (--param_3 != 0);
    return c;
}

// 0x0601d694: copy `param_3` longwords from `param_1` to `param_2`; returns the last one.
undefined4 f_0601d694(Ptr<undefined4> param_1, Ptr<undefined4> param_2, int param_3) {
    undefined4 v = 0;
    do {
        v = *param_1++;
        *param_2++ = v;
    } while (--param_3 != 0);
    return v;
}

// 0x0601d938: copy a block of 16-bit pattern names: `src` (r4) holds the width and the height (words), then the
// names; each is stored plus `add` (r6) at `dst` (r5), rows 0x80 bytes apart.
void f_0601d938(uint src, uint dst, uint add) {
    f_0601d93c(src + 4, dst, add, G<short>(src + 2), G<short>(src));
}

// 0x0601d93c: copy `rows` (r7) rows of `width` (r2) 16-bit pattern names from `src` (r4), each plus `add` (r6), to
// `dst` (r5), rows 0x80 bytes apart.
void f_0601d93c(uint src, uint dst, uint add, int rows, int width) {
    do {
        std::uint32_t p = dst;
        for (int n = width; n != 0; --n, src += 2, p += 2) G<ushort>(p) = ushort(G<ushort>(src) + add);
        dst += 0x80;
    } while (--rows != 0);
}

// 0x0601d964: as 0x0601d938 with 32-bit names, rows 0x100 bytes apart.
void f_0601d964(uint src, uint dst, uint add) {
    int width = G<short>(src), rows = G<short>(src + 2);
    src += 4;
    do {
        std::uint32_t p = dst;
        for (int n = width; n != 0; --n, src += 4, p += 4) G<uint>(p) = G<uint>(src) + add;
        dst += 0x100;
    } while (--rows != 0);
}

// 0x0601d986: fill a block of words at `dst` (rows 0x80 bytes apart) with `value`: `size` is the width (high half)
// and the height (low half).
undefined4 f_0601d986(undefined2 value, Ptr<undefined2> dst, undefined4 size) {
    const int width = short(size >> 16), height = short(size & 0xffff);
    std::uint32_t row = dst.addr;
    for (int y = height; y != 0; --y, row += 0x80)
        for (int x = 0; x != width; ++x) G<undefined2>(row + std::uint32_t(x) * 2) = value;
    return 0x80;
}

// 0x0601d9a6: fill a block of longwords at `dst` (r5) with `value` (r4): `size` (r6) holds the width (high half)
// and the rows (low half); rows 0x100 bytes apart.
void f_0601d9a6(uint value, uint dst, uint size) {
    const int width = std::int16_t(size >> 16);
    int rows = std::int16_t(size);
    do {
        std::uint32_t p = dst;
        for (int n = width; n != 0; --n, p += 4) G<uint>(p) = value;
        dst += 0x100;
    } while (--rows != 0);
}

// 0x0601d6c8: does nothing.
void f_0601d6c8() {}

// 0x0601d6bc: fill `count` longwords at `dst` with `value`.
void f_0601d6bc(uint value, uint dst, int count) {
    do {
        G<uint>(dst) = value;
        dst += 4;
    } while (--count != 0);
}

// 0x0601d6cc: the next random number: the seed at 0x060D0050 times 5 plus 0x3537.
int f_0601d6cc() {
    const std::uint32_t seed = G<uint>(0x060d0050) * 5 + 0x3537;
    G<uint>(0x060d0050) = seed;
    return int(seed);
}

// 0x0601d740: the BCD byte `bcd` (r4) as a number (r0).
int f_0601d740(uint bcd) { return int(((bcd & 0xf0) >> 4) * 10 + (bcd & 15)); }

// 0x0601d756: the frame's polygon statistics at 0x060D0034 from both projection blocks (master 0x060D1400, slave
// 0x060D1C00): +4 / +8 their +170 counts and +0 the sum, +6 / +10 their +134 counts and +2 the sum, +12 the sum of
// their +168 counts.
void f_0601d756() {
    G<undefined1>(0xfffffe92) = 0x11;
    constexpr std::uint32_t kStats = 0x060d0034, kMaster = 0x060d1400, kSlave = 0x060d1c00;
    const short m170 = G<short>(kMaster + 170), m134 = G<short>(kMaster + 134), m168 = G<short>(kMaster + 168);
    G<short>(kStats + 4) = m170;
    G<short>(kStats + 6) = m134;
    const short s170 = G<short>(kSlave + 170);
    G<short>(kStats + 8) = s170;
    G<short>(kStats + 0) = short(s170 + m170);
    const short s134 = G<short>(kSlave + 134);
    G<short>(kStats + 10) = s134;
    G<short>(kStats + 2) = short(s134 + m134);
    G<short>(kStats + 12) = short(G<short>(kSlave + 168) + m168);
}

// 0x0601d8d4: whether a sphere of radius `radius` (r5, 16.16) at the origin of the matrix `m` (r4) can be on
// screen (T): its depth (+44) inside (0, 250), and its projection (focal length at 0x060D148C over the depth, on the
// division unit) inside the screen's half extents at 0x060D1418 (X high word, Y low word) by half the radius.
bool f_0601d8d4(Ptr<int> m, int radius) {
    const std::int32_t z = m[11];
    if (z <= 0) return false;
    if (!(0x00fa0000 > z)) return false;
    const std::int64_t dividend = std::int64_t(G<short>(0x060d148c).get()) * (std::int64_t(1) << 32) + 1;
    const std::int32_t q = sh2::div64(dividend, z);
    const std::uint32_t half = G<std::uint32_t>(0x060d1418);
    const std::int32_t hw_ = std::int16_t(half >> 16), hh = std::int16_t(half);
    std::int32_t x = sh2::mul_high(q, m[3]);
    std::int32_t y = sh2::mul_high(q, m[7]);
    const std::int32_t r = sh2::mul_high(q, std::int32_t(std::uint32_t(radius) >> 1));
    x -= r;
    if (!(hw_ >= x)) return false;
    x += 2 * r;
    if (!(x >= -hw_)) return false;
    y -= r;
    if (!(hh >= y)) return false;
    y += 2 * r;
    return y >= -hh;
}

// 0x0601db80: blend `count` (r7) RGB555 colours from the words at `a` (r4) towards those at `b` (r5) by `weight`
// (r8, 0..0xFFFF of the way) into the words at `out` (r6).
void f_0601db80(uint a, uint b, uint out, int count, int weight) {
    do {
        G<ushort>(out) = ushort(f_0601db9a(uint(int(G<short>(a))), uint(int(G<short>(b))), weight));
        a += 2;
        b += 2;
        out += 2;
    } while (--count != 0);
}

// 0x0601db9a: the colour `a` (r4) moved towards `b` (r5) by `weight` (r8) per 5-bit channel: the channel
// difference shifted up 16 bits times the weight, high half, plus `a`'s channel, masked (bit 15 dropped).
uint f_0601db9a(uint a, uint b, int weight) {
    uint out = 0;
    for (const uint mask : {0x7c00u, 0x3e0u, 0x1fu}) {
        const uint ca = a & mask;
        const std::int32_t d = std::int32_t(((b & mask) - ca) << 16);
        out |= (uint(sh2::mul_high(weight, d)) + ca) & mask;
    }
    return out;
}

// 0x0601dbe4: run the scene hook at 0x060D0020 when one is set.
void f_0601dbe4() {
    const std::uint32_t hook = G<uint>(0x060d0020);
    if (hook != 0) call(hook);
}

// 0x0601dc14: reset the course event block at 0x060EFE00 (128 longwords) and the 32 16-byte entries at 0x060D2000
// (first longword); on course 0 with 0x060AA860 = 0 or 2, the event handler 0x0601dc6c with its data (+112:
// 0x0601E2F4 or 0x0601E308).
void f_0601dc14() {
    constexpr std::uint32_t kEvent = 0x060efe00;
    for (std::uint32_t i = 0; i < 0x80; ++i) G<undefined4>(kEvent + i * 4) = 0u;
    for (std::uint32_t i = 0; i < 32; ++i) G<undefined4>(0x060d2000 + i * 16) = 0u;
    G<undefined4>(kEvent) = 0u;
    if (G<short>(0x060aa87e) != 0) return;
    const short mode = G<short>(0x060aa860);
    if (mode == 0) {
        G<undefined4>(kEvent) = 0x0601dc6cu;
        G<undefined4>(kEvent + 112) = 0x0601e2f4u;
    } else if (mode == 2) {
        G<undefined4>(kEvent) = 0x0601dc6cu;
        G<undefined4>(kEvent + 112) = 0x0601e308u;
    }
}

// 0x0601dc6c: the course event's waiting handler (event `event`, r14 and GBR; view matrix `m`, r4): once car 0 is
// on the last lap (0x060B00CA = 0x060AA006 - 1) and at the event's segment (0x060B0060 = the first word of the data
// at +112), start it: +52 0, +8 counted up, +56..+68 0, +72 10.0, +76 0x79451, +36..+44 0, the running handler
// 0x0601dce8 at +0, +4 0, the path (+16 of the data) at +116 and its first point as the position (+24); the sound
// 29 (0x06016fbc) when the table at 0x06008C9C has it for the mode (0x060AA810 / 2); then run it.
void f_0601dc6c(Ptr<int> m, uint event) {
    if (G<short>(0x060b00ca) != short(G<short>(0x060aa006) - 1)) return;
    const std::uint32_t data = G<uint>(event + 112);
    if (G<short>(0x060b0060) != G<short>(data)) return;
    G<int>(event + 52) = 0x03e80000;
    G<short>(event + 8) = 0;
    for (std::uint32_t at = 56; at <= 68; at += 4) G<int>(event + at) = 0;
    G<int>(event + 72) = 0xa0000;
    G<int>(event + 76) = 0x79451;
    for (std::uint32_t at = 36; at <= 44; at += 4) G<int>(event + at) = 0;
    G<uint>(event) = 0x0601dce8u;
    G<uint>(event + 4) = 0u;
    const std::uint32_t path = G<uint>(data + 16);
    G<uint>(event + 116) = path;
    G<int>(event + 24) = G<int>(path).get();
    G<int>(event + 28) = G<int>(path + 4).get();
    G<int>(event + 32) = G<int>(path + 8).get();
    G<int>(event + 52) = 0;
    G<short>(event + 8) = short(G<short>(event + 8) + 1);
    if (G<byte>(0x06008c9c + (std::uint32_t(G<byte>(0x060aa810)) >> 1)) != 0) f_06016fbc(29);
    f_0601dce8(m, event);
}

// 0x0601dce8: the course event's running handler (event `event`, r14 and GBR): its distance from car 0 (+120);
// once its path position +52 reaches the data's end (+2 of the data at +112, whole points) the handler is cleared.
// Otherwise: the path step (0x0601dfcc), the body's velocity turned by its angles (the products are dead), the
// position moved by +36 / +44, +12 / +20 from +68 / +64, the rotor angles +56 += 0x14000 and +60 += 0x0601DFC8;
// the path position on by the data's step (+4) less a share that grows with the distance (+52); the ground under
// it (0x060083ec: kind +124, height above +128) and, over a floor less than 15.0 below, its shadow (angles +132 /
// +136 from the ground normal; models 0x060FD208, then 0x060FD150 turned by +56, when on screen); the body (model
// 0x060FCCD4 at the offset 0x0601DFAC, rotor 0x060FD150, tail rotor 0x060FD1AC at 0x0601DFB8 turned by +60) with
// the view position +140..+148; then the dust (0x0601e146 twice, 0x0601e1bc) and its sound (0x0601e228).
// The matrix is the master's (0x060D1000) or the slave's (0x060D1800) by BCR1, as `m` is.
void f_0601dce8(Ptr<int> m, uint event) {
    (void)m;
    const std::int32_t dx = std::int32_t(G<uint>(0x060b0018) - G<uint>(event + 24));
    const std::int32_t dz = std::int32_t(G<uint>(0x060b0020) - G<uint>(event + 32));
    const std::int64_t d2 = std::int64_t(dx) * dx + std::int64_t(dz) * dz;
    G<uint>(event + 120) = f_0601b8cc(uint(sh2::mid(d2)));
    const std::uint32_t data = G<uint>(event + 112);
    if (G<int>(event + 52) >= std::int32_t(std::uint32_t(std::int32_t(G<short>(data + 2))) << 16)) {
        G<uint>(event) = 0u;
        return;
    }
    f_0601dfcc(event);
    Ptr<int> r4 = P<int>(hw::on_slave() ? 0x060d1800u : 0x060d1000u);
    r4 = r4 + 12;
    f_06017d24(r4);
    f_06017fbc(r4, G<int>(event + 16));
    f_0601800c(r4, G<int>(event + 64));
    f_06017f70(r4, G<int>(event + 68));
    r4 = r4 - 12;  // the velocity turned by these angles (+76 times the matrix's Y column) is never stored
    G<int>(event + 24) = G<int>(event + 24) + G<int>(event + 36);
    G<int>(event + 32) = G<int>(event + 32) + G<int>(event + 44);
    G<int>(event + 12) = G<int>(event + 68).get();
    G<int>(event + 20) = G<int>(event + 64).get();
    // At tick 60 (D0007) the rotors and the path position take half their per-tick steps.
    G<int>(event + 56) = G<int>(event + 56) + rate::half(0x14000);
    G<int>(event + 60) = std::int32_t(G<uint>(event + 60) + uint(rate::half(0x0601dfc8)));
    const std::int32_t step = G<int>(data + 4);
    const std::int32_t slow = sh2::fixmul(sh2::mul_high(G<int>(event + 120), 0x002ecfb9), step);
    G<int>(event + 52) = G<int>(event + 52) + rate::half(step - slow);
    const GroundAt ground = f_060083ec(event);
    const std::int32_t dy = ground.dy;
    const std::uint32_t poly = ground.poly;
    G<int>(event + 124) = ground.kind;
    G<int>(event + 128) = dy;
    if (G<int>(event + 124) != 0 && !(dy > 0xf0000)) {
        G<int>(event + 132) = f_0601b7c0(G<int>(poly + 36), G<int>(poly + 40)) + 0x4000;
        G<int>(event + 136) = f_0601b7c0(G<int>(poly + 44), G<int>(poly + 40)) + 0x4000;
        f_06017d4e(r4, r4);
        r4 = r4 + 12;
        f_06017dbc(r4, G<int>(event + 24), G<int>(event + 28) + (0x7ae - G<int>(event + 128)), G<int>(event + 32));
        if (f_0601d8d4(r4, 0x40000)) {
            f_06017fbc(r4, -G<int>(event + 16));
            f_06018012(r4, G<int>(event + 132));
            f_06017f76(r4, G<int>(event + 136));
            const std::int32_t s = 0xcccc + sh2::mul_high(G<int>(event + 128), 0x028f5c28);
            f_06017ebc(r4, s, 0x10000, s);
            f_06018908(r4, 0x060fd208);
            f_06017fbc(r4, G<int>(event + 56));
            f_06018908(r4, 0x060fd150);
        } else {
            wide::chopper_culled(r4.addr, event, 0);  // (host-drawn in the strips)
        }
        r4 = r4 - 12;
    }
    f_06017d4e(r4, r4);
    r4 = r4 + 12;
    f_06017dd0(r4, P<int>(event + 24));
    G<int>(event + 140) = r4[3].get();
    G<int>(event + 144) = r4[7].get();
    G<int>(event + 148) = r4[11].get();
    if (f_0601d8d4(r4, 0x40000)) {
        f_06017fbc(r4, G<int>(event + 16));
        f_0601800c(r4, G<int>(event + 20));
        f_06017f70(r4, G<int>(event + 12));
        f_06017d4e(r4, r4);
        r4 = r4 + 12;
        f_06017dd0(r4, P<int>(0x0601dfac));
        f_06018908(r4, 0x060fccd4);
        r4 = r4 - 12;
        f_06017d4e(r4, r4);
        r4 = r4 + 12;
        f_06017fbc(r4, G<int>(event + 56));
        f_06018908(r4, 0x060fd150);
        r4 = r4 - 12;
        f_06017dd0(r4, P<int>(0x0601dfb8));
        f_06017f70(r4, G<int>(event + 60));
        f_06018908(r4, 0x060fd1ac);
    } else {
        wide::chopper_culled(r4.addr, event, 1);  // (host-drawn in the strips)
    }
    if (rate::full()) {  // (tick 60: the puffs and their random draws as at 30; D0007)
        f_0601e146(event);
        f_0601e146(event);
    }
    f_0601e1bc();
    f_0601e228(event);
}

// 0x0601dfcc: the course event's path step (event r14 / gbr): the four path points (16 bytes: X, Y, Z, heading)
// around the whole part of the position +52 (the one before clamped to the first) from the path at +116; their
// headings less a quarter turn to +96..+108; the cubic Lagrange weights of the fraction t (-t(t-1)(t-2)/6,
// (t+1)(t-1)(t-2)/2, -t(t+1)(t-2)/2, t(t+1)(t-1)/6) to +80..+92; the velocity to the weighted X / Z less the
// position (+36, +40 = 0, +44); the heading +16 and Y +28 (plus 2.5) weighted; the pitch +68 and roll +64 from the
// velocity times 0x2CAE0000 / +72 on the division unit. The velocity turned into the scratch matrix 0x060D1030 is
// not used.
void f_0601dfcc(uint event) {
    const std::uint32_t path = G<uint>(event + 116);
    const std::int32_t whole = G<short>(event + 52);
    const std::uint32_t p1 = path + std::uint32_t(whole) * 16;
    std::int32_t before = whole * 16 - 16;
    if (before < 0) before = 0;
    const std::uint32_t pts[4] = {path + std::uint32_t(before), p1, p1 + 16, p1 + 32};
    for (std::uint32_t i = 0; i < 4; ++i) G<int>(event + 96 + i * 4) = G<int>(pts[i] + 12) - 0x1921f;
    const std::int32_t t = std::int32_t(G<uint>(event + 52) & 0xffff);
    const std::int32_t a = t - 0x10000, b = t - 0x20000, c = t + 0x10000;
    constexpr std::int32_t kSixth = 0x2aaaaaaa;
    const std::int32_t ab = sh2::fixmul(a, b);
    const std::uint32_t w = event + 80;
    G<int>(w) = sh2::mul_high(sh2::fixmul(-t, ab), kSixth);
    G<int>(w + 4) = sh2::fixmul(c, ab) >> 1;
    const std::int32_t ct = sh2::fixmul(c, t);
    G<int>(w + 8) = sh2::fixmul(-b, ct) >> 1;
    G<int>(w + 12) = sh2::mul_high(sh2::fixmul(a, ct), kSixth);
    auto weighted = [&](std::uint32_t at) {
        std::int64_t sum = 0;
        for (std::uint32_t i = 0; i < 4; ++i) sum += std::int64_t(G<int>(w + i * 4)) * G<int>(pts[i] + at);
        return sh2::mid(sum);
    };
    const std::int32_t vx = weighted(0) - G<int>(event + 24);
    const std::int32_t vz = weighted(8) - G<int>(event + 32);
    G<int>(event + 36) = vx;
    G<int>(event + 40) = 0;
    G<int>(event + 44) = vz;
    const Ptr<int> scratch = P<int>(hw::on_slave() ? 0x060d1830u : 0x060d1030u);
    f_06017d24(scratch);
    f_06017fbc(scratch, -G<int>(event + 16));
    {
        SatStack frame;
        f_0601b9c4(scratch, P<int>(event + 36), frame.alloc<int>(3));
    }
    const std::int32_t q = sh2::div64(0x2cae0000, G<int>(event + 72));
    G<int>(event + 28) = weighted(4) + 0x28000;
    std::int64_t heading = 0;
    for (std::uint32_t i = 0; i < 4; ++i) heading += std::int64_t(G<int>(w + i * 4)) * G<int>(event + 96 + i * 4);
    G<int>(event + 16) = sh2::mid(heading);
    // (at tick 60 the tilt from the velocity per tick: the step's doubled; D0007)
    G<int>(event + 68) = sh2::fixmul(-rate::twice(vz), q);
    G<int>(event + 64) = sh2::fixmul(rate::twice(vx), q);
}

}  // namespace stratos::game
