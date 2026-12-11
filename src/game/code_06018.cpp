// Ported functions at 0x06018000-0x06018FFF: the Z rotation and sine lookup of the matrix code, and the polygon
// renderer's front half: the two projection blocks (master 0x060D1400, slave 0x060D1C00), the model lists split
// between the CPUs, the model entries, the polygon set-up (cull, VDP1 command, depth, depth buckets).
//
// The renderer's routines share their state in SH-2 registers. Here they share a block of 16 longwords on the
// port's stack, `r`, indexed by register number: r[4] the depth, r[7] the VDP1 command, r[8] the polygon stream,
// r[10]..r[13] the polygon's vertices (16-byte entries of the vertex buffer), r[14] the projection block (also GBR).
// A routine that leaves through its caller's return (lds.l @r15+,pr) returns false here and the caller returns.
//
// Projection block: +0 near plane, +4 far plane, +8 the XY limit of the clip transform, +12 scale, +24/+26 half
// screen extents, +28 vertex buffer, +32 depth buckets, +36 bucket counts, +40 texture table, +44 matrix, +48 model,
// +64 normal, +80 light vector, +128 attributes, +130 colour, +134 polygons queued, +136 next command (units of 8
// bytes at 0x060C0000) and +138 the last, +140 focal length, +142 polygons left, +144 next gouraud entry, +146 the
// command's control word, +148 matrix loader, +155 command units used, +156 saved depth, +160/+162 screen offset,
// +168 vertices and +170 polygons drawn, +0x200 the scaled matrix.
//
// Where the 3D data lives (for a later enhanced renderer; keep it recoverable): the model's matrix is at +44 and its
// scaled copy at +0x200. The projection to screen points is the vertex transform in code_06019.cpp (0x060194fc /
// 0x06019590 / 0x06019634, helper `transform`), into the vertex buffer (+28, 16 bytes a vertex: +0 screen X/Y, +4
// camera depth with the flag bits 0-2, +8/+12 camera X/Y, the latter only from 0x06019634). Culling: the near plane
// (vertex flag bit 1) in those transforms and the near-plane handlers (0x06018c5c / 0x06018c88, cut points
// 0x0601947c); the back-face test 0x06018d84; the screen test (flag bit 2) and the 2D clipper 0x06019a08 /
// 0x06019a9c (code_06019.cpp, code_0601a.cpp), which only sees screen points. The VDP1 commands get the 2D points
// in 0x06018f34 / 0x06018d24 and the clipper; the depth is the bucket key (0x06018ebc).
#include "game/fixed.h"
#include "game/functions.h"
#include "game/hw.h"
#include "game/wide.h"

