// Ported functions at 0x0601A000-0x0601AFFF: loading the per-course object, background and animal graphics, and the
// relocation lists that place them in VDP1 VRAM; before them, the back half of the renderer's 2D clipper (the
// cuts at the Y and X limits and the commands they make; its front half and fields are in code_06019.cpp).
#include <cstdlib>
#include <utility>

#include "game/clip.h"
#include "game/fixed.h"
#include "game/functions.h"
#include "game/hw.h"

namespace stratos::game {

namespace {
constexpr std::uint32_t kLoaded = 0x060d008c;  // ids of what is loaded: object set (+0), course set (+4)
constexpr std::uint32_t kVramNext = 0x060d0048;  // next free VDP1 VRAM (8-byte units): two words, +0 and +2
constexpr std::uint32_t kCdBoot = 0x10;        // bit of 0x060AA803: data comes from the disc

bool from_disc() { return (G<byte>(0x060aa803) & kCdBoot) != 0; }

std::uint32_t course_offset() { return std::uint32_t(std::int32_t(G<short>(0x060aa882))); }

// 0x0601a8f8 / 0x0601aa18: load the course's graphics set when it is not the one loaded: from the disc (file list
// table `lists`), or from the cartridge (DMA from `sources`, then 0x06015870 for its two parts in `parts`).
int load_course_set(std::uint32_t ids, std::uint32_t lists, std::uint32_t sources, std::uint32_t parts) {
    const std::uint32_t off = course_offset();
    const int id = G<int>(ids + off);
    const int loaded = G<int>(kLoaded + 4);
    if (id == loaded) return loaded;
    G<int>(kLoaded + 4) = id;
    if (from_disc()) return f_0600f550(G<int>(lists + off));
    f_0601d644(G<undefined4>(sources + off), 0x06048000, 0x16000);
    const std::uint32_t part = G<std::uint32_t>(parts + off);
    f_06015870(G<Ptr<int>>(part), 0x25c3b000, 0);
    return f_06015870(G<Ptr<int>>(part + 4), 0x25c15000, 0);
}

// The tails of 0x0601a894 / 0x0601a8c6: copy a block (a longword byte size, then the data) at `entry` + `base` to
// VDP1 VRAM at the allocation pointer `next`, then move the pointer past it.
uint load_vram_block(std::uint32_t entry, int base, std::uint32_t next) {
    const std::uint32_t dst = 0x25c00000 + std::uint32_t(G<std::uint16_t>(next)) * 8;
    const std::uint32_t block = entry + std::uint32_t(base);
    f_0601d644(block + 4, dst, G<std::uint32_t>(block) >> 2);
    const std::uint32_t end = G<std::uint32_t>(0xffffff84);  // DAR0 after the transfer
    const uint v = (end - 0x25c00000) >> 3;
    G<std::uint16_t>(next) = std::uint16_t(v);
    return v;
}

// The clipper's point lists (code_06019.cpp): r10 the entry read (8 bytes: the point, its outcode at +4), r11 the
// next entry written.
std::uint32_t entry_point(Ptr<uint> r, std::uint32_t offset) { return G<uint>(r[10].get() + offset); }

void copy_entry(Ptr<uint> r) {
    const std::uint32_t src = r[10], dst = r[11];
    G<uint>(dst) = G<uint>(src).get();
    G<uint>(dst + 4) = G<uint>(src + 4).get();
    r[11] = dst + 8;
}

void add_count(std::uint32_t at, int n) { G<byte>(at) = byte(G<byte>(at) + n); }

// 0x0601a2f8: the point where the edge from entry r10 to the next crosses the vertical line X = `limit` (r3,
// 0x0601a30a) into entry r11 (its outcode left as it is).
void cut_x(Ptr<uint> r, int limit) {
    const std::uint32_t a = entry_point(r, 0), b = entry_point(r, 8);
    std::uint32_t lo = a, hi = b;
    if (!(std::int32_t(hi) >= std::int32_t(lo))) std::swap(lo, hi);
    const int dy = clip::y(lo) - clip::y(hi);
    const int x1 = clip::x(lo);
    const int dx = x1 - clip::x(hi);
    const std::int32_t product = std::int32_t(std::int16_t(std::int16_t(limit) - x1)) * std::int16_t(dy);
    const std::int32_t q = sh2::div64(product, dx);
    const std::uint32_t point = (std::uint32_t(limit) << 16) | (std::uint32_t(q + clip::y(lo)) & 0xffff);
    G<uint>(r[11].get()) = point;
    r[11] = r[11].get() + 8;
}

// 0x0601a348's command split: the command r[7] copied to the next command slot (+32: control, link, mode,
// colour, source, size) and made to go on to it (jump bits cleared), r[7] = the new one.
void split_command(Ptr<uint> r) {
    const std::uint32_t from = r[7], to = from + 32;
    for (std::uint32_t i = 0; i < 12; i += 4) G<uint>(to + i) = G<uint>(from + i).get();
    G<byte>(from) = byte(G<byte>(from) & 0x8f);
    r[7] = to;
}
}  // namespace

// 0x0601a050: list the `count` (r0, into +152) points of r10..r13 at +0x100 with their outcodes (r9, r10's in its
// top byte), then the first again to close the polygon.
void f_0601a050(Ptr<uint> r, int count) {
    const std::uint32_t p = r[14];
    G<byte>(p + 152) = byte(count);
    const std::uint32_t list = p + 0x100;
    const std::uint32_t codes = r[9];
    for (std::uint32_t i = 0; i < 4; ++i) {
        G<uint>(list + 8 * i) = G<uint>(r[10 + std::int32_t(i)].get()).get();
        G<byte>(list + 8 * i + 4) = byte(codes >> (24 - 8 * i));
    }
    G<uint>(list + 32) = G<uint>(list).get();
    G<byte>(list + 36) = G<byte>(list + 4).get();
}

// 0x0601a090: cut the listed polygon (+0x100, +152 points) at the lines Y = -r9 and Y = r9: each edge by the Y
// outcodes (bits 0-1) of its ends (table at 0x0601A0D4) into +0x140 (+153 points), closed with its first again.
void f_0601a090(Ptr<uint> r) {
    const std::uint32_t p = r[14];
    r[10] = p + 0x100;
    r[11] = p + 0x140;
    G<byte>(p + 153) = 0;
    int left = G<byte>(p + 152);
    do {
        const std::uint32_t e = r[10];
        const uint index = ((G<byte>(e + 4) & 3u) << 2) | (G<byte>(e + 12) & 3u);
        const std::uint32_t target = 0x0601a0b6 + std::uint32_t(std::int32_t(G<short>(0x0601a0d4 + 2 * index).get()));
        switch (target) {
        case 0x0601a0f4: f_0601a0f4(r); break;
        case 0x0601a108: f_0601a108(r); break;
        case 0x0601a124: f_0601a124(r); break;
        case 0x0601a140: f_0601a140(r); break;
        case 0x0601a152: f_0601a152(r); break;
        case 0x0601a168: f_0601a168(r); break;
        case 0x0601a17a: f_0601a17a(r); break;
        case 0x0601a190: f_0601a190(); break;
        default: sat::fatal("0x0601a090: edge case outside its table");
        }
        r[10] = e + 8;
        --left;
        G<byte>(p + 152) = byte(left);
    } while (left != 0);
    const std::uint32_t first = p + 0x140, end = r[11];
    G<uint>(end) = G<uint>(first).get();
    G<byte>(end + 4) = G<byte>(first + 4).get();
}

// 0x0601a0f4: both ends inside the Y limits: the first kept.
void f_0601a0f4(Ptr<uint> r) {
    copy_entry(r);
    add_count(r[14] + 153, 1);
}

// 0x0601a108: from inside to above: the first kept, the cut at -Y.
void f_0601a108(Ptr<uint> r) {
    copy_entry(r);
    f_0601a194(r, -std::int32_t(r[9].get()));
    add_count(r[14] + 153, 2);
}

// 0x0601a124: from inside to below: the first kept, the cut at Y.
void f_0601a124(Ptr<uint> r) {
    copy_entry(r);
    f_0601a194(r, std::int32_t(r[9].get()));
    add_count(r[14] + 153, 2);
}

// 0x0601a140: from above to inside: the cut at -Y.
void f_0601a140(Ptr<uint> r) {
    f_0601a194(r, -std::int32_t(r[9].get()));
    add_count(r[14] + 153, 1);
}

// 0x0601a152: from above to below: the cuts at -Y and Y.
void f_0601a152(Ptr<uint> r) {
    f_0601a194(r, -std::int32_t(r[9].get()));
    f_0601a194(r, std::int32_t(r[9].get()));
    add_count(r[14] + 153, 2);
}

// 0x0601a168: from below to inside: the cut at Y.
void f_0601a168(Ptr<uint> r) {
    f_0601a194(r, std::int32_t(r[9].get()));
    add_count(r[14] + 153, 1);
}

// 0x0601a17a: from below to above: the cuts at Y and -Y.
void f_0601a17a(Ptr<uint> r) {
    f_0601a194(r, std::int32_t(r[9].get()));
    f_0601a194(r, -std::int32_t(r[9].get()));
    add_count(r[14] + 153, 2);
}

// 0x0601a190: both ends past the same limit (or an impossible pair): nothing.
void f_0601a190() {}

// 0x0601a194: the cut of the edge from entry r10 to the next at Y = `limit` (r3, 0x0601a1bc) into entry r11, with
// its X outcode against r8 (8 right of it, 4 left of -r8).
void f_0601a194(Ptr<uint> r, int limit) {
    const std::uint32_t point = f_0601a1bc(entry_point(r, 0), entry_point(r, 8), limit);
    const std::uint32_t dst = r[11];
    G<uint>(dst) = point;
    const int x = clip::x(point), lx = std::int32_t(r[8].get());
    byte code = 0;
    if (x > lx) code += 8;
    if (x < -lx) code += 4;
    G<byte>(dst + 4) = code;
    r[11] = dst + 8;
}

// 0x0601a1bc: the point where the edge `a` (r1) - `b` (r2) crosses Y = `limit` (r3): from the end with the lesser
// Y, X + (limit - Y) * dX / dY (16-bit products, 32-bit division on the division unit).
uint f_0601a1bc(uint a, uint b, int limit) {
    std::uint32_t lo = a, hi = b;
    if (!(clip::y(hi) >= clip::y(lo))) std::swap(lo, hi);
    const int x1 = clip::x(lo), y1 = clip::y(lo);
    const int dx = x1 - clip::x(hi);
    const int dy = y1 - clip::y(hi);
    const std::int32_t product = std::int32_t(std::int16_t(std::int16_t(limit) - y1)) * std::int16_t(dx);
    const std::int32_t q = sh2::div64(product, dy);
    return (std::uint32_t(q + x1) << 16) | (std::uint32_t(limit) & 0xffff);
}

// 0x0601a200: cut the polygon of +0x140 (+153 points) at the lines X = -r8 and X = r8 as 0x0601a090 (X outcodes,
// bits 2-3; table at 0x0601A238) into +0x180 (+154 points).
void f_0601a200(Ptr<uint> r) {
    const std::uint32_t p = r[14];
    r[10] = p + 0x140;
    r[11] = p + 0x180;
    G<byte>(p + 154) = 0;
    int left = G<byte>(p + 153);
    do {
        const std::uint32_t e = r[10];
        const uint index = (G<byte>(e + 4) & 0xcu) | ((G<byte>(e + 12) & 0xcu) >> 2);
        const std::uint32_t target = 0x0601a226 + std::uint32_t(std::int32_t(G<short>(0x0601a238 + 2 * index).get()));
        switch (target) {
        case 0x0601a258: f_0601a258(r); break;
        case 0x0601a26c: f_0601a26c(r); break;
        case 0x0601a288: f_0601a288(r); break;
        case 0x0601a2a4: f_0601a2a4(r); break;
        case 0x0601a2b6: f_0601a2b6(r); break;
        case 0x0601a2cc: f_0601a2cc(r); break;
        case 0x0601a2de: f_0601a2de(r); break;
        case 0x0601a2f4: f_0601a2f4(); break;
        default: sat::fatal("0x0601a200: edge case outside its table");
        }
        r[10] = e + 8;
        --left;
        G<byte>(p + 153) = byte(left);
    } while (left != 0);
}

// 0x0601a258: both ends inside the X limits: the first kept.
void f_0601a258(Ptr<uint> r) {
    copy_entry(r);
    add_count(r[14] + 154, 1);
}

// 0x0601a26c: from inside to the left: the first kept, the cut at -X.
void f_0601a26c(Ptr<uint> r) {
    copy_entry(r);
    cut_x(r, -std::int32_t(r[8].get()));
    add_count(r[14] + 154, 2);
}

// 0x0601a288: from inside to the right: the first kept, the cut at X.
void f_0601a288(Ptr<uint> r) {
    copy_entry(r);
    cut_x(r, std::int32_t(r[8].get()));
    add_count(r[14] + 154, 2);
}

// 0x0601a2a4: from the left to inside: the cut at -X.
void f_0601a2a4(Ptr<uint> r) {
    cut_x(r, -std::int32_t(r[8].get()));
    add_count(r[14] + 154, 1);
}

// 0x0601a2b6: from the left to the right: the cuts at -X and X.
void f_0601a2b6(Ptr<uint> r) {
    cut_x(r, -std::int32_t(r[8].get()));
    cut_x(r, std::int32_t(r[8].get()));
    add_count(r[14] + 154, 2);
}

// 0x0601a2cc: from the right to inside: the cut at X.
void f_0601a2cc(Ptr<uint> r) {
    cut_x(r, std::int32_t(r[8].get()));
    add_count(r[14] + 154, 1);
}

// 0x0601a2de: from the right to the left: the cuts at X and -X.
void f_0601a2de(Ptr<uint> r) {
    cut_x(r, std::int32_t(r[8].get()));
    cut_x(r, -std::int32_t(r[8].get()));
    add_count(r[14] + 154, 2);
}

// 0x0601a2f4: both ends past the same X limit: nothing.
void f_0601a2f4() {}

// 0x0601a348: write the cut polygon (+0x180, +154 points; table at 0x0601A35C) into the command r[7]: 3 or 4 points
// as one quad, 5 or 6 as two (the second command 32 bytes on, the split by whether vertex r11 was inside, +165),
// 7 or 8 as three; each command's first point on screen (0x06019dac); +155 the command units used. Fewer than 3
// points write nothing (and leave +155 as it was).
void f_0601a348(Ptr<uint> r) {
    const std::uint32_t p = r[14], list = p + 0x180;
    const uint n = G<byte>(p + 154);
    const std::uint32_t target = 0x0601a35a + std::uint32_t(std::int32_t(G<short>(0x0601a35c + 2 * n).get()));
    const auto pt = [&](std::uint32_t i) { return G<uint>(list + 8 * i).get(); };
    const auto put = [&](std::uint32_t a, std::uint32_t b, std::uint32_t c, std::uint32_t d) {
        const std::uint32_t cmd = r[7];
        G<uint>(cmd + 12) = pt(a);
        G<uint>(cmd + 16) = pt(b);
        G<uint>(cmd + 20) = pt(c);
        G<uint>(cmd + 24) = pt(d);
    };
    const bool second_inside = G<byte>(p + 165) == 0;
    switch (target) {
    case 0x0601a370: return;
    case 0x0601a378: put(0, 1, 2, 2); G<byte>(p + 155) = 4; return;
    case 0x0601a390: put(0, 1, 2, 3); G<byte>(p + 155) = 4; return;
    case 0x0601a3a8:
        if (second_inside) put(0, 1, 2, 4);
        else put(0, 1, 3, 4);
        f_06019dac(r);
        split_command(r);
        if (second_inside) put(2, 3, 4, 4);
        else put(1, 2, 3, 3);
        f_06019dac(r);
        G<byte>(p + 155) = 8;
        return;
    case 0x0601a440:
        if (second_inside) put(0, 1, 2, 5);
        else put(0, 1, 4, 5);
        f_06019dac(r);
        split_command(r);
        if (second_inside) put(5, 2, 3, 4);
        else put(1, 2, 3, 4);
        f_06019dac(r);
        G<byte>(p + 155) = 8;
        return;
    case 0x0601a4dc:
    case 0x0601a550:
        put(0, 1, 4, 5);
        f_06019dac(r);
        split_command(r);
        put(1, 2, 3, 4);
        f_06019dac(r);
        split_command(r);
        if (target == 0x0601a4dc) put(0, 5, 6, 6);
        else put(0, 5, 6, 7);
        f_06019dac(r);
        G<byte>(p + 155) = 12;
        return;
    default: sat::fatal("0x0601a348: more cut points than its table");
    }
}

// 0x0601a5c4: a triangle's four points (r10..r12, r13 for pattern 0) into r1..r4 by the pattern `pattern` (r0,
// bits 1-3; table at 0x0601A5F8), as 0x06018d24.
void f_0601a5c4(Ptr<uint> r, uint pattern) {
    const std::uint32_t target = 0x0601a5d0 + std::uint32_t(std::int32_t(G<short>(0x0601a5f8 + (pattern & 0xe)).get()));
    const auto pt = [&](std::int32_t i) { return G<uint>(r[i].get()).get(); };
    const std::uint32_t a = pt(10);
    std::uint32_t b, c, d;
    switch (target) {
    case 0x0601a5d0: b = pt(11); c = pt(12); d = pt(13); break;
    case 0x0601a5d8: b = a; c = pt(11); d = pt(12); break;
    case 0x0601a5e0: b = pt(11); c = b; d = pt(12); break;
    case 0x0601a5e8: b = pt(11); c = pt(12); d = c; break;
    case 0x0601a5f0: b = pt(11); c = pt(12); d = a; break;
    default: sat::fatal("0x0601a5c4: point pattern outside its table");
    }
    r[1] = a;
    r[2] = b;
    r[3] = c;
    r[4] = d;
}

// 0x0601a604: write the points r1..r4 into the command r[7] from the first vertex of r10..r13 without flag bit 2,
// else from the point nearest the centre, mirrored as clip::put_points. The game's distance here is X + |Y| for the
// first point (its abs of X tests and negates r7, the command address, which is positive) and picks the fourth on
// a tie or more, the others on a tie or less.
void f_0601a604(Ptr<uint> r) {
    const std::uint32_t pts[4] = {r[1], r[2], r[3], r[4]};
    const auto flagged = [&](std::int32_t i) { return (G<byte>(r[10 + i].get() + 7) & 4) != 0; };
    int first;
    if (!flagged(0)) first = 0;
    else if (!flagged(1)) first = 1;
    else if (!flagged(2)) first = 2;
    else if (!flagged(3)) first = 3;
    else {
        first = 0;
        int nearest = clip::x(pts[0]) + std::abs(clip::y(pts[0]));
        for (int i = 1; i < 3; ++i) {
            const int d = clip::distance(pts[i]);
            if (!(d > nearest)) {
                first = i;
                nearest = d;
            }
        }
        if (!(nearest > clip::distance(pts[3]))) first = 3;
    }
    clip::put_points(r[7], first, pts);
}

// 0x0601a6ec: this CPU's light vector (+0x50 of its projection block, returned as GBR) = (0, 0, `scale` * 16).
uint f_0601a6ec(int scale) {
    const std::uint32_t light = (hw::on_slave() ? 0x060d1c00u : 0x060d1400u) + 0x50;
    G<int>(light) = 0;
    G<int>(light + 4) = 0;
    G<int>(light + 8) = sh2::fixmul(scale, 0x100000);
    return light;
}

// 0x0601a718: turn this CPU's light vector (+0x50 of its projection block) by the matrix `m` (r4), in place
// (0x0601b9c4 from a copy on the stack).
void f_0601a718(Ptr<int> m) {
    const std::uint32_t light = (hw::on_slave() ? 0x060d1c00u : 0x060d1400u) + 0x50;
    SatStack frame;
    const Ptr<int> copy = frame.alloc<int>(3);
    for (std::int32_t i = 0; i < 3; ++i) copy[i] = G<int>(light + 4 * std::uint32_t(i)).get();
    f_0601b9c4(m, copy, P<int>(light));
}

// 0x0601a750: aim this CPU's light: (0, 0, 16.0) (0x0601a6ec) through this CPU's matrix (0x06017d18, the identity)
// turned about Z by `az`, Y by `ay` and X by `ax` (16-bit angles; r7, r6, r5).
void f_0601a750(int ax, int ay, int az) {
    const std::uint32_t light = f_0601a6ec(0x10000);
    const Ptr<int> m = P<int>(f_06017d18());
    f_06018012(m, az);
    f_06017fc2(m, ay);
    f_06017f76(m, ax);
    const Ptr<int> v = P<int>(light);
    std::int32_t out[3];
    for (std::int32_t row = 0; row < 3; ++row) {
        const Ptr<int> r = m + row * 4;
        out[row] = sh2::mid(std::int64_t(r[0]) * v[0] + std::int64_t(r[1]) * v[1] + std::int64_t(r[2]) * v[2]);
    }
    for (std::int32_t i = 0; i < 3; ++i) v[i] = out[i];
}

// 0x0601a7d4: the VDP1 colour table at 0x25C10000: 32 entries of 8 bytes, entry n holding n * 0x04210421 in both
// longwords (a grey ramp). Returns the next value.
int f_0601a7d4() {
    std::uint32_t v = 0;
    for (std::uint32_t n = 0; n < 32; ++n, v += 0x04210421) {
        G<std::uint32_t>(0x25c10000 + 8 * n) = v;
        G<std::uint32_t>(0x25c10004 + 8 * n) = v;
    }
    return int(v);
}

// 0x0601a7f4: forget what is loaded (object, course and the other two set ids).
undefined4 f_0601a7f4() {
    for (std::uint32_t i = 0; i < 16; i += 4) G<undefined4>(kLoaded + i) = 0;
    return 0;
}

// 0x0601a808: run a relocation list: longwords ended by -1, the low two bits select the action on the address in
// the rest (0: rebase a sprite table, 1 / 2: load a block into VDP1 VRAM at allocation pointer 1 / 2; `base` added).
undefined4 f_0601a808(Ptr<uint> list, int base) {
    for (std::uint32_t p = list.addr;; p += 4) {
        const std::uint32_t entry = G<std::uint32_t>(p);
        if (entry == 0xffffffff) return entry;
        const std::uint32_t address = entry & ~3u;
        switch (entry & 3) {
        case 0: f_0601a836(P<short>(address)); break;
        case 1: f_0601a894(int(address), base); break;
        case 2: f_0601a8c6(int(address), base); break;
        default:  // (no list uses it: the table at 0x0601A830 has three entries)
            call(0x0601a824 + std::uint32_t(std::int32_t(G<short>(0x0601a830 + 2 * (entry & 3)))), address,
                 std::uint32_t(base));
            break;
        }
    }
}

// 0x0601a836: rebase a sprite table (count at +0, the allocation it was based on at +4/+6, then 8-byte entries
// whose words +4 and +2 are VRAM addresses / colour offsets): undo the old base if any, add the current allocation
// pointers (0x060D0048 / 0x060D004A).
int f_0601a836(Ptr<short> param_1) {
    const std::uint32_t t = param_1.addr;
    const short count = G<short>(t);
    if (G<std::uint32_t>(t + 4) != 0) {
        const short old_a = G<short>(t + 4), old_b = G<short>(t + 6);
        G<std::uint32_t>(t + 4) = 0;
        std::uint32_t e = t + 8;
        for (short n = count; n != 0; --n, e += 8) {
            G<short>(e + 4) = short(G<short>(e + 4) - old_a);
            G<short>(e + 2) = short(G<short>(e + 2) - old_b);
        }
    }
    const short a = G<short>(kVramNext), b = G<short>(kVramNext + 2);
    G<short>(t + 4) = a;
    G<short>(t + 6) = b;
    std::uint32_t e = t + 8;
    int v = 0;
    for (short n = count; n != 0; --n, e += 8) {
        G<short>(e + 4) = short(G<short>(e + 4) + a);
        v = short(G<short>(e + 2) + b);
        G<short>(e + 2) = short(v);
    }
    return v;
}

// 0x0601a894: load a block into VDP1 VRAM at allocation pointer 1 (0x060D0048).
uint f_0601a894(int param_1, int param_2) { return load_vram_block(std::uint32_t(param_1), param_2, kVramNext); }

// 0x0601a8c6: load a block into VDP1 VRAM at allocation pointer 2 (0x060D004A).
uint f_0601a8c6(int param_1, int param_2) { return load_vram_block(std::uint32_t(param_1), param_2, kVramNext + 2); }

// 0x0601a8f8: the course graphics set (ids at 0x0601A970, file lists 0x0601A998).
int f_0601a8f8() { return load_course_set(0x0601a970, 0x0601a998, 0x0601a950, 0x0601a960); }

// 0x0601aa18: the course graphics set of the other mode (ids at 0x0601AA90, file lists 0x0601AAEC).
int f_0601aa18() { return load_course_set(0x0601aa90, 0x0601aaec, 0x0601aa70, 0x0601aa80); }

// 0x0601ab6c: load the graphics for the mode in 0x060AA860: mode 10 its own set and 0x0601ac18; otherwise the
// object set, the course set and the animals (0x0601ad14).
undefined4 f_0601ab6c() {
    if (G<short>(0x060aa860) != 10) {
        f_0601aba2();
        f_0601a8f8();
        return undefined4(f_0601ad14());
    }
    f_0601aa18();
    return f_0601ac18();
}

// 0x0601aba2: load the object set ("OBJ ") once: OBJECT.MAD (file list 0x0601ABFC) or from the cartridge, then
// place it (relocation list 0x0601AF8C) from VRAM allocation 0x3000 / 0x2100.
int f_0601aba2() {
    const int old = G<int>(kLoaded);
    G<int>(kLoaded) = 0x4f424a20;
    if (old == 0x4f424a20) return old;
    if (from_disc()) {
        f_0600f550(0x0601abfc);
        G<undefined4>(kVramNext) = 0x30002100;
        return int(f_0601a808(P<uint>(0x0601af8c), int(0xfdee0000)));
    }
    f_0601d644(0x02300000, 0x060f0000, 0x4000);
    G<undefined4>(kVramNext) = 0x30002100;
    return int(f_0601a808(P<uint>(0x0601af8c), 0));
}

// 0x0601add8: load the menu set ("SELE") once: SELECT.MAD (file list 0x0601AE30) or 0x14000 longwords from the
// cartridge at 0x02900000 to 0x06048000, then place it (relocation list 0x0601B00C) from VRAM allocation
// 0x7600 / 0x2A00.
int f_0601add8() {
    const int old = G<int>(kLoaded + 4);  // the course set's slot
    G<int>(kLoaded + 4) = 0x53454c45;
    if (old == 0x53454c45) return old;
    if (from_disc()) {
        f_0600f550(0x0601ae30);
        G<undefined4>(kVramNext) = 0x76002a00;
        return int(f_0601a808(P<uint>(0x0601b00c), int(0xfd8b0000)));
    }
    f_0601d644(0x02900000, 0x06048000, 0x14000);
    G<undefined4>(kVramNext) = 0x76002a00;
    return int(f_0601a808(P<uint>(0x0601b00c), 0));
}

// 0x0601ae4c: load the ending set ("END ") into the course set's slot once: the file list at 0x0601AF70 or 0x8000
// longwords from the cartridge at 0x02990000 to 0x06048000, then place it (relocation list 0x0601B064) from VRAM
// allocation 0x7600 / 0x2A00.
int f_0601ae4c() {
    const int old = G<int>(kLoaded + 4);
    G<int>(kLoaded + 4) = 0x454e4420;
    if (old == 0x454e4420) return old;
    if (from_disc()) {
        f_0600f550(0x0601af70);
        G<undefined4>(kVramNext) = 0x76002a00;
        return int(f_0601a808(P<uint>(0x0601b064), int(0xfd850000)));
    }
    f_0601d644(0x02990000, 0x06048000, 0x8000);
    G<undefined4>(kVramNext) = 0x76002a00;
    return int(f_0601a808(P<uint>(0x0601b064), 0));
}

// 0x0601ac18: load the object set of mode 10 ("OBJ2", always): OBJECT2.MAD (file list 0x0601AC90) or from the
// cartridge, then place it (relocation lists 0x0601ACAC and 0x0601ACEC).
undefined4 f_0601ac18() {
    G<int>(kLoaded) = 0x4f424a32;
    if (!from_disc()) {
        f_0601d644(0x02300000, 0x060f0000, 0x4000);
        f_0601d644(0x02e80000, 0x06098000, 0x2000);
        G<undefined4>(kVramNext) = 0x30002100;
        f_0601a808(P<uint>(0x0601acac), 0);
        return f_0601a808(P<uint>(0x0601acec), 0);
    }
    f_0600f550(0x0601ac90);
    G<undefined4>(kVramNext) = 0x30002100;
    f_0601a808(P<uint>(0x0601acac), int(0xfdee0000));
    return f_0601a808(P<uint>(0x0601acec), int(0xfd3a0000));
}

// 0x0601ad14: on the first course (0x060AA87E == 0), load the animals: ANIMAL2.MAD (file list 0x0601AD68) or from
// the cartridge, then place them (relocation list 0x0601AFFC) from VRAM allocation 0xF800 / 0x2EC0.
int f_0601ad14() {
    const int course = G<short>(0x060aa87e);
    if (course != 0) return course;
    if (from_disc()) {
        f_0600f550(0x0601ad68);
        G<undefined4>(kVramNext) = 0xf8002ec0;
        return int(f_0601a808(P<uint>(0x0601affc), int(0xfde68000)));
    }
    f_0601d644(0x02390000, 0x06098000, 0x2000);
    G<undefined4>(kVramNext) = 0xf8002ec0;
    return int(f_0601a808(P<uint>(0x0601affc), 0));
}

// 0x0601ad84: load the name-entry set ("NAME") into the course set's slot once: from the disc (file list
// 0x0601ADBC, 0x0600f550) or 0x2800 longwords from the cartridge at 0x02380000 to 0x06048000.
int f_0601ad84() {
    const int old = G<int>(kLoaded + 4);
    G<int>(kLoaded + 4) = 0x4e414d45;
    if (old == 0x4e414d45) return old;
    if (from_disc()) return f_0600f550(0x0601adbc);
    return int(f_0601d644(0x02380000, 0x06048000, 0x2800));
}

}  // namespace stratos::game
