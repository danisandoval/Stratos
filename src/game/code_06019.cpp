// Ported functions at 0x06019000-0x06019FFF: the polygon renderer's middle: gouraud entries and light levels, the
// near-plane clipping of quads and triangles, the vertex transforms (plain, with the screen offset, with clip
// flags), the vertex light, the models drawn in colour and the sprites, and the front half of the 2D clipper (its
// back half is in code_0601a.cpp). The shared register block `r` and the
// projection block are described in code_06018.cpp.
#include <algorithm>
#include <climits>

#include "game/clip.h"
#include "game/fixed.h"
#include "game/functions.h"
#include "game/hw.h"
#include "game/wide.h"

namespace stratos::game {

namespace {

constexpr std::uint32_t kMasterBlock = 0x060d1400, kSlaveBlock = 0x060d1c00;

bool commands_left(std::uint32_t p) { return G<ushort>(p + 136) < G<ushort>(p + 138); }

// The two clipped vertices a near-plane handler builds in the projection block (16-byte entries at +96 and +112).
std::uint32_t cut_a(Ptr<uint> r) { return r[14] + 96; }
std::uint32_t cut_b(Ptr<uint> r) { return r[14] + 112; }

// The point on the edge from vertex `behind` to vertex `front` where it crosses the near plane, into `out`
// (0x0601947c).
void cut(Ptr<uint> r, std::uint32_t behind, std::uint32_t front, std::uint32_t out) {
    f_0601947c(r[14], behind, front, out);
}

// The pattern bits (1-3) of the high byte of +128 for the triangle a handler draws next: 0 (as given) or 3 (the
// third point doubled).
void set_pattern(Ptr<uint> r, byte bits) {
    const std::uint32_t a = r[14] + 128;
    G<byte>(a) = byte((G<byte>(a) & 0xf1) | bits);
}

void set_vertices(Ptr<uint> r, std::uint32_t a, std::uint32_t b, std::uint32_t c, std::uint32_t d) {
    r[10] = a;
    r[11] = b;
    r[12] = c;
    r[13] = d;
}

// A quad, then a triangle, as the handlers draw a quad with one vertex behind the near plane.
void quad_then_triangle(Ptr<uint> r, const std::uint32_t q[4], const std::uint32_t t[3]) {
    set_vertices(r, q[0], q[1], q[2], q[3]);
    f_06018cac(r);
    r[10] = t[0];
    r[11] = t[1];
    r[12] = t[2];
    set_pattern(r, 6);
    f_06018ce8(r);
}

// The model's vertex transform: each vertex (three words at model +4) by the loaded matrix (+0x200, rows of
// rotation and translation); its depth (flags cleared) at +4 of its 16-byte entry in the vertex buffer (+28), +2
// when it is nearer than the near plane, else its screen point (focal length / depth on the division unit) at +0,
// with the screen offset `offset` (X high, Y low) added.
void transform(std::uint32_t p, std::uint32_t model, bool with_offset) {
    std::uint32_t src = G<uint>(model + 4);
    int count = G<short>(model);
    std::uint32_t v = G<uint>(p + 28);
    const int near_plane = G<int>(p);
    const int focal = G<short>(p + 140);
    const std::uint32_t mx = p + 0x200, my = p + 0x210, mz = p + 0x220;
    do {
        const std::int64_t x = G<short>(src), y = G<short>(src + 2), z = G<short>(src + 4);
        src += 6;
        const auto row = [&](std::uint32_t m) {
            return sh2::mid(G<int>(m) * x + G<int>(m + 4) * y + G<int>(m + 8) * z) + G<int>(m + 12);
        };
        const std::int32_t zc = row(mz);
        const std::int32_t xc = row(mx);
        const std::int32_t yc = row(my);
        const std::int32_t zm = std::int32_t(std::uint32_t(zc) & 0xffffff00u);
        wide::vertex(v, xc, yc, zc);
        if (near_plane > zm) {
            G<int>(v + 4) = zm + 2;
        } else {
            G<int>(v + 4) = zm;
            const std::int32_t q = sh2::div64(std::int64_t(focal) << 32, zc);
            short sx = short(sh2::mul_high(q, xc)), sy = short(sh2::mul_high(q, -yc));
            if (with_offset) {
                sx = short(sx + G<short>(p + 160));
                sy = short(sy + G<short>(p + 162));
            }
            G<short>(v) = sx;
            G<short>(v + 2) = sy;
        }
        v += 16;
    } while (--count != 0);
}

// The sprite transforms 0x060198cc / 0x06019994: each vertex (X, Y words of model +4) at the depth of the matrix's
// origin (+44 of the matrix at +44). With `scale_x`, X is the 16.16 product of `scale` and the word and Y the word
// shifted up 6 bits; else X is shifted up 6 bits and Y the product of `scale` and the word shifted up 6 bits.
void sprite_transform(std::uint32_t p, std::uint32_t model, std::int32_t scale, bool scale_x) {
    std::uint32_t src = G<uint>(model + 4);
    int count = G<short>(model);
    std::uint32_t v = G<uint>(p + 28);
    const int near_plane = G<int>(p);
    const int focal = G<short>(p + 140);
    const std::uint32_t m = G<uint>(p + 44);
    do {
        const std::int32_t wx = G<short>(src), wy = G<short>(src + 2);
        src += 6;
        const std::int32_t x6 = std::int32_t(std::uint32_t(wx) << 6), y6 = std::int32_t(std::uint32_t(wy) << 6);
        const std::int32_t zc = G<int>(m + 44);
        const std::int32_t zm = std::int32_t(std::uint32_t(zc) & 0xffffff00u);
        const std::int32_t xc = (scale_x ? sh2::mid(std::int64_t(scale) * wx) : x6) + G<int>(m + 12);
        const std::int32_t yc = (scale_x ? y6 : sh2::mid(std::int64_t(scale) * y6)) + G<int>(m + 28);
        wide::vertex(v, xc, yc, zc);
        if (near_plane > zm) {
            G<int>(v + 4) = zm + 2;
        } else {
            G<int>(v + 4) = zm;
            const std::int32_t q = sh2::div64(std::int64_t(focal) << 32, zc);
            G<short>(v) = short(sh2::mul_high(q, xc));
            G<short>(v + 2) = short(sh2::mul_high(q, -yc));
        }
        v += 16;
    } while (--count != 0);
}

// The start of the sprite entries 0x06019870 / 0x06019936: this CPU's projection block with the matrix `m` and the
// model, 4 vertices and 1 polygon counted, its texture table; returns the block.
std::uint32_t start_sprite(Ptr<int> m, std::uint32_t model) {
    wide::model_start(false, model);
    wide::sprite_model();
    const std::uint32_t p = hw::on_slave() ? kSlaveBlock : kMasterBlock;
    G<uint>(p + 44) = m.addr;
    G<uint>(p + 48) = model;
    G<ushort>(p + 168) = ushort(G<ushort>(p + 168) + 4);
    G<ushort>(p + 170) = ushort(G<ushort>(p + 170) + 1);
    G<uint>(p + 40) = G<uint>(model + 12) + 8;
    return p;
}

// The single polygon of a sprite model: its attributes and colour (one longword at +128), queued as a quad.
void sprite_polygon(Ptr<uint> r, std::uint32_t p) {
    r[14] = p;
    std::uint32_t s = G<uint>(G<uint>(p + 48) + 8);
    if (!commands_left(p)) return;
    G<uint>(p + 128) = G<uint>(s).get();
    r[8] = s + 4;
    f_06018b16(r);
}

}  // namespace

// 0x0601903a: the polygon's gouraud entry: the next one of the block (+144, counted up) in the command (r[7] +28),
// its four colours from the vertices' light colours (+8) by the pattern in the high byte of +128 (table at
// 0x060190A8, as 0x06018d24).
void f_0601903a(Ptr<uint> r) {
    const std::uint32_t p = r[14];
    const ushort index = G<ushort>(p + 144);
    G<ushort>(r[7].get() + 28) = index;
    G<ushort>(p + 144) = ushort(index + 1);
    const std::uint32_t g = 0x060c0000 + std::uint32_t(index) * 8;
    const ushort a = G<ushort>(r[10].get() + 8), b = G<ushort>(r[11].get() + 8), c = G<ushort>(r[12].get() + 8),
                 d = G<ushort>(r[13].get() + 8);
    const std::uint32_t target = 0x0601905a + std::uint32_t(G<short>(0x060190a8 + (G<byte>(p + 128) & 0xe)).get());
    ushort col[4];
    switch (target) {
    case 0x0601905a: col[0] = a; col[1] = b; col[2] = c; col[3] = d; break;
    case 0x0601906a: col[0] = a; col[1] = a; col[2] = b; col[3] = c; break;
    case 0x06019078: col[0] = a; col[1] = b; col[2] = b; col[3] = c; break;
    case 0x06019086: col[0] = a; col[1] = b; col[2] = c; col[3] = c; break;
    case 0x06019094: col[0] = a; col[1] = b; col[2] = c; col[3] = a; break;
    default: sat::fatal("0x0601903a: colour pattern outside its table");
    }
    for (std::uint32_t i = 0; i < 4; ++i) G<ushort>(g + 2 * i) = col[i];
}

// 0x060190b4: the light level of the polygon's normal (+64..+72) turned by the matrix `m` (r4; rotation rows, 16.16
// products) against the light vector (+80..+88): the high longword of the 64-bit sum, held to -16..15 (r1).
int f_060190b4(uint block, Ptr<int> m) {
    const std::int64_t n0 = G<int>(block + 64), n1 = G<int>(block + 68), n2 = G<int>(block + 72);
    const std::int32_t z = sh2::mid(std::int64_t(m[8].get()) * n0 + std::int64_t(m[9].get()) * n1 +
                                    std::int64_t(m[10].get()) * n2);
    const std::int32_t y = sh2::mid(std::int64_t(m[4].get()) * n0 + std::int64_t(m[5].get()) * n1 +
                                    std::int64_t(m[6].get()) * n2);
    const std::int32_t x = sh2::mid(std::int64_t(m[0].get()) * n0 + std::int64_t(m[1].get()) * n1 +
                                    std::int64_t(m[2].get()) * n2);
    const std::int64_t sum = std::int64_t(x) * G<int>(block + 80) + std::int64_t(y) * G<int>(block + 84) +
                             std::int64_t(z) * G<int>(block + 88);
    const std::int32_t level = std::int32_t(std::uint64_t(sum) >> 32);
    if (level < -16) return -16;
    if (level > 15) return 15;
    return level;
}

// 0x06019118: near-plane handler, quad with r10 behind: cut r10-r11 (A) and r10-r13 (B); the quad from the cut
// nearer the far side, the triangle filling the rest.
void f_06019118(Ptr<uint> r) {
    const std::uint32_t v0 = r[10], v1 = r[11], v2 = r[12], v3 = r[13], a = cut_a(r), b = cut_b(r);
    cut(r, v0, v1, a);
    cut(r, v0, v3, b);
    if (!(G<int>(v3 + 4) > G<int>(v1 + 4))) {
        const std::uint32_t q[4] = {a, v1, v2, v3}, t[3] = {b, a, v3};
        quad_then_triangle(r, q, t);
    } else {
        const std::uint32_t q[4] = {b, v1, v2, v3}, t[3] = {a, v1, b};
        quad_then_triangle(r, q, t);
    }
}

// 0x0601916c: quad with r11 behind: cut r11-r12 (A), r11-r10 (B).
void f_0601916c(Ptr<uint> r) {
    const std::uint32_t v0 = r[10], v1 = r[11], v2 = r[12], v3 = r[13], a = cut_a(r), b = cut_b(r);
    cut(r, v1, v2, a);
    cut(r, v1, v0, b);
    if (!(G<int>(v0 + 4) > G<int>(v2 + 4))) {
        const std::uint32_t q[4] = {v0, a, v2, v3}, t[3] = {v0, b, a};
        quad_then_triangle(r, q, t);
    } else {
        const std::uint32_t q[4] = {v0, b, v2, v3}, t[3] = {b, a, v2};
        quad_then_triangle(r, q, t);
    }
}

// 0x060191c0: quad with r10 and r11 behind: cut r11-r12 (A), r10-r13 (B); the quad B, A, r12, r13.
void f_060191c0(Ptr<uint> r) {
    const std::uint32_t v0 = r[10], v1 = r[11], v2 = r[12], v3 = r[13], a = cut_a(r), b = cut_b(r);
    cut(r, v1, v2, a);
    cut(r, v0, v3, b);
    set_vertices(r, b, a, v2, v3);
    f_06018cac(r);
}

// 0x060191e0: quad with r12 behind: cut r12-r13 (A), r12-r11 (B).
void f_060191e0(Ptr<uint> r) {
    const std::uint32_t v0 = r[10], v1 = r[11], v2 = r[12], v3 = r[13], a = cut_a(r), b = cut_b(r);
    cut(r, v2, v3, a);
    cut(r, v2, v1, b);
    if (!(G<int>(v1 + 4) > G<int>(v3 + 4))) {
        const std::uint32_t q[4] = {v0, v1, a, v3}, t[3] = {v1, b, a};
        quad_then_triangle(r, q, t);
    } else {
        const std::uint32_t q[4] = {v0, v1, b, v3}, t[3] = {v3, b, a};
        quad_then_triangle(r, q, t);
    }
}

// 0x06019238: quad with r11 and r12 behind: cut r12-r13 (A), r11-r10 (B); the quad r10, B, A, r13.
void f_06019238(Ptr<uint> r) {
    const std::uint32_t v0 = r[10], v1 = r[11], v2 = r[12], v3 = r[13], a = cut_a(r), b = cut_b(r);
    cut(r, v2, v3, a);
    cut(r, v1, v0, b);
    set_vertices(r, v0, b, a, v3);
    f_06018cac(r);
}

// 0x06019258: quad with only r13 in front: cut r12-r13 (A), r10-r13 (B); the triangle A, r13, B.
void f_06019258(Ptr<uint> r) {
    const std::uint32_t v0 = r[10], v2 = r[12], v3 = r[13], a = cut_a(r), b = cut_b(r);
    cut(r, v2, v3, a);
    cut(r, v0, v3, b);
    r[10] = a;
    r[11] = v3;
    r[12] = b;
    set_pattern(r, 6);
    f_06018ce8(r);
}

// 0x06019284: quad with r13 behind: cut r13-r10 (A), r13-r12 (B).
void f_06019284(Ptr<uint> r) {
    const std::uint32_t v0 = r[10], v1 = r[11], v2 = r[12], v3 = r[13], a = cut_a(r), b = cut_b(r);
    cut(r, v3, v0, a);
    cut(r, v3, v2, b);
    if (!(G<int>(v2 + 4) > G<int>(v0 + 4))) {
        const std::uint32_t q[4] = {v0, v1, v2, a}, t[3] = {a, v2, b};
        quad_then_triangle(r, q, t);
    } else {
        const std::uint32_t q[4] = {v0, v1, v2, b}, t[3] = {v0, b, a};
        quad_then_triangle(r, q, t);
    }
}

// 0x060192d8: quad with r10 and r13 behind: cut r10-r11 (A), r13-r12 (B); the quad A, r11, r12, B.
void f_060192d8(Ptr<uint> r) {
    const std::uint32_t v0 = r[10], v1 = r[11], v2 = r[12], v3 = r[13], a = cut_a(r), b = cut_b(r);
    cut(r, v0, v1, a);
    cut(r, v3, v2, b);
    set_vertices(r, a, v1, v2, b);
    f_06018cac(r);
}

// 0x060192f8: quad with only r12 in front: cut r11-r12 (A), r13-r12 (B); the triangle A, r12, B.
void f_060192f8(Ptr<uint> r) {
    const std::uint32_t v1 = r[11], v2 = r[12], v3 = r[13], a = cut_a(r), b = cut_b(r);
    cut(r, v1, v2, a);
    cut(r, v3, v2, b);
    r[10] = a;
    r[11] = v2;
    r[12] = b;
    set_pattern(r, 6);
    f_06018ce8(r);
}

// 0x06019324: quad with r12 and r13 behind: cut r13-r10 (A), r12-r11 (B); the quad r10, r11, B, A.
void f_06019324(Ptr<uint> r) {
    const std::uint32_t v0 = r[10], v1 = r[11], v2 = r[12], v3 = r[13], a = cut_a(r), b = cut_b(r);
    cut(r, v3, v0, a);
    cut(r, v2, v1, b);
    set_vertices(r, v0, v1, b, a);
    f_06018cac(r);
}

// 0x06019344: quad with only r11 in front: cut r10-r11 (A), r12-r11 (B); the triangle A, r11, B.
void f_06019344(Ptr<uint> r) {
    const std::uint32_t v0 = r[10], v1 = r[11], v2 = r[12], a = cut_a(r), b = cut_b(r);
    cut(r, v0, v1, a);
    cut(r, v2, v1, b);
    r[10] = a;
    r[12] = b;
    set_pattern(r, 6);
    f_06018ce8(r);
}

// 0x0601936c: quad with only r10 in front: cut r13-r10 (A), r11-r10 (B); the triangle r10, B, A.
void f_0601936c(Ptr<uint> r) {
    const std::uint32_t v0 = r[10], v1 = r[11], v3 = r[13], a = cut_a(r), b = cut_b(r);
    cut(r, v3, v0, a);
    cut(r, v1, v0, b);
    r[11] = b;
    r[12] = a;
    set_pattern(r, 6);
    f_06018ce8(r);
}

// 0x06019394: triangle with r10 behind: cut r10-r11 (A), r10-r12 (B); the quad A, r11, r12, B (pattern 0).
void f_06019394(Ptr<uint> r) {
    const std::uint32_t v0 = r[10], v1 = r[11], v2 = r[12], a = cut_a(r), b = cut_b(r);
    cut(r, v0, v1, a);
    cut(r, v0, v2, b);
    r[10] = a;
    r[13] = b;
    set_pattern(r, 0);
    f_06018cac(r);
}

// 0x060193bc: triangle with r11 behind: cut r11-r12 (A), r11-r10 (B); the quad r10, B, A, r12.
void f_060193bc(Ptr<uint> r) {
    const std::uint32_t v0 = r[10], v1 = r[11], v2 = r[12], a = cut_a(r), b = cut_b(r);
    cut(r, v1, v2, a);
    cut(r, v1, v0, b);
    r[13] = v2;
    r[11] = b;
    r[12] = a;
    set_pattern(r, 0);
    f_06018cac(r);
}

// 0x060193e4: triangle with only r12 in front: cut r11-r12 (A), r10-r12 (B); the triangle B, A, r12.
void f_060193e4(Ptr<uint> r) {
    const std::uint32_t v0 = r[10], v1 = r[11], v2 = r[12], a = cut_a(r), b = cut_b(r);
    cut(r, v1, v2, a);
    cut(r, v0, v2, b);
    r[10] = b;
    r[11] = a;
    set_pattern(r, 6);
    f_06018ce8(r);
}

// 0x0601940c: triangle with r12 behind: cut r12-r10 (A), r12-r11 (B); the quad r10, r11, B, A.
void f_0601940c(Ptr<uint> r) {
    const std::uint32_t v0 = r[10], v1 = r[11], v2 = r[12], a = cut_a(r), b = cut_b(r);
    cut(r, v2, v0, a);
    cut(r, v2, v1, b);
    r[12] = b;
    r[13] = a;
    set_pattern(r, 0);
    f_06018cac(r);
}

// 0x06019434: triangle with only r11 in front: cut r10-r11 (A), r12-r11 (B); the triangle A, r11, B.
void f_06019434(Ptr<uint> r) {
    const std::uint32_t v0 = r[10], v1 = r[11], v2 = r[12], a = cut_a(r), b = cut_b(r);
    cut(r, v0, v1, a);
    cut(r, v2, v1, b);
    r[10] = a;
    r[12] = b;
    set_pattern(r, 6);
    f_06018ce8(r);
}

// 0x0601945c: triangle with only r10 in front: cut r12-r10 (A), r11-r10 (B); the triangle r10, B, A (pattern as
// given).
void f_0601945c(Ptr<uint> r) {
    const std::uint32_t v0 = r[10], v1 = r[11], v2 = r[12], a = cut_a(r), b = cut_b(r);
    cut(r, v2, v0, a);
    cut(r, v1, v0, b);
    r[11] = b;
    r[12] = a;
    f_06018ce8(r);
}

// 0x0601947c: the point where the edge from `behind` (r1) to `front` (r2) crosses the near plane, into the vertex
// `out` (r3): its depth the near plane, its camera X and Y (+8/+12) interpolated by (near - front depth) / (front -
// behind depth) on the division unit, projected with the block's scale (+12); flag bit 2 when off screen.
void f_0601947c(uint block, uint behind, uint front, uint out) {
    const std::int32_t divisor =
        std::int32_t((std::uint32_t(G<int>(front + 4)) - std::uint32_t(G<int>(behind + 4))) & 0xffffff00u);
    const std::int32_t near_plane = G<int>(block);
    G<int>(out + 4) = near_plane;
    const std::int32_t span =
        std::int32_t((std::uint32_t(near_plane) - std::uint32_t(G<int>(front + 4))) & 0xffffff00u);
    const std::int32_t t = sh2::div64(sh2::widen(span), divisor);
    const auto along = [&](std::uint32_t at) {
        const std::int32_t d = std::int32_t(std::uint32_t(G<int>(front + at)) - std::uint32_t(G<int>(behind + at)));
        return std::int32_t(std::uint32_t(sh2::mid(std::int64_t(t) * d)) + std::uint32_t(G<int>(front + at)));
    };
    const std::int32_t x = along(8);
    const std::int32_t y = along(12);
    wide::vertex(out, x, y, near_plane);
    const std::int32_t scale = G<int>(block + 12);
    const std::int32_t sx = sh2::mul_high(scale, x), sy = sh2::mul_high(scale, -y);
    G<short>(out) = short(sx);
    G<short>(out + 2) = short(sy);
    const int hx = G<short>(block + 24), hy = G<short>(block + 26);
    if (sx > hx || sx < -hx || sy > hy || sy < -hy) G<byte>(out + 7) = byte(G<byte>(out + 7) | 4);
}

// 0x060194fc: the vertex transform of the model `model` (r1) on the block `block` (r14): screen points.
void f_060194fc(uint block, uint model) { transform(block, model, false); }

// 0x06019590: as 0x060194fc with the screen offset (+160 X, +162 Y) added.
void f_06019590(uint block, uint model) { transform(block, model, true); }

// 0x06019634: the vertex transform with clip flags: as 0x060194fc, also the camera X and Y at +8/+12; a vertex
// within 8.0 in depth whose X or Y passes the XY limit (+8) gets flag bit 0 (far outside) and nothing more; one
// nearer than the near plane bit 1; else its screen point (X high word, Y low) and bit 2 when it is off the screen
// (half extents +24 X, +26 Y).
void f_06019634(uint block, uint model) {
    const std::uint32_t p = block;
    std::uint32_t src = G<uint>(model + 4);
    int count = G<short>(model);
    std::uint32_t v = G<uint>(p + 28);
    const int near_plane = G<int>(p);
    const int focal = G<short>(p + 140);
    const std::uint32_t mx = p + 0x200, my = p + 0x210, mz = p + 0x220;
    do {
        const std::int64_t x = G<short>(src), y = G<short>(src + 2), z = G<short>(src + 4);
        src += 6;
        const auto row = [&](std::uint32_t m) {
            return sh2::mid(G<int>(m) * x + G<int>(m + 4) * y + G<int>(m + 8) * z) + G<int>(m + 12);
        };
        const std::int32_t zc = row(mz);
        const std::int32_t zm = std::int32_t(std::uint32_t(zc) & 0xffffff00u);
        G<int>(v + 4) = zm;
        const std::int32_t xc = row(mx);
        G<int>(v + 8) = xc;
        const std::int32_t yc = row(my);
        G<int>(v + 12) = yc;
        wide::vertex(v, xc, yc, zc);
        const int limit = G<int>(p + 8);
        if (!(zm > 0x80000) && (xc > limit || yc > limit || -limit > xc || -limit > yc)) {
            G<int>(v + 4) = zm + 1;
        } else if (near_plane > zm) {
            G<int>(v + 4) = zm + 2;
        } else {
            const std::int32_t q = sh2::div64(std::int64_t(focal) << 32, zc);
            const std::int32_t sx = sh2::mul_high(q, xc), sy = sh2::mul_high(q, -yc);
            G<uint>(v) = (std::uint32_t(sx) << 16) | (std::uint32_t(sy) & 0xffff);
            const int hx = G<short>(p + 24), hy = G<short>(p + 26);
            if (sx > hx || -hx > sx || sy > hy || -hy > sy) G<int>(v + 4) = G<int>(v + 4) + 4;
        }
        v += 16;
    } while (--count != 0);
}

// 0x06019718: the vertex light of the model `model` (r1) when it has vertex normals (+16 positive): each vertex's
// normal (0x06018be0) lit (0x060190b4) and its colour from the table at 0x0601976C at +8 of its entry.
void f_06019718(uint block, uint model) {
    const std::int32_t normals = G<int>(model + 16);
    if (!(normals > 0)) return;
    SatStack frame;
    const Ptr<uint> r = frame.alloc<uint>(16);
    r[14] = block;
    r[8] = std::uint32_t(normals);
    int count = G<short>(model);
    std::uint32_t v = G<uint>(block + 28);
    do {
        f_06018be0(r);
        const int level = f_060190b4(block, P<int>(G<uint>(block + 44).get()));
        G<ushort>(v + 8) = G<ushort>(0x0601976c + std::uint32_t(level * 2)).get();
        v += 16;
    } while (--count != 0);
}

// 0x0601978c: draw the model `model` (r5) with the matrix `m` (r4) in the colour `colour` (r6, +130 with bit 15):
// transform (0x060194fc), vertex light, then each polygon (its own colour skipped) queued in the next free bucket
// (quads 0x060197f8, triangles 0x06019836) while commands and polygons (+142) are left.
void f_0601978c(Ptr<int> m, uint model, uint colour) {
    wide::model_start(false, model);
    SatStack frame;
    const Ptr<uint> r = frame.alloc<uint>(16);
    const std::uint32_t p = f_06018a7c(m, model);
    r[14] = p;
    G<ushort>(p + 130) = ushort(colour | 0x8000);
    if (!commands_left(p)) return;
    f_060194fc(p, model);
    f_06019718(p, G<uint>(p + 48));
    r[8] = G<uint>(G<uint>(p + 48) + 8);
    for (;;) {
        if (!commands_left(p)) return;
        const ushort attr = G<ushort>(r[8].get());
        G<ushort>(p + 128) = attr;
        r[8] = r[8].get() + 4;
        if (attr & 1) f_06019836(r);
        else f_060197f8(r);
        const ushort left = ushort(G<ushort>(p + 142) - 1);
        G<ushort>(p + 142) = left;
        if (left == 0) return;
    }
}

// 0x060197f8: queue a quad as 0x06018b16, its screen points by +128's pattern (0x06018d24), in the next bucket with
// room (0x06018ef8).
void f_060197f8(Ptr<uint> r) {
    const std::uint32_t p = r[14];
    f_06018bac(r, G<uint>(p + 28));
    const std::uint32_t flags =
        G<uint>(r[10].get() + 4) | G<uint>(r[11].get() + 4) | G<uint>(r[12].get() + 4) | G<uint>(r[13].get() + 4);
    if (flags & 2) return;
    if ((G<ushort>(p + 128) & 0x10) && f_06018d84(r)) return;
    f_06018f34(r, G<ushort>(p + 136));
    f_06018d24(r, G<byte>(p + 128));
    f_06018ef8(r, G<ushort>(p + 136), f_06018dec(r, G<ushort>(p + 128)));
    wide::plain_queued(r);
    G<ushort>(p + 136) = ushort(G<ushort>(p + 136) + 4);
}

// 0x06019836: as 0x060197f8 for a triangle (vertices 0x06018bc8, depth 0x06018e54).
void f_06019836(Ptr<uint> r) {
    const std::uint32_t p = r[14];
    f_06018bc8(r, G<uint>(p + 28));
    const std::uint32_t flags = G<uint>(r[10].get() + 4) | G<uint>(r[11].get() + 4) | G<uint>(r[12].get() + 4);
    if (flags & 2) return;
    if ((G<ushort>(p + 128) & 0x10) && f_06018d84(r)) return;
    f_06018f34(r, G<ushort>(p + 136));
    f_06018d24(r, G<byte>(p + 128));
    f_06018ef8(r, G<ushort>(p + 136), f_06018e54(r, G<ushort>(p + 128)));
    wide::plain_queued(r);
    G<ushort>(p + 136) = ushort(G<ushort>(p + 136) + 4);
}

// 0x06019870: draw the sprite model `model` (r5) at the origin of the matrix `m` (r4) widened by `size` (r6;
// 0x060198cc), its one polygon queued as a quad (0x06018b16).
void f_06019870(Ptr<int> m, uint model, int size) {
    SatStack frame;
    const Ptr<uint> r = frame.alloc<uint>(16);
    const std::uint32_t p = start_sprite(m, model);
    if (!commands_left(p)) return;
    f_060198cc(p, model, size);
    sprite_polygon(r, p);
}

// 0x060198cc: the sprite transform with X scaled by `size` (r6, shifted up 22 bits; negated when 0x06018db4 patched
// the instruction at 0x060198CE to neg) and Y shifted up 6 bits.
void f_060198cc(uint block, uint model, int size) {
    const ushort op = G<ushort>(0x060198ce);
    std::int32_t s = size;
    if (op == 0x686b) s = -size;
    else if (op != 0x6863) sat::fatal("0x060198cc: unknown instruction patched at 0x060198CE");
    sprite_transform(block, model, std::int32_t(std::uint32_t(s) << 22), true);
}

// 0x06019936: draw the sprite model `model` (r5) at the origin of the matrix `m` (r4) heightened by `size` (r6;
// 0x06019994), its one polygon queued as a quad (0x06018b16).
void f_06019936(Ptr<int> m, uint sprite, int size) {
    SatStack frame;
    const Ptr<uint> r = frame.alloc<uint>(16);
    const std::uint32_t p = start_sprite(m, sprite);
    wide::particle_model();  // (host capture only: dust and puffs, D0005)
    if (!commands_left(p)) return;
    f_06019994(p, sprite, size);
    sprite_polygon(r, p);
}

// 0x06019994: the sprite transform with X shifted up 6 bits and Y (shifted up 6 bits) scaled by `size` (r6).
void f_06019994(uint block, uint model, int size) { sprite_transform(block, model, size, false); }

// The 2D clipper. It works on the command r[7] the polygon set-up wrote and the screen points of r10..r13, against
// the half screen extents (+24 X, +26 Y) and, for polygons with +128 bit 6, the guard band (+16 X, +20 Y longwords)
// past which the VDP1 cannot be trusted to clip. Projection block fields it uses: +152 points in, +153 points after
// the Y planes, +154 after the X planes, +155 command units used, +164 the vertices' outcodes (one byte each,
// r10's first), +0x100 the points with their outcodes (8-byte entries), +0x140 those cut at the Y planes, +0x180
// those cut at the X planes too. A polygon left with nothing on screen leaves through the caller's return (false).
// The clip paths save r8 and r10..r13 and restore them; the other paths do not write them: a quad keeps its
// vertices, a triangle being clipped gets r13 = r12.

namespace {

// The cut polygons' fit on screen: all inside, the user clip (PMOD bits 9-10) off and pre-clipping off (bit 11).
void inside_mode(std::uint32_t cmd) { G<byte>(cmd + 4) = byte((G<byte>(cmd + 4) & 0xf9) | 0x08); }

// The outcodes of `count` vertices r10.. (0x06019bb8) against the limits: one byte each, r10's highest; a triangle
// repeats r12's as the fourth.
uint outcodes(Ptr<uint> r, int count, int limit_x, int limit_y) {
    uint codes = 0;
    for (std::int32_t i = 0; i < count; ++i) codes = (codes << 8) | f_06019bb8(r[10 + i], limit_x, limit_y);
    if (count == 3) codes = (codes << 8) | (codes & 0xff);
    return codes;
}

}  // namespace

// 0x06019a08: clip the quad's command (r[7]) to the screen. Without `attr` (r0, +128) bit 6, against the screen
// (0x06019b0c). Else by its bounding box: all on screen, the points as they are with clipping off; all off screen,
// nothing (false); within the guard band, the points from the vertex nearest the centre (0x0601a604), left to the
// VDP1's clipping; past it, cut to the guard band (0x06019e8a).
bool f_06019a08(Ptr<uint> r, uint attr) {
    if (!(attr & 0x40)) return f_06019b0c(r);
    const std::uint32_t p = r[14], cmd = r[7];
    f_06019bec(r);
    const uint extents = G<uint>(p + 24);
    if (!f_06019c70(r, extents)) {
        inside_mode(cmd);
        G<byte>(p + 155) = 4;
        for (std::uint32_t i = 0; i < 4; ++i) G<uint>(cmd + 12 + 4 * i) = G<uint>(r[10 + std::int32_t(i)].get()).get();
        return true;
    }
    if (f_06019c50(r, extents)) return false;
    if (!f_06019c90(r)) {
        G<byte>(p + 155) = 4;
        for (std::int32_t i = 0; i < 4; ++i) r[1 + i] = G<uint>(r[10 + i].get()).get();
        f_0601a604(r);
        return true;
    }
    r[9] = outcodes(r, 4, G<int>(p + 16), G<int>(p + 20));
    return f_06019e8a(r, 4);
}

// 0x06019a9c: as 0x06019a08 for a triangle (r10..r12; without bit 6 0x06019b64): its points by +128's pattern
// (0x06018d24 on screen, 0x0601a5c4 within the guard band); clipped with r13 = r12.
bool f_06019a9c(Ptr<uint> r, uint attr) {
    if (!(attr & 0x40)) return f_06019b64(r);
    const std::uint32_t p = r[14], cmd = r[7];
    f_06019be0(r);
    const uint extents = G<uint>(p + 24);
    if (!f_06019c70(r, extents)) {
        inside_mode(cmd);
        G<byte>(p + 155) = 4;
        f_06018d24(r, G<byte>(p + 128));
        return true;
    }
    if (f_06019c50(r, extents)) return false;
    if (!f_06019c90(r)) {
        G<byte>(p + 155) = 4;
        f_0601a5c4(r, G<byte>(p + 128));
        f_0601a604(r);
        return true;
    }
    r[9] = outcodes(r, 3, G<int>(p + 16), G<int>(p + 20));
    r[13] = r[12].get();
    return f_06019e8a(r, 3);
}

// 0x06019b0c: clip the quad's command to the screen (half extents): all on screen, its points by +128's pattern
// (0x06018d24) with clipping off; all off, nothing (false); else cut to the screen (0x06019ee0).
bool f_06019b0c(Ptr<uint> r) {
    const std::uint32_t p = r[14], cmd = r[7];
    f_06019bec(r);
    const uint extents = G<uint>(p + 24);
    if (!f_06019c70(r, extents)) {
        inside_mode(cmd);
        G<byte>(p + 155) = 4;
        f_06018d24(r, G<byte>(p + 128));
        return true;
    }
    if (f_06019c50(r, extents)) return false;
    r[9] = outcodes(r, 4, G<short>(p + 24), G<short>(p + 26));
    return f_06019ee0(r);
}

// 0x06019b64: as 0x06019b0c for a triangle (r13 = r12 when cut).
bool f_06019b64(Ptr<uint> r) {
    const std::uint32_t p = r[14], cmd = r[7];
    f_06019be0(r);
    const uint extents = G<uint>(p + 24);
    if (!f_06019c70(r, extents)) {
        inside_mode(cmd);
        G<byte>(p + 155) = 4;
        f_06018d24(r, G<byte>(p + 128));
        return true;
    }
    if (f_06019c50(r, extents)) return false;
    r[9] = outcodes(r, 3, G<short>(p + 24), G<short>(p + 26));
    r[13] = r[12].get();
    return f_06019ee0(r);
}

// 0x06019bb8: the outcode of the vertex `vertex` (r4) against the limits (r1 X, r2 Y): 8 right of X, 4 left of -X,
// 2 below Y, 1 above -Y (added to r9).
uint f_06019bb8(uint vertex, int limit_x, int limit_y) {
    const int x = G<short>(vertex), y = G<short>(vertex + 2);
    uint code = 0;
    if (x > limit_x) code += 8;
    if (x < -limit_x) code += 4;
    if (y > limit_y) code += 2;
    if (y < -limit_y) code += 1;
    return code;
}

namespace {

// The bounding box of the screen points of `count` vertices from r10 into r1 (least X), r2 (most X), r3 (least Y),
// r4 (most Y).
void bounding_box(Ptr<uint> r, std::int32_t count) {
    int min_x = INT32_MAX, max_x = INT32_MIN, min_y = INT32_MAX, max_y = INT32_MIN;
    for (std::int32_t i = 0; i < count; ++i) {
        const std::uint32_t v = r[10 + i];
        const int x = G<short>(v), y = G<short>(v + 2);
        min_x = std::min(min_x, x);
        max_x = std::max(max_x, x);
        min_y = std::min(min_y, y);
        max_y = std::max(max_y, y);
    }
    r[1] = std::uint32_t(min_x);
    r[2] = std::uint32_t(max_x);
    r[3] = std::uint32_t(min_y);
    r[4] = std::uint32_t(max_y);
}

int reg(Ptr<uint> r, std::int32_t n) { return std::int32_t(r[n].get()); }

}  // namespace

// 0x06019be0: the bounding box of the triangle r10..r12 into r1..r4 (as 0x06019bec).
void f_06019be0(Ptr<uint> r) { bounding_box(r, 3); }

// 0x06019bec: the bounding box of the quad r10..r13 into r1 (least X), r2 (most X), r3 (least Y), r4 (most Y).
void f_06019bec(Ptr<uint> r) { bounding_box(r, 4); }

// 0x06019c50: whether the bounding box (r1..r4) is all off the screen of half extents `extents` (r0: X high, Y low).
bool f_06019c50(Ptr<uint> r, uint extents) {
    const int hx = clip::x(extents), hy = clip::y(extents);
    return reg(r, 1) > hx || -hx > reg(r, 2) || reg(r, 3) > hy || -hy > reg(r, 4);
}

// 0x06019c70: whether the bounding box (r1..r4) reaches past the screen of half extents `extents` (r0).
bool f_06019c70(Ptr<uint> r, uint extents) {
    const int hx = clip::x(extents), hy = clip::y(extents);
    return reg(r, 2) > hx || -hx > reg(r, 1) || reg(r, 4) > hy || -hy > reg(r, 3);
}

// 0x06019c90: whether the bounding box (r1..r4) reaches the guard band (+16 X, +20 Y of the block r14).
bool f_06019c90(Ptr<uint> r) {
    const std::uint32_t p = r[14];
    const int gx = G<int>(p + 16), gy = G<int>(p + 20);
    return reg(r, 2) >= gx || -gx >= reg(r, 1) || reg(r, 4) >= gy || -gy >= reg(r, 3);
}

// 0x06019dac: make the first point of the command r[7] one on screen (the first of its points that is, 0x06019df4),
// or else the one nearest the centre (0x06019e14), mirroring the polygon (clip::put_points): the VDP1 draws a
// polygon from its first point, and one that starts far off screen takes it long to clip.
void f_06019dac(Ptr<uint> r) {
    const std::uint32_t p = r[14], cmd = r[7];
    const int hx = G<short>(p + 24), hy = G<short>(p + 26);
    std::uint32_t pts[4];
    for (std::uint32_t i = 0; i < 4; ++i) pts[i] = G<uint>(cmd + 12 + 4 * i);
    int first = -1;
    for (int i = 0; i < 4 && first < 0; ++i)
        if (!f_06019df4(pts[i], hx, hy)) first = i;
    if (first < 0) first = f_06019e14(cmd);
    if (first == 0) return;
    clip::put_points(cmd, first, pts);
}

// 0x06019df4: whether the point `point` (r1) is off the screen of half extents `half_x` (r3), `half_y` (r4).
bool f_06019df4(uint point, int half_x, int half_y) {
    const int x = clip::x(point), y = clip::y(point);
    return x > half_x || -half_x > x || y > half_y || -half_y > y;
}

// 0x06019e14: which of the command `cmd`'s (r7) points is nearest the centre (|X| + |Y|; the last of equals).
int f_06019e14(uint cmd) {
    int best = 0, nearest = clip::distance(G<uint>(cmd + 12));
    for (int i = 1; i < 4; ++i) {
        const int d = clip::distance(G<uint>(cmd + 12 + 4 * std::uint32_t(i)));
        if (!(d > nearest)) {
            best = i;
            nearest = d;
        }
    }
    return best;
}

namespace {

// The tail of 0x06019e8a / 0x06019ee0 from the listed points on, the cut limits in r8 (X) and r9 (Y).
bool cut_and_write(Ptr<uint> r, std::uint32_t p) {
    f_0601a090(r);
    if (G<byte>(p + 153) == 0) return false;
    f_0601a200(r);
    if (G<byte>(p + 154) == 0) return false;
    f_0601a348(r);
    return true;
}

struct SavedRegisters {
    explicit SavedRegisters(Ptr<uint> r) : r(r) {
        r8 = r[8];
        for (std::int32_t i = 0; i < 4; ++i) v[i] = r[10 + i];
    }
    ~SavedRegisters() {
        r[8] = r8;
        for (std::int32_t i = 0; i < 4; ++i) r[10 + i] = v[i];
    }
    Ptr<uint> r;
    std::uint32_t r8, v[4];
};

}  // namespace

// 0x06019e8a: cut the polygon (`count` (r4) vertices, outcodes in r9) to the guard band: its first vertex chosen
// (0x06019f38), the outcodes kept (+164), the points listed (0x0601a050), cut at the Y planes (0x0601a090) and the
// X planes (0x0601a200) of the guard band, written as one to three commands (0x0601a348). r8 and r10..r13 are
// restored. False (leaving through the caller's return) when nothing is left.
bool f_06019e8a(Ptr<uint> r, int count) {
    const std::uint32_t p = r[14];
    const SavedRegisters saved(r);
    f_06019f38(r, count);
    G<uint>(p + 164) = r[9].get();
    f_0601a050(r, 4);
    r[8] = G<uint>(p + 16).get();
    r[9] = G<uint>(p + 20).get();
    return cut_and_write(r, p);
}

// 0x06019ee0: as 0x06019e8a cut to the screen (half extents), the first vertex as given.
bool f_06019ee0(Ptr<uint> r) {
    const std::uint32_t p = r[14];
    const SavedRegisters saved(r);
    G<uint>(p + 164) = r[9].get();
    f_0601a050(r, 4);
    r[9] = std::uint32_t(std::int32_t(G<short>(p + 26).get()));
    r[8] = std::uint32_t(std::int32_t(G<short>(p + 24).get()));
    return cut_and_write(r, p);
}

// 0x06019f38: choose the polygon's first vertex as 0x06019dac does its first point: the first of r10..r13 (r13 not
// for a triangle, `count` (r4) 3) without vertex flag bit 2, else the one whose screen point is nearest the centre;
// the vertices (and their outcodes in r9) mirrored to start there, the texture flipped to match.
void f_06019f38(Ptr<uint> r, int count) {
    const auto flagged = [&](std::int32_t i) { return (G<byte>(r[10 + i].get() + 7) & 4) != 0; };
    int first = -1;
    if (!flagged(0)) return;
    if (!flagged(1)) first = 1;
    else if (!flagged(2)) first = 2;
    else if (count != 3 && !flagged(3)) first = 3;
    else {
        first = 0;
        int nearest = clip::distance(G<uint>(r[10].get()));
        for (int i = 1; i < 4; ++i) {
            const int d = clip::distance(G<uint>(r[10 + i].get()));
            if (!(d > nearest)) {
                first = i;
                nearest = d;
            }
        }
        if (first == 0) return;
    }
    static constexpr int order[4][4] = {{0, 1, 2, 3}, {1, 0, 3, 2}, {2, 3, 0, 1}, {3, 2, 1, 0}};
    static constexpr byte flip[4] = {0, 0x10, 0x30, 0x20};
    std::uint32_t v[4], codes = r[9], mirrored = 0;
    for (std::int32_t i = 0; i < 4; ++i) v[i] = r[10 + i];
    for (std::int32_t i = 0; i < 4; ++i) {
        const int from = order[first][i];
        r[10 + i] = v[from];
        mirrored |= ((codes >> (24 - 8 * from)) & 0xff) << (24 - 8 * i);
    }
    r[9] = mirrored;
    const std::uint32_t cmd = r[7];
    G<byte>(cmd + 1) = byte(G<byte>(cmd + 1) ^ flip[first]);
}

}  // namespace stratos::game