namespace stratos::game {

namespace {

constexpr std::uint32_t kMasterBlock = 0x060d1400, kSlaveBlock = 0x060d1c00;
constexpr std::uint32_t kMailbox = 0x202a4000;
constexpr std::uint32_t kCommands = 0x060c0000;

// The cmp/hs test of the entries: the next command (+136) has not reached the last (+138).
bool commands_left(std::uint32_t p) { return G<ushort>(p + 136) < G<ushort>(p + 138); }

// The polygon count of a model (its +2 word).
int model_polygons(std::uint32_t model) { return G<short>(model + 2); }

}  // namespace

// 0x0601800c: rotate the matrix `m` (r4) about Z by `radians` (r0, 16.16; as 0x06017f70).
void f_0601800c(Ptr<int> m, int radians) { f_06018012(m, sh2::mul_high(radians, 0x28be60dc)); }

// 0x06018012: rotate the matrix `m` (r4) about Z by the 16-bit angle `angle` (r0).
void f_06018012(Ptr<int> m, int angle) {
    const matrix::SinCos t = matrix::sin_cos(std::uint32_t(angle));
    matrix::rotate_matrix(m.addr, 0, 1, t.s, t.c);
}

// 0x06018058: the sine and cosine (16.16) of the 16-bit angle `angle` (r5), returned in r5 and r6 (and -sine in
// r0); here into `out` (sine, cosine).
void f_06018058(uint angle, Ptr<int> out) {
    const matrix::SinCos t = matrix::sin_cos(angle);
    out[0] = t.s;
    out[1] = t.c;
}

// 0x060180f8: rotate the matrix `m` (r4) about X by `radians` (r0, 16.16), with the series sine and cosine
// (0x0601b6b4 / 0x0601b6b0) instead of the table.
void f_060180f8(Ptr<int> m, int radians) {
    const std::int32_t s = f_0601b6b4(radians), c = f_0601b6b0(radians);
    matrix::rotate_matrix(m.addr, 1, 2, s, c);
}

// 0x06018118: rotate the matrix `m` (r4) about Y by `radians` (r0, 16.16), series sine and cosine.
void f_06018118(Ptr<int> m, int radians) {
    const std::int32_t s = f_0601b6b4(radians), c = f_0601b6b0(radians);
    matrix::rotate_matrix(m.addr, 2, 0, s, c);
}

// 0x06018138: rotate the matrix `m` (r4) about Z by `radians` (r0, 16.16), series sine and cosine.
void f_06018138(Ptr<int> m, int radians) {
    const std::int32_t s = f_0601b6b4(radians), c = f_0601b6b0(radians);
    matrix::rotate_matrix(m.addr, 0, 1, s, c);
}

// 0x060181b8: clear the 64 KiB below 0x060D0000 (the VDP1 command staging area at 0x060C0000).
void f_060181b8() {
    for (std::uint32_t a = 0x060c0000; a < 0x060d0000; a += 4) G<uint>(a) = 0u;
}

// 0x06018360: queue a sprite: the command at this CPU's next unit (+136) is a normal sprite (0x1000) drawn at `pos`
// (r4, X high, Y low) with the sprite record `sprite` (r5; +8 its index table, +12 its records: colour and size
// words at +8 of the entry the first index names), at depth `z` (r6; 0x060183c0). +48 keeps the record, +40 its
// entries.
void f_06018360(uint pos, uint sprite, int z) {
    const std::uint32_t p = hw::on_slave() ? kSlaveBlock : kMasterBlock;
    G<uint>(p + 48) = sprite;
    G<uint>(p + 40) = G<uint>(sprite + 12).get();
    const std::uint32_t cmd = 0x060c0000 + std::uint32_t(G<ushort>(p + 136).get()) * 8;
    G<uint>(cmd + 12) = pos;
    const std::uint32_t entry = G<uint>(p + 40) + 8 + std::uint32_t(std::int32_t(G<short>(G<uint>(sprite + 8) + 2)));
    G<uint>(cmd + 4) = G<uint>(entry).get();
    G<uint>(cmd + 8) = G<uint>(entry + 4).get();
    G<ushort>(cmd) = ushort(0x1000);
    f_060183c0(p, z);
}

// 0x060183c0: queue the command at the block's next unit (+136, `block` in GBR) by depth `z` (r4; 0x06018ebc) and
// move on 4 units, queued or not; returns the new unit.
int f_060183c0(uint block, int z) {
    SatStack frame;
    const Ptr<uint> r = frame.alloc<uint>(16);
    r[14] = block;
    f_06018ebc(r, G<ushort>(block + 136), z);
    const ushort next = ushort(G<ushort>(block + 136) + 4);
    G<ushort>(block + 136) = next;
    return short(next);
}

// 0x060183d4: set up both projection blocks (0x0601841c: slave 0x060D1C00 from 0x06018500, master 0x060D1400
// from 0x06018440) and the VDP1 colour table (0x0601a7d4).
void f_060183d4() {
    f_0601841c(P<undefined4>(0x06018500), 0x060d1c00);
    f_0601841c(P<undefined4>(0x06018440), 0x060d1400);
    f_0601a7d4();
}

// 0x06018408: set up the slave's projection block 0x060D1C00 from 0x06018500 (0x0601841c).
void f_06018408() { f_0601841c(P<undefined4>(0x06018500), 0x060d1c00); }

// 0x06018418: set up the master's projection block 0x060D1400 from 0x06018440 (0x0601841c).
void f_06018418() { f_0601841c(P<undefined4>(0x06018440), 0x060d1400); }

// 0x0601841c: copy the 48 longwords at `src` into the projection block `block` (r14, also GBR for 0x060186aa),
// derive its scale (0x060186aa), select the sign test of the clipping code (0x06018db4(0)) and set the defaults at
// 0x060D01E0 (0x060101b8).
void f_0601841c(Ptr<undefined4> src, uint block) {
    for (std::int32_t i = 0; i < 48; ++i) G<undefined4>(block + 4 * std::uint32_t(i)) = src[i].get();
    f_060186aa(block);
    f_06018db4(0);
    f_060101b8();
}

// 0x060185c0: the projection blocks for the two-player split screen: both set up (0x060183d4), the words +0x1A of
// both = 0x38, then the slave's +140 = 0x80 with its scale (slave job 0x060185ea) and the master's the same.
void f_060185c0() {
    f_060183d4();
    G<undefined2>(kMasterBlock + 0x1a) = 0x38;
    G<undefined2>(kSlaveBlock + 0x1a) = 0x38;
    f_06017b90(0x060185ea);
    G<undefined2>(kMasterBlock + 140) = 0x80;
    f_060186aa(kMasterBlock);
}

// 0x060185ea (slave job posted by 0x060185c0): the slave's projection block +140 = 0x80 and its scale.
void f_060185ea() {
    G<undefined2>(kSlaveBlock + 140) = 0x80;
    f_060186aa(kSlaveBlock);
}

// 0x06018634: start the master's frame: commands from unit 0x200, gouraud entries from 0x1600, counts cleared.
void f_06018634() {
    G<ushort>(kMasterBlock + 136) = ushort(0x200);
    G<ushort>(kMasterBlock + 144) = ushort(0x1600);
    G<uint>(kMasterBlock + 132) = 0u;
    G<uint>(kMasterBlock + 168) = 0u;
}

// 0x0601864a (slave job): start the slave's frame: commands from unit 0xC00, gouraud entries from 0x1800.
void f_0601864a() {
    G<ushort>(kSlaveBlock + 136) = ushort(0xc00);
    G<ushort>(kSlaveBlock + 144) = ushort(0x1800);
    G<uint>(kSlaveBlock + 132) = 0u;
    G<uint>(kSlaveBlock + 168) = 0u;
}

// 0x06018660: the projection block of the CPU this runs on (bit 15 of BCR1 set on the slave): r14 and GBR.
uint f_06018660() { return hw::on_slave() ? kSlaveBlock : kMasterBlock; }

// 0x06018684: the focal value (+140) of both projection blocks = `focal` (r4) (0x060186a0).
void f_06018684(short focal) {
    f_060186a0(kMasterBlock, focal);
    f_060186a0(kSlaveBlock, focal);
}

// 0x060186a0: the focal value (+140) of the projection block `block` (GBR) = `focal` (r4), and its scale again.
void f_060186a0(uint block, short focal) {
    G<short>(block + 140) = focal;
    f_060186aa(block);
}

// 0x060186a6: the near plane of the projection block `block` (GBR) = `near` (r4), and its scale again.
void f_060186a6(uint block, int near_plane) {
    G<int>(block) = near_plane;
    f_060186aa(block);
}

// 0x060186aa: the projection block `block` (GBR): +12 = (the 16-bit value at +140, shifted up 32 bits) / the
// longword at +0, on the division unit.
void f_060186aa(uint block) {
    const std::int64_t dividend = std::int64_t(G<short>(block + 140).get()) * (std::int64_t(1) << 32);
    G<std::int32_t>(block + 12) = sh2::div64(dividend, G<std::int32_t>(block));
}

// 0x060186e4: the screen offset (+160 X, +162 Y) of this CPU's projection block = `offset` (r4).
void f_060186e4(uint offset) { G<uint>((hw::on_slave() ? kSlaveBlock : kMasterBlock) + 160) = offset; }

// 0x060186fc: draw the model `model` (r5) with the matrix `m` (r4): on the slave when it is free (the matrix copied to
// 0x060D1BC0 for job 0x06018738), else here (0x06018908).
void f_060186fc(Ptr<int> m, uint model) {
    if (G<uint>(kMailbox) != 0u) {
        f_06018908(m, model);
        return;
    }
    for (std::uint32_t i = 0; i < 12; ++i) G<int>(0x060d1bc0 + 4 * i) = m[std::int32_t(i)].get();
    G<uint>(kMailbox + 4) = 0x060d1bc0u;
    G<uint>(kMailbox + 8) = model;
    f_06017b90(0x06018738);
}

// 0x06018738 (slave job posted by 0x060186fc): purge the cache, draw the model of the mailbox (0x06018908).
void f_06018738() {
    hw::AsSlave slave;
    G<undefined1>(0xfffffe92) = 0x11;
    f_06018908(P<int>(G<uint>(0x002a4000 + 4)), G<uint>(0x002a4000 + 8));
}

// 0x06018750: draw the `count` (r6) models listed at `list` (r5) with the matrix `m` (r4) and near-plane clipping
// (0x06018a10) on this CPU, as many as fit the polygon budget (0x06018794), with the near plane at 1.375 and the
// matrix loader 0x06018AE8; then the default near plane (0x06018440) and loader 0x06018AB8.
void f_06018750(Ptr<int> m, uint list, int count) {
    if (count == 0) return;
    wide::course_view(m.addr, list, 0x16000);
    std::uint32_t p = f_06018660();
    G<uint>(p + 148) = 0x06018ae8u;
    f_060186a6(p, 0x16000);
    count = f_06018794(p, list, count);
    // The SH-2 loop tests its count after the first model: none fitting would run it 2^32 times.
    if (count == 0) sat::fatal("0x06018750: no model fits the polygon budget (the SH-2 loop would not end)");
    do {
        f_06018a10(m, G<uint>(list));
        list += 4;
    } while (--count != 0);
    p = f_06018660();
    G<uint>(p + 148) = 0x06018ab8u;
    f_060186a6(p, G<int>(0x06018440));
}

// 0x06018794: how many of the `count` (r6) models listed at `list` (r5) fit, polygon count by polygon count, with
// the polygons the block `block` (GBR) has drawn (+170), under 0x340.
int f_06018794(uint block, uint list, int count) {
    int polygons = G<short>(block + 170);
    int fit = 0;
    do {
        polygons += model_polygons(G<uint>(list));
        list += 4;
        if (polygons > 0x340) break;
        ++fit;
    } while (--count != 0);
    return fit;
}

// 0x060187c0: draw the `count` (r6) models listed at `list` (r5) with the matrix `m` (r4) and near-plane clipping,
// split between the CPUs by polygon count (0x06018880): the slave's share by job 0x0601882e, the master's here, each
// with the near plane at 1.25 and loader 0x06018AE8, then back to the defaults; wait for the slave.
void f_060187c0(Ptr<int> m, uint list, int count) {
    if (count == 0) return;
    wide::course_view(m.addr, list, 0x14000);
    f_06017bac();
    SatStack frame;
    const Ptr<uint> slave = frame.alloc<uint>(2);
    int master = f_06018880(list, count, slave);
    G<uint>(0x002a4000 + 4) = m.addr;
    G<uint>(0x002a4000 + 8) = slave[0].get();
    G<uint>(0x002a4000 + 12) = slave[1].get();
    G<uint>(kMasterBlock + 148) = 0x06018ae8u;
    f_060186a6(kMasterBlock, 0x14000);
    f_06017b90(0x0601882e);
    if (master == 0) sat::fatal("0x060187c0: no model fits the polygon budget (the SH-2 loop would not end)");
    do {
        f_06018a10(m, G<uint>(list));
        list += 4;
    } while (--master != 0);
    G<uint>(kMasterBlock + 148) = 0x06018ab8u;
    f_060186a6(kMasterBlock, G<int>(0x06018440));
    f_06017bac();
}

// 0x0601882e (slave job posted by 0x060187c0): the slave's share of the models (mailbox +4 matrix, +8 list, +12
// count) with near-plane clipping, near plane 1.25 and loader 0x06018AE8, then back to the slave's defaults.
void f_0601882e() {
    hw::AsSlave slave;
    G<undefined1>(0xfffffe92) = 0x11;
    G<uint>(kSlaveBlock + 148) = 0x06018ae8u;
    f_060186a6(kSlaveBlock, 0x14000);
    const Ptr<int> m(G<uint>(0x002a4000 + 4).get());
    std::uint32_t list = G<uint>(0x002a4000 + 8);
    int count = G<int>(0x002a4000 + 12);
    if (count != 0) {
        do {
            f_06018a10(m, G<uint>(list));
            list += 4;
        } while (--count != 0);
    }
    G<uint>(kSlaveBlock + 148) = 0x06018ab8u;
    f_060186a6(kSlaveBlock, G<int>(0x06018440));
}

// 0x06018880: split the `count` (r6) models listed at `list` (r5): those that fit 1500 polygons with what both
// blocks have drawn (+170), halved by polygon count. Returns the master's count (the first models; r6); the slave's
// list and count (r8, r9) go to `slave`.
int f_06018880(uint list, int count, Ptr<uint> slave) {
    int polygons = G<short>(kMasterBlock + 170) + G<short>(kSlaveBlock + 170);
    int fit = 0, fit_polygons = 0;
    int left = count;
    std::uint32_t at = list;
    for (;;) {
        const int n = model_polygons(G<uint>(at));
        at += 4;
        polygons += n;
        if (polygons > 1500) break;
        ++fit;
        fit_polygons += n;
        if (--left == 0) break;
    }
    if (fit == 0) {
        slave[0] = at;
        slave[1] = std::uint32_t(left);
        return 0;
    }
    const int half = fit_polygons >> 1;
    int sum = 0, master = 0, n = fit;
    at = list;
    for (;;) {
        const int polys = model_polygons(G<uint>(at));
        at += 4;
        ++master;
        sum += polys;
        if (sum > half) break;
        if (--n == 0) break;
    }
    slave[0] = at;
    slave[1] = std::uint32_t(fit - master);
    return master;
}

// 0x06018908: draw the model `model` (r5) with the matrix `m` (r4): transform (0x060194fc), vertex light
// (0x06019718), then each polygon while commands are left: quads 0x06018b16, triangles 0x06018b66.
void f_06018908(Ptr<int> m, uint model) {
    wide::model_start(false, model);
    SatStack frame;
    const Ptr<uint> r = frame.alloc<uint>(16);
    const std::uint32_t p = f_06018a7c(m, model);
    r[14] = p;
    if (!commands_left(p)) return;
    wide::object_entry(p, model);  // (D0005 step 2: a count and the host's polygons only with float geometry)
    f_060194fc(p, model);
    f_06019718(p, G<uint>(p + 48));
    const std::uint32_t mdl = G<uint>(p + 48);
    r[8] = G<uint>(mdl + 8);
    int count = model_polygons(mdl);
    do {
        if (!commands_left(p)) return;
        const ushort attr = G<ushort>(r[8].get());
        G<ushort>(p + 128) = attr;
        G<ushort>(p + 130) = G<ushort>(r[8].get() + 2).get();
        r[8] = r[8].get() + 4;
        if (attr & 1) f_06018b66(r);
        else f_06018b16(r);
    } while (--count != 0);
}

// 0x06018960: as 0x06018908 with the screen offset (0x06019590) and the polygons queued in the next free bucket
// (quads 0x060197f8, triangles 0x06019836).
void f_06018960(Ptr<int> m, uint model) {
    wide::model_start(true, model);
    SatStack frame;
    const Ptr<uint> r = frame.alloc<uint>(16);
    const std::uint32_t p = f_06018a7c(m, model);
    r[14] = p;
    if (!commands_left(p)) return;
    wide::offset_entry(p, model);  // (worker BG: the host's polygons only with float geometry)
    f_06019590(p, model);
    f_06019718(p, G<uint>(p + 48));
    const std::uint32_t mdl = G<uint>(p + 48);
    r[8] = G<uint>(mdl + 8);
    int count = model_polygons(mdl);
    do {
        if (!commands_left(p)) return;
        const ushort attr = G<ushort>(r[8].get());
        G<ushort>(p + 128) = attr;
        G<ushort>(p + 130) = G<ushort>(r[8].get() + 2).get();
        r[8] = r[8].get() + 4;
        if (attr & 1) f_06019836(r);
        else f_060197f8(r);
    } while (--count != 0);
}

// 0x060189b8: as 0x06018908 with the screen offset (0x06019590).
void f_060189b8(Ptr<int> m, uint model) {
    wide::model_start(true, model);
    SatStack frame;
    const Ptr<uint> r = frame.alloc<uint>(16);
    const std::uint32_t p = f_06018a7c(m, model);
    r[14] = p;
    if (!commands_left(p)) return;
    wide::offset_entry(p, model);  // (worker BG: the host's polygons only with float geometry)
    f_06019590(p, model);
    f_06019718(p, G<uint>(p + 48));
    const std::uint32_t mdl = G<uint>(p + 48);
    r[8] = G<uint>(mdl + 8);
    int count = model_polygons(mdl);
    do {
        if (!commands_left(p)) return;
        const ushort attr = G<ushort>(r[8].get());
        G<ushort>(p + 128) = attr;
        G<ushort>(p + 130) = G<ushort>(r[8].get() + 2).get();
        r[8] = r[8].get() + 4;
        if (attr & 1) f_06018b66(r);
        else f_06018b16(r);
    } while (--count != 0);
}

// 0x06018a10: draw the model `model` (r5) with the matrix `m` (r4) and clipping: the transform with clip flags
// (0x06019634), then each polygon while commands are left: its vertices (0x06018bac / 0x06018bc8), none far outside
// (0x06018bf8 / 0x06018c30), drawn by which are behind the near plane (0x06018c5c / 0x06018c88).
void f_06018a10(Ptr<int> m, uint model) {
    wide::model_start(false, model);
    SatStack frame;
    const Ptr<uint> r = frame.alloc<uint>(16);
    const std::uint32_t p = f_06018a7c(m, model);
    r[14] = p;
    if (!commands_left(p)) return;
    wide::object_entry(p, model);  // (D0005 step 2)
    f_06019634(p, model);
    const std::uint32_t mdl = G<uint>(p + 48);
    r[8] = G<uint>(mdl + 8);
    int count = model_polygons(mdl);
    std::int32_t index = 0;
    struct Done {
        ~Done() { wide::model_polygon(0, 0, -1); }
    } done;
    do {
        if (!commands_left(p)) return;
        wide::model_polygon(m.addr, model, index++);
        const ushort attr = G<ushort>(r[8].get());
        G<ushort>(p + 128) = attr;
        G<ushort>(p + 130) = G<ushort>(r[8].get() + 2).get();
        r[8] = r[8].get() + 4;
        if (attr & 1) {
            f_06018bc8(r, G<uint>(p + 28));
            const int code = f_06018c30(r);
            if (code >= 0) f_06018c88(r, code);
        } else {
            f_06018bac(r, G<uint>(p + 28));
            const int code = f_06018bf8(r);
            if (code >= 0) f_06018c5c(r, code);
        }
    } while (--count != 0);
}

// 0x06018a7c: start a model on this CPU's projection block (returned; r14 and GBR): +44 the matrix `m` (r4), +48 the
// model `model` (r5); its vertex and polygon counts added to +168 / +170, +142 its polygons, +40 its texture table
// (+12) past the header; the matrix loaded into +0x200 by the loader at +148.
uint f_06018a7c(Ptr<int> m, uint model) {
    const std::uint32_t p = f_06018660();
    G<uint>(p + 44) = m.addr;
    G<uint>(p + 48) = model;
    const std::uint32_t counts = G<uint>(model);
    G<ushort>(p + 168) = ushort(G<ushort>(p + 168) + (counts >> 16));
    G<ushort>(p + 170) = ushort(G<ushort>(p + 170) + (counts & 0xffff));
    G<ushort>(p + 142) = G<ushort>(model + 2).get();
    G<uint>(p + 40) = G<uint>(model + 12) + 8;
    const std::uint32_t loader = G<uint>(p + 148);
    if (loader == 0x06018ab8u) f_06018ab8(m, p + 0x200);
    else if (loader == 0x06018ae8u) f_06018ae8(m, p + 0x200);
    else call(loader, m.addr, p + 0x200);
    return p;
}

// 0x06018ab8: load the matrix `m` (r4) into `out` (r5) for the transforms: the rotation shifted up 6 bits, the
// translation as is.
void f_06018ab8(Ptr<int> m, uint out) {
    for (std::uint32_t row = 0; row < 3; ++row) {
        for (std::uint32_t i = 0; i < 3; ++i)
            G<int>(out + row * 16 + i * 4) = int(std::uint32_t(m[std::int32_t(row * 4 + i)].get()) << 6);
        G<int>(out + row * 16 + 12) = m[std::int32_t(row * 4 + 3)].get();
    }
}

// 0x06018ae8: as 0x06018ab8 with the rotation shifted up 11 bits (models in finer units).
void f_06018ae8(Ptr<int> m, uint out) {
    for (std::uint32_t row = 0; row < 3; ++row) {
        for (std::uint32_t i = 0; i < 3; ++i)
            G<int>(out + row * 16 + i * 4) = int(std::uint32_t(m[std::int32_t(row * 4 + i)].get()) << 11);
        G<int>(out + row * 16 + 12) = m[std::int32_t(row * 4 + 3)].get();
    }
}

// 0x06018b16: queue a quad: its vertices (0x06018bac); none behind the near plane; not facing away when culled
// (+128 bit 4, 0x06018d84); its command (0x06018f34) with the four screen points; its depth (0x06018dec) not past
// the far plane, into a bucket (0x06018ebc); 4 command units used.
void f_06018b16(Ptr<uint> r) {
    const std::uint32_t p = r[14];
    f_06018bac(r, G<uint>(p + 28));
    const std::uint32_t flags =
        G<uint>(r[10].get() + 4) | G<uint>(r[11].get() + 4) | G<uint>(r[12].get() + 4) | G<uint>(r[13].get() + 4);
    if (flags & 2) {
        wide::near_plane_drop(r);  // (D0005 step 1: a count only)
        return;
    }
    if ((G<ushort>(p + 128) & 0x10) && f_06018d84(r)) return;
    f_06018f34(r, G<ushort>(p + 136));
    const std::uint32_t cmd = r[7];
    G<uint>(cmd + 12) = G<uint>(r[10].get()).get();
    G<uint>(cmd + 16) = G<uint>(r[11].get()).get();
    G<uint>(cmd + 20) = G<uint>(r[12].get()).get();
    G<uint>(cmd + 24) = G<uint>(r[13].get()).get();
    const int z = f_06018dec(r, G<ushort>(p + 128));
    if (z > G<int>(p + 4)) return;
    if (!f_06018ebc(r, G<ushort>(p + 136), z)) return;
    wide::plain_queued(r);
    G<ushort>(p + 136) = ushort(G<ushort>(p + 136) + 4);
}

// 0x06018b66: queue a triangle as 0x06018b16: vertices 0x06018bc8, the screen points by +128's pattern
// (0x06018d24), depth 0x06018e54. A depth past the far plane stops the SH-2 (trapa #9).
void f_06018b66(Ptr<uint> r) {
    const std::uint32_t p = r[14];
    f_06018bc8(r, G<uint>(p + 28));
    const std::uint32_t flags = G<uint>(r[10].get() + 4) | G<uint>(r[11].get() + 4) | G<uint>(r[12].get() + 4);
    if (flags & 2) {
        wide::near_plane_drop(r);  // (D0005 step 1: a count only)
        return;
    }
    if ((G<ushort>(p + 128) & 0x10) && f_06018d84(r)) return;
    f_06018f34(r, G<ushort>(p + 136));
    f_06018d24(r, G<byte>(p + 128));
    const int z = f_06018e54(r, G<ushort>(p + 128));
    if (z > G<int>(p + 4)) sat::fatal("0x06018b66: triangle past the far plane (trapa #9)");
    if (!f_06018ebc(r, G<ushort>(p + 136), z)) return;
    wide::plain_queued(r);
    G<ushort>(p + 136) = ushort(G<ushort>(p + 136) + 4);
}

// 0x06018bac: a quad's four vertices from the polygon stream (r[8]): byte offsets into the vertex buffer `buffer`
// (r1); with +128 bit 5 its normal follows (0x06018be0).
void f_06018bac(Ptr<uint> r, uint buffer) {
    const std::uint32_t s = r[8];
    for (std::int32_t i = 0; i < 4; ++i) r[10 + i] = buffer + std::uint32_t(std::int32_t(G<short>(s + 2 * i).get()));
    r[8] = s + 8;
    if (G<ushort>(r[14].get() + 128) & 0x20) f_06018be0(r);
}

// 0x06018bc8: a triangle's three vertices as 0x06018bac (the fourth = the third).
void f_06018bc8(Ptr<uint> r, uint buffer) {
    const std::uint32_t s = r[8];
    for (std::int32_t i = 0; i < 3; ++i) r[10 + i] = buffer + std::uint32_t(std::int32_t(G<short>(s + 2 * i).get()));
    r[13] = r[12].get();
    r[8] = s + 6;
    if (G<ushort>(r[14].get() + 128) & 0x20) f_06018be0(r);
}

// 0x06018be0: the polygon's normal from the stream (three words, shifted up 2 bits) into +64..+72.
void f_06018be0(Ptr<uint> r) {
    const std::uint32_t p = r[14], s = r[8];
    for (std::uint32_t i = 0; i < 3; ++i) G<int>(p + 64 + 4 * i) = int(G<short>(s + 2 * i)) * 4;
    r[8] = s + 6;
}

// 0x06018bf8: the near-plane code of a quad: -1 (T clear) when a vertex is far outside (flag bit 0), else bit 1 of
// each vertex's flags (behind the near plane) at bits 1 (r10), 2 (r11), 3 (r12) and 4 (r13).
int f_06018bf8(Ptr<uint> r) {
    int code = 0;
    for (std::int32_t i = 3; i >= 0; --i) {
        const byte f = G<byte>(r[10 + i].get() + 7);
        if (f & 1) return -1;
        code = (code << 1) | (f & 2);
    }
    return code;
}

// 0x06018c30: the near-plane code of a triangle as 0x06018bf8 (r10..r12).
int f_06018c30(Ptr<uint> r) {
    int code = 0;
    for (std::int32_t i = 2; i >= 0; --i) {
        const byte f = G<byte>(r[10 + i].get() + 7);
        if (f & 1) return -1;
        code = (code << 1) | (f & 2);
    }
    return code;
}

// 0x06018c5c: draw a quad by its near-plane code `code`: 0 (all in front) by 0x06018cac, else by the handler in
// the table at 0x06018C68 (which clips it at the near plane; all behind draws nothing).
void f_06018c5c(Ptr<uint> r, int code) {
    if (code == 0) {
        f_06018cac(r);
        return;
    }
    const std::uint32_t target = 0x06018c68 + std::uint32_t(std::int32_t(G<short>(0x06018c68 + std::uint32_t(code))));
    wide::near_cut(r, false);
    struct Done {
        ~Done() { wide::near_cut_done(); }
    } done;
    switch (target) {
    case 0x06018ca4: return;
    case 0x06019118: f_06019118(r); return;
    case 0x0601916c: f_0601916c(r); return;
    case 0x060191c0: f_060191c0(r); return;
    case 0x060191e0: f_060191e0(r); return;
    case 0x06019238: f_06019238(r); return;
    case 0x06019258: f_06019258(r); return;
    case 0x06019284: f_06019284(r); return;
    case 0x060192d8: f_060192d8(r); return;
    case 0x060192f8: f_060192f8(r); return;
    case 0x06019324: f_06019324(r); return;
    case 0x06019344: f_06019344(r); return;
    case 0x0601936c: f_0601936c(r); return;
    default: sat::fatal("0x06018c5c: near-plane code outside its table");
    }
}

// 0x06018c88: draw a triangle by its near-plane code as 0x06018c5c (0x06018ce8; table at 0x06018C94).
void f_06018c88(Ptr<uint> r, int code) {
    if (code == 0) {
        f_06018ce8(r);
        return;
    }
    const std::uint32_t target = 0x06018c94 + std::uint32_t(std::int32_t(G<short>(0x06018c94 + std::uint32_t(code))));
    wide::near_cut(r, true);
    struct Done {
        ~Done() { wide::near_cut_done(); }
    } done;
    switch (target) {
    case 0x06018ca4: return;
    case 0x06019394: f_06019394(r); return;
    case 0x060193bc: f_060193bc(r); return;
    case 0x060193e4: f_060193e4(r); return;
    case 0x0601940c: f_0601940c(r); return;
    case 0x06019434: f_06019434(r); return;
    case 0x0601945c: f_0601945c(r); return;
    default: sat::fatal("0x06018c88: near-plane code outside its table");
    }
}

// 0x06018cac: queue a quad in front of the near plane through the 2D clipper: culled as 0x06018b16, its depth
// (0x06018dec) before the far plane (kept at +156), its command (0x06018f34) clipped and written (0x06019a08), into
// a bucket; the clipper's command units (+155) used. Nothing on screen: nothing queued. The clipper keeps r8 and
// r10..r13 for a quad (r13 = r12 for a triangle it cuts), which the near-plane handlers rely on.
void f_06018cac(Ptr<uint> r) {
    const std::uint32_t p = r[14];
    if ((G<ushort>(p + 128) & 0x10) && f_06018d84(r)) return;
    int z = f_06018dec(r, G<ushort>(p + 128));
    if (z >= G<int>(p + 4)) return;
    G<int>(p + 156) = z;
    f_06018f34(r, G<ushort>(p + 136));
    wide::clipped_begin(r, false);
    if (!f_06019a08(r, G<ushort>(p + 128))) return wide::clipped_end(r, false, true);
    z = G<int>(p + 156);
    const bool queued = f_06018ebc(r, G<ushort>(p + 136), z);
    wide::clipped_end(r, queued);
    if (!queued) return;
    G<ushort>(p + 136) = ushort(G<ushort>(p + 136) + G<byte>(p + 155));
}

// 0x06018ce8: as 0x06018cac for a triangle (depth 0x06018e54, clipper 0x06019a9c).
void f_06018ce8(Ptr<uint> r) {
    const std::uint32_t p = r[14];
    if ((G<ushort>(p + 128) & 0x10) && f_06018d84(r)) return;
    int z = f_06018e54(r, G<ushort>(p + 128));
    if (z >= G<int>(p + 4)) return;
    G<int>(p + 156) = z;
    f_06018f34(r, G<ushort>(p + 136));
    wide::clipped_begin(r, true);
    if (!f_06019a9c(r, G<ushort>(p + 128))) return wide::clipped_end(r, false, true);
    z = G<int>(p + 156);
    const bool queued = f_06018ebc(r, G<ushort>(p + 136), z);
    wide::clipped_end(r, queued);
    if (!queued) return;
    G<ushort>(p + 136) = ushort(G<ushort>(p + 136) + G<byte>(p + 155));
}

// 0x06018d24: a triangle's screen points into the command (r[7] +12..+24) by the pattern `pattern` (r0, the high
// byte of +128, bits 1-3; table at 0x06018D78): which vertex is doubled to make the four points.
void f_06018d24(Ptr<uint> r, uint pattern) {
    const std::uint32_t cmd = r[7];
    const uint a = G<uint>(r[10].get()), b = G<uint>(r[11].get()), c = G<uint>(r[12].get()),
               d = G<uint>(r[13].get());
    const std::uint32_t target = 0x06018d30 + std::uint32_t(G<short>(0x06018d78 + (pattern & 0xe)).get());
    uint pts[4];
    switch (target) {
    case 0x06018d30: pts[0] = a; pts[1] = b; pts[2] = c; pts[3] = d; break;
    case 0x06018d40: pts[0] = a; pts[1] = a; pts[2] = b; pts[3] = c; break;
    case 0x06018d4e: pts[0] = a; pts[1] = b; pts[2] = b; pts[3] = c; break;
    case 0x06018d5c: pts[0] = a; pts[1] = b; pts[2] = c; pts[3] = c; break;
    case 0x06018d6a: pts[0] = a; pts[1] = b; pts[2] = c; pts[3] = a; break;
    default: sat::fatal("0x06018d24: point pattern outside its table");
    }
    for (std::uint32_t i = 0; i < 4; ++i) G<uint>(cmd + 12 + 4 * i) = pts[i];
}

// 0x06018d84: the back-face test of the screen points r10, r11, r12: their cross product (16-bit differences) against
// the sign test patched at 0x06018DAA (0x06018db4: cmp/pz culls a product >= 0, cmp/pl one > 0). True: culled (the
// caller returns).
bool f_06018d84(Ptr<uint> r) {
    const std::uint32_t v0 = r[10], v1 = r[11], v2 = r[12];
    const int x0 = G<short>(v0), y0 = G<short>(v0 + 2), x1 = G<short>(v1), y1 = G<short>(v1 + 2), x2 = G<short>(v2),
              y2 = G<short>(v2 + 2);
    const std::int32_t cross = std::int32_t(std::uint32_t(std::int16_t(x1 - x0) * std::int16_t(y2 - y1)) +
                                            std::uint32_t(std::int16_t(y0 - y1) * std::int16_t(x2 - x1)));
    const ushort test = G<ushort>(0x06018daa);
    bool culled = false;
    if (test == 0x4011) culled = cross >= 0;
    else if (test == 0x4015) culled = cross > 0;
    else sat::fatal("0x06018d84: unknown sign test patched at 0x06018DAA");
    wide::backface_test(r, culled);  // (D0005 step 1: a count only)
    return culled;
}

// 0x06018dec: a quad's depth (r4) from its vertices' depths (+4) by `attr` (r0) bits 1-3 (table at 0x06018EAC): their
// average, nearest, farthest, or farthest + 4.0.
int f_06018dec(Ptr<uint> r, uint attr) {
    const std::int32_t z0 = G<int>(r[10].get() + 4), z1 = G<int>(r[11].get() + 4), z2 = G<int>(r[12].get() + 4),
                       z3 = G<int>(r[13].get() + 4);
    const std::uint32_t target = 0x06018dfe + std::uint32_t(G<short>(0x06018eac + (attr & 0xe)).get());
    switch (target) {
    case 0x06018dfe:
    case 0x06018e00: return std::int32_t((std::uint32_t(z0) + std::uint32_t(z1) + std::uint32_t(z2) + std::uint32_t(z3)) >> 2);
    case 0x06018e0a:
    case 0x06018e0c: return std::min(std::min(z0, z3), std::min(z2, z1));
    case 0x06018e24: return std::max(std::max(z0, z3), std::max(z2, z1));
    case 0x06018e38: return std::max(std::max(z0, z3), std::max(z2, z1)) + 0x40000;
    default: sat::fatal("0x06018dec: depth method outside its table");
    }
}

// 0x06018e54: a triangle's depth as 0x06018dec (table at 0x06018EB4): average (a third by 0x55555555), nearest,
// farthest, farthest + 4.0.
int f_06018e54(Ptr<uint> r, uint attr) {
    const std::int32_t z0 = G<int>(r[10].get() + 4), z1 = G<int>(r[11].get() + 4), z2 = G<int>(r[12].get() + 4);
    const std::uint32_t target = 0x06018e64 + std::uint32_t(G<short>(0x06018eb4 + (attr & 0xe)).get());
    switch (target) {
    case 0x06018e64: return sh2::mul_high(std::int32_t(std::uint32_t(z0) + std::uint32_t(z1) + std::uint32_t(z2)), 0x55555555);
    case 0x06018e70: return std::min(std::min(z0, z2), z1);
    case 0x06018e7e: return std::max(std::max(z0, z2), z1);
    case 0x06018e8c: return std::max(std::max(z0, z2), z1) + 0x40000;
    default: sat::fatal("0x06018e54: depth method outside its table");
    }
}

// 0x06018ebc: queue the command `index` (r0) in the depth bucket of `z` (r4; 1024 units each, 8 entries; the counts
// at +36 and the entries at +32 are shared with the other CPU, every other one); a full bucket passes it to the
// next; both full drops it (false: the caller returns). +134 counts the queued.
bool f_06018ebc(Ptr<uint> r, uint index, int z) {
    const std::uint32_t p = r[14];
    std::uint32_t bucket = (std::uint32_t(z) >> 10) & ~1u;
    std::uint32_t count_at = G<uint>(p + 36) + bucket;
    int count = G<std::int8_t>(count_at);
    if (count == 16) {
        count = G<std::int8_t>(count_at + 2);
        count_at += 2;
        bucket += 2;
        if (count == 16) return false;
    }
    G<ushort>(G<uint>(p + 32) + bucket * 16 + std::uint32_t(count)) = ushort(index);
    G<std::int8_t>(count_at) = std::int8_t(count + 2);
    G<ushort>(p + 134) = ushort(G<ushort>(p + 134) + 1);
    return true;
}

// 0x06018ef8: as 0x06018ebc, passing a full bucket on until one has room.
void f_06018ef8(Ptr<uint> r, uint index, int z) {
    const std::uint32_t p = r[14];
    std::uint32_t bucket = (std::uint32_t(z) >> 10) & ~1u;
    std::uint32_t count_at = G<uint>(p + 36) + bucket;
    int count = G<std::int8_t>(count_at);
    while (count == 16) {
        count = G<std::int8_t>(count_at + 2);
        count_at += 2;
        bucket += 2;
    }
    G<ushort>(G<uint>(p + 32) + bucket * 16 + std::uint32_t(count)) = ushort(index);
    G<std::int8_t>(count_at) = std::int8_t(count + 2);
    G<ushort>(p + 134) = ushort(G<ushort>(p + 134) + 1);
}

// 0x06018f34: the VDP1 command of unit `index` (r0; r7 = 0x060C0000 + 8 * index) set up by the polygon's kind
// (+128 bits 5-8, table at 0x06018F50): flat or half-transparent colour, light-shaded colour (0x060190b4: gouraud
// entry 0x2010 + the light level), textured (the texture table entry +40 + colour: mode, colour, source and size;
// flips from +128 bits 12-13), and the per-vertex gouraud kinds (0x0601903a).
void f_06018f34(Ptr<uint> r, uint index) {
    const std::uint32_t p = r[14];
    const std::uint32_t cmd = kCommands + (index & 0xffff) * 8;
    r[7] = cmd;
    const uint kind = (G<ushort>(p + 128) >> 4) & 0x1e;
    const std::uint32_t target = 0x06018f4e + std::uint32_t(G<short>(0x06018f50 + kind).get());
    const auto colour = [&](ushort pmod) {
        G<ushort>(cmd + 6) = G<ushort>(p + 130).get();
        G<ushort>(cmd + 0) = G<ushort>(p + 146).get();
        G<ushort>(cmd + 4) = pmod;
    };
    const auto textured = [&] {
        const std::uint32_t t = G<uint>(p + 40) + std::uint32_t(std::int32_t(G<short>(p + 130).get()));
        G<uint>(cmd + 4) = G<uint>(t).get();
        G<uint>(cmd + 8) = G<uint>(t + 4).get();
        G<ushort>(cmd + 0) = ushort(0x1002 | (G<byte>(p + 128) & 0x30));
    };
    const auto lit = [&] { G<ushort>(cmd + 28) = ushort(0x2010 + f_060190b4(p, P<int>(G<uint>(p + 44).get()))); };
    switch (target) {
    case 0x06018f8c: colour(0x04c0); break;
    case 0x06018f9c: colour(0x05c0); break;
    case 0x06018fac: lit(); colour(0x04c4); break;
    case 0x06018fc8: textured(); break;
    case 0x06018fe4: lit(); textured(); break;
    case 0x06018ff4: colour(0x04c4); f_0601903a(r); break;
    case 0x06019004: f_0601903a(r); textured(); break;
    default: sat::fatal("0x06018f34: polygon kind outside its table");
    }
}

// 0x06018db4: patch the game's code: the five instructions at 0x06018DAA and the one at 0x060198CE are copied from
// 0x06018DD4 (`variant` 0: a sign test with cmp/pz) or 0x06018DE0 (else: cmp/pl). The ported code at those
// addresses must read the patched words to choose its test.
void f_06018db4(int variant) {
    std::uint32_t src = variant == 0 ? 0x06018dd4 : 0x06018de0;
    for (std::uint32_t i = 0; i < 5; ++i, src += 2) G<undefined2>(0x06018daa + 2 * i) = G<undefined2>(src).get();
    G<undefined2>(0x060198ce) = G<undefined2>(src).get();
}

}  // namespace stratos::game
