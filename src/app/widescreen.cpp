#include "app/widescreen.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <tuple>
#include <unordered_map>
#include <unordered_set>

#include "game/clip.h"
#include "game/wide.h"
#include "sat/machine.h"

namespace stratos::app {

namespace wide = game::wide;

int wide_margin(int w, double aspect) {
    if (!(aspect > 4.0 / 3.0)) return 0;
    // Even, so the VDP1's mesh (a checkerboard by dot parity) keeps its phase on the 4:3 screen.
    return 2 * int(std::lround((double(w) * aspect / (4.0 / 3.0) - w) / 4.0));
}

namespace {

// The polygon's commands as the game wrote them are the shown list's at its unit (link words aside).
bool shown(const std::uint8_t* vram, const wide::Polygon& p) {
    const std::uint32_t base = std::uint32_t(p.unit) * 8;
    const int bytes = p.units * 8;
    if (base + std::uint32_t(bytes) > 0x80000) return false;
    for (int i = 0; i < bytes; ++i)
        if ((i & 31) != 2 && (i & 31) != 3 && vram[base + std::uint32_t(i)] != p.out[std::size_t(i)]) return false;
    return true;
}

std::uint32_t bucket(const wide::Polygon& p) { return (std::uint32_t(p.z) >> 10) & ~1u; }

// Draw order within a CPU's chain: farther buckets first, then queue order.
std::tuple<std::int64_t, std::uint32_t> key(const wide::Polygon& p) { return {-std::int64_t(bucket(p)), p.seq}; }

// The same for the modern renderer, by the key either path queued the polygon with (`order_z`; a plain-path
// polygon's `z` is 0, which put the cars and the plain objects last in their chain and anchored the host's polygons
// of a float entry at the chain's first car command: D0005, float geometry, the car's missing front).
std::tuple<std::int64_t, std::uint32_t> modern_key(const wide::Polygon& p) {
    return {-std::int64_t((std::uint32_t(p.order_z) >> 10) & ~1u), p.seq};
}

}  // namespace

std::uint32_t vdp2_hud_layers(const std::uint8_t* regs) {
    const auto reg = [regs](int off) { return unsigned(regs[off] << 8 | regs[off + 1]); };
    unsigned sprite = 0;
    for (int i = 0; i < 8; ++i) sprite = std::max(sprite, unsigned(regs[0xf0 + i] & 7));
    const unsigned bgon = reg(0x20);
    std::uint32_t mask = 0;
    for (int n = 0; n < 4; ++n) {
        const unsigned prio = (reg(n < 2 ? 0xf8 : 0xfa) >> ((n & 1) * 8)) & 7;
        if ((bgon >> n) & 1 && prio > sprite) mask |= 1u << n;
    }
    return mask;
}

namespace {

// The screen boxes of the non-empty characters of HUD layer n (cell mode, integer scroll; as vdp2.hlsl's nbg and
// pattern_dot address them): a character is empty when all its data is 0 (every dot transparent).
void hud_cells(const std::uint8_t* regs, const std::uint8_t* vram, int n, int w, int h,
               std::vector<std::array<int, 4>>& out) {
    const auto reg = [regs](unsigned off) { return unsigned(regs[off] << 8 | regs[off + 1]); };
    const auto bits = [](unsigned v, unsigned lo, unsigned k) { return (v >> lo) & ((1u << k) - 1u); };
    const auto v16 = [vram](unsigned a) { a &= 0x7fffe; return unsigned(vram[a] << 8 | vram[a + 1]); };
    const unsigned chctla = reg(0x28), chctlb = reg(0x2a);
    unsigned colors, char_size;
    bool bitmap = false;
    if (n == 0) colors = bits(chctla, 4, 3), char_size = bits(chctla, 0, 1), bitmap = bits(chctla, 1, 1) != 0;
    else if (n == 1) colors = bits(chctla, 12, 2), char_size = bits(chctla, 8, 1), bitmap = bits(chctla, 9, 1) != 0;
    else if (n == 2) colors = bits(chctlb, 1, 1), char_size = bits(chctlb, 0, 1);
    else colors = bits(chctlb, 5, 1), char_size = bits(chctlb, 4, 1);
    if (bitmap) {  // (no HUD uses one): the whole layer as one box
        out.push_back({0, 0, w - 1, h - 1});
        return;
    }
    unsigned sx, sy;
    if (n < 2) sx = bits(reg(0x70 + n * 0x10), 0, 11), sy = bits(reg(0x74 + n * 0x10), 0, 11);
    else sx = bits(reg(0x90 + (n - 2) * 4), 0, 11), sy = bits(reg(0x92 + (n - 2) * 4), 0, 11);
    const unsigned pncn = reg(0x30 + n * 2);
    const bool one_word = (pncn >> 15) & 1;
    const unsigned plsz = bits(reg(0x3a), n * 2, 2);
    const unsigned cells_per_row = char_size ? 32 : 64;
    const unsigned page_bytes = cells_per_row * cells_per_row * (one_word ? 2 : 4);
    const unsigned plane_w = (plsz & 1) ? 1024 : 512, plane_h = plsz >= 2 ? 1024 : 512;
    const unsigned cell_px = char_size ? 16 : 8;
    const unsigned units = colors == 0 ? 1 : colors == 1 ? 2 : colors <= 3 ? 4 : 8;
    const unsigned char_bytes = units * 0x20 * (char_size ? 4 : 1);
    for (int y0 = -int(sy % cell_px); y0 < h; y0 += int(cell_px))
        for (int x0 = -int(sx % cell_px); x0 < w; x0 += int(cell_px)) {
            const unsigned ppx = sx + unsigned(x0), ppy = sy + unsigned(y0);  // (cell-aligned: x0 starts at -sx % cell)
            const unsigned mx = ppx % (plane_w * 2), my = ppy % (plane_h * 2);
            const unsigned plane = (my / plane_h) * 2 + (mx / plane_w);
            const unsigned mp_reg = reg(0x40 + n * 4 + (plane >= 2 ? 2 : 0));
            unsigned map = (bits(reg(0x3c), n * 4, 3) << 6) | bits(mp_reg, (plane & 1) * 8, 6);
            if (plsz & 1) map &= ~1u;
            if (plsz >= 2) map &= ~2u;
            const unsigned lx = mx % plane_w, ly = my % plane_h;
            const unsigned page = (ly / 512) * (plane_w / 512) + (lx / 512);
            const unsigned cx = (lx % 512) / cell_px, cy = (ly % 512) / cell_px;
            const unsigned pn = map * page_bytes + page * page_bytes + (cy * cells_per_row + cx) * (one_word ? 2 : 4);
            const unsigned w0 = v16(pn);
            unsigned charnum;
            if (!one_word) {
                charnum = v16(pn + 2) & 0x7fff;
            } else {
                const unsigned scn = bits(pncn, 0, 5);
                if (!((pncn >> 14) & 1)) {
                    const unsigned cn = w0 & 0x3ff;
                    charnum = char_size == 0 ? ((scn << 10) | cn) : (((scn >> 2) << 12) | (cn << 2) | (scn & 3));
                } else {
                    const unsigned cn = w0 & 0xfff;
                    charnum = char_size == 0 ? (((scn >> 2) << 12) | cn) : (((scn >> 4) << 14) | (cn << 2) | (scn & 3));
                }
            }
            const unsigned base = (charnum * 0x20) & 0x7ffff;
            bool any = false;
            for (unsigned i = 0; i < char_bytes && !any; ++i) any = vram[(base + i) & 0x7ffff] != 0;
            if (!any) continue;
            out.push_back({std::max(x0, 0), std::max(y0, 0), std::min(x0 + int(cell_px) - 1, w - 1),
                           std::min(y0 + int(cell_px) - 1, h - 1)});
        }
}

}  // namespace

void wide_hud_cells(const std::uint8_t* regs, const std::uint8_t* vram, std::uint32_t layers, int w, int h,
                    std::vector<std::array<int, 4>>& out) {
    out.clear();
    for (int n = 0; n < 4; ++n)
        if ((layers >> n) & 1) hud_cells(regs, vram, n, w, h, out);
}

namespace {

// A race car's part in corner[2].w for vdp1m.hlsl depth_pass (D0005 "The rear wheel cut by its arch"): 0 not a solid
// car part, 2 a wheel, 1 the rest. The shader puts a wheel's pixels and a car part's near-black pixels (the arches'
// insides) in its class 2, per pixel (arch_or_wheel).
float car_class(std::uint32_t model) {
    if (!wide::solid_car_model(model)) return 0.0f;
    return wide::wheel_car_model(model) ? 2.0f : 1.0f;
}

// A captured polygon's drawing words and camera-space corners for the modern renderer (its view, anchor and order
// are the caller's); false unless it is a distorted sprite or a polygon (the commands captured as 3D).
bool fill_poly(const wide::Polygon& p, gfx::Vdp1Poly3D& g) {
    const auto w = [&p](int off) { return std::uint32_t(p.setup[std::size_t(off)] << 8 | p.setup[std::size_t(off + 1)]); };
    const std::uint32_t ctrl = w(0);
    const int cmd = int(ctrl & 0xf);
    if (cmd != 2 && cmd != 4) return false;
    g = {};
    g.kind = cmd == 2 ? 0 : 1;
    g.pmod = w(4), g.colr = w(6), g.srca = w(8) * 8;
    const std::uint32_t size = w(10);
    g.tex_w = ((size >> 8) & 0x3f) * 8, g.tex_h = size & 0xff;
    g.flip = (ctrl >> 4) & 3;
    g.gouraud_on = (g.pmod & 7) == 4 && p.has_gouraud ? 1 : 0;
    for (int i = 0; i < 4; ++i) g.gouraud[i] = p.gouraud[i] & 0x7fffu;
    const bool whole = p.near_group != 0;
    for (int k = 0; k < 4; ++k) {
        const float* v = whole ? p.orig[p.orig_corner[k]] : p.view[p.corner[k]];
        for (int c = 0; c < 3; ++c) g.corner[k][c] = v[c] / 65536.0f;
    }
    // A sprite model's card (dust, puffs; flat at its origin's depth) is depth-tested as the ball it shows: its depth
    // less its half size (vdp1m.hlsl ps_main), so a cloud is not cut where it meets a car or a wall.
    if (p.billboard) {
        float lo[2] = {1e30f, 1e30f}, hi[2] = {-1e30f, -1e30f};
        for (int k = 0; k < 4; ++k)
            for (int c = 0; c < 2; ++c) lo[c] = std::min(lo[c], g.corner[k][c]), hi[c] = std::max(hi[c], g.corner[k][c]);
        g.bias = 0.5f * std::max(hi[0] - lo[0], hi[1] - lo[1]);
        if (p.particle) g.corner[1][3] = 1.0f;  // (dust, puffs: the sphere test, D0005 "dust in the car")
    }
    g.focal = float(p.focal);
    g.near_plane = float(p.near_plane) / 65536.0f;
    return true;
}

// (debug, STRATOS_DUST_DBG; D0005 "dust in the car") For each dust card and each car polygon drawn in one frame, a grid
// of screen points inside both: which one the Saturn shows (the later in draw order) and which one the modern depth
// rule shows (vdp1m.hlsl ps_main, the pair alone). Counts the points where they disagree, by side, with the depth gap.
// Read-only; prints one line a frame with any disagreement.
void dust_debug(const std::uint8_t* vram, const std::vector<gfx::Vdp1Poly3D>& polys_in,
                const std::vector<std::uint8_t>& cls_in) {
    const float tol = gfx::kModernDepthTolerance;
    const auto scr = [](const gfx::Vdp1Poly3D& p, int k, double& x, double& y) {
        x = p.focal * p.corner[k][0] / p.corner[k][2], y = -p.focal * p.corner[k][1] / p.corner[k][2];
    };
    const auto inside = [&](const gfx::Vdp1Poly3D& p, double x, double y) {
        double sx[4], sy[4];
        for (int k = 0; k < 4; ++k) scr(p, k, sx[k], sy[k]);
        bool neg = false, pos = false;
        for (int k = 0; k < 4; ++k) {
            const int n = (k + 1) & 3;
            const double c = (sx[n] - sx[k]) * (y - sy[k]) - (sy[n] - sy[k]) * (x - sx[k]);
            neg = neg || c < 0, pos = pos || c > 0;
        }
        return !(neg && pos);
    };
    // The depth of p's plane on the ray through screen point (x, y).
    const auto depth_at = [](const gfx::Vdp1Poly3D& p, double x, double y) {
        const double a[3] = {p.corner[0][0], p.corner[0][1], p.corner[0][2]};
        double u[3], v[3];
        for (int c = 0; c < 3; ++c) u[c] = p.corner[1][c] - a[c], v[c] = p.corner[2][c] - a[c];
        if (std::fabs(u[0]) + std::fabs(u[1]) + std::fabs(u[2]) < 1e-9)
            for (int c = 0; c < 3; ++c) u[c] = p.corner[3][c] - a[c];
        const double n[3] = {u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]};
        const double d[3] = {x / p.focal, -y / p.focal, 1.0};
        const double nd = n[0] * d[0] + n[1] * d[1] + n[2] * d[2];
        if (std::fabs(nd) < 1e-12) return -1.0;
        return (n[0] * a[0] + n[1] * a[1] + n[2] * a[2]) / nd;
    };
    // Fields from..to only (STRATOS_DUST_DBG=from,to).
    static std::uint64_t from = 0, to = ~0ull;
    static bool parsed = false;
    if (!parsed) {
        parsed = true;
        if (const char* s = std::getenv("STRATOS_DUST_DBG")) std::sscanf(s, "%llu,%llu", &from, &to);
    }
    const std::uint64_t field = sat::machine().field;
    if (field < from || field > to || !vram) return;
    // The draw order: the list walked from 0 as the VDP1 walks it (vdp1_list.cpp), each polygon at its anchor's place.
    std::unordered_map<std::uint32_t, std::uint32_t> at;
    {
        std::uint32_t addr = 0, ret = 0, count = 0;
        bool have_ret = false;
        while (count < 20000) {
            const unsigned ctrl = unsigned(vram[addr] << 8 | vram[addr + 1]);
            if (ctrl & 0x8000) break;
            at.emplace(addr, count++);
            const std::uint32_t link = unsigned(vram[addr + 2] << 8 | vram[addr + 3]);
            switch ((ctrl >> 12) & 3) {
                case 0: addr += 0x20; break;
                case 1: addr = link * 8; break;
                case 2: ret = addr + 0x20, have_ret = true, addr = link * 8; break;
                default: addr = have_ret ? ret : addr + 0x20, have_ret = false; break;
            }
            addr &= 0x7ffe0;
        }
    }
    std::vector<std::size_t> ord;
    for (std::size_t i = 0; i < polys_in.size(); ++i)
        if (at.count(polys_in[i].anchor)) ord.push_back(i);
    std::stable_sort(ord.begin(), ord.end(),
                     [&](std::size_t a, std::size_t b) { return at[polys_in[a].anchor] < at[polys_in[b].anchor]; });
    std::vector<gfx::Vdp1Poly3D> polys_sorted;
    std::vector<std::uint8_t> cls_sorted;
    for (std::size_t i : ord) polys_sorted.push_back(polys_in[i]), cls_sorted.push_back(cls_in[i]);
    const std::vector<gfx::Vdp1Poly3D>& polys = polys_sorted;
    const std::vector<std::uint8_t>& cls = cls_sorted;
    // Screen boxes, polygons wholly in front of the near plane only.
    const std::size_t n = polys.size();
    std::vector<std::array<double, 4>> box(n);
    std::vector<std::uint8_t> ok(n, 0);
    for (std::size_t i = 0; i < n; ++i) {
        const gfx::Vdp1Poly3D& p = polys[i];
        bool front = true;
        for (int k = 0; k < 4; ++k) front = front && p.corner[k][2] > p.near_plane && p.corner[k][2] > 0;
        if (!front || p.focal == 0) continue;
        ok[i] = 1;
        box[i] = {1e30, 1e30, -1e30, -1e30};
        for (int k = 0; k < 4; ++k) {
            double x, y;
            scr(p, k, x, y);
            box[i][0] = std::min(box[i][0], x), box[i][1] = std::min(box[i][1], y);
            box[i][2] = std::max(box[i][2], x), box[i][3] = std::max(box[i][3], y);
        }
    }
    // Points: an 8 x 8 grid over each dust card. At each, every polygon covering it in draw order, resolved by the
    // modern rule (test with bias and tolerance, write) and by painter's order (the last one).
    std::uint64_t points = 0, dust_over = 0, car_over = 0, printed = 0;
    std::uint64_t mesh_loser = 0;
    // Points over a car (any car polygon covers them) where the dust is shown: the 2-unit rule, the particle rule;
    // and of those over a black flat polygon (the windows and the interior).
    std::uint64_t on_car_old = 0, on_car_new = 0, on_black_old = 0, on_black_new = 0;
    std::uint64_t over_car[3] = {};  // dust drawn over a car surface: in front of it, behind within b, behind past b
    std::uint64_t over_black[3] = {};  // (of those: over a black flat polygon, the windows and the interior)
    for (std::size_t i = 0; i < n; ++i) {
        if (cls[i] != 1 || !ok[i]) continue;
        for (int gy = 0; gy < 8; ++gy)
            for (int gx = 0; gx < 8; ++gx) {
                const double x = box[i][0] + (box[i][2] - box[i][0]) * (gx + 0.5) / 8;
                const double y = box[i][1] + (box[i][3] - box[i][1]) * (gy + 0.5) / 8;
                if (!inside(polys[i], x, y)) continue;
                double shown = 3e38;
                std::size_t mw = ~std::size_t(0), pw = ~std::size_t(0);
                double mz = 0;
                // The particle rule (vdp1m.hlsl depth_pass): dust against a solid car part by plain depth with the
                // dust at its ball's far half, both ways; else the 2-unit rule.
                double shown_n = 3e38;
                bool shown_part = false, shown_solid = false;
                std::size_t mw_n = ~std::size_t(0), car_j = ~std::size_t(0);
                for (std::size_t j = 0; j < n; ++j) {
                    if (!ok[j] || x < box[j][0] || x > box[j][2] || y < box[j][1] || y > box[j][3]) continue;
                    if (!inside(polys[j], x, y)) continue;
                    const double z = depth_at(polys[j], x, y);
                    if (!(z > 0)) continue;
                    {
                        const bool part = cls[j] == 1, solid = polys[j].corner[2][3] != 0;
                        double zfar = z;
                        if (part) {
                            const double hx = 0.5 * (box[j][2] - box[j][0]), hy = 0.5 * (box[j][3] - box[j][1]);
                            const double rx = hx > 0 ? (x - box[j][0] - hx) / hx : 0, ry = hy > 0 ? (y - box[j][1] - hy) / hy : 0;
                            zfar = z + polys[j].bias * std::sqrt(std::max(0.0, 1.0 - rx * rx - ry * ry));
                        }
                        bool hidden;
                        if (part && shown_solid) hidden = zfar > shown_n;
                        else if (solid && shown_part) hidden = z > shown_n;
                        else hidden = z - polys[j].bias > shown_n + tol;
                        if (!hidden) shown_n = part ? zfar : z, shown_part = part, shown_solid = solid, mw_n = j;
                        if (cls[j] == 2) car_j = j;
                    }
                    pw = j;
                    if (z - polys[j].bias > shown + tol) continue;
                    // A dust card drawn over a car surface: how far behind that surface (d), by the card's half size b.
                    if (cls[j] == 1 && mw != ~std::size_t(0) && cls[mw] == 2) {
                        const double d = z - shown, b = polys[j].bias;
                        ++over_car[d < 0 ? 0 : d < b ? 1 : 2];
                        if (polys[mw].kind == 1 && (polys[mw].colr & 0x7fff) == 0) ++over_black[d < 0 ? 0 : d < b ? 1 : 2];
                    }
                    shown = z, mw = j, mz = z;
                }
                ++points;
                if (car_j != ~std::size_t(0)) {
                    const bool black = polys[car_j].kind == 1 && (polys[car_j].colr & 0x7fff) == 0;
                    if (mw != ~std::size_t(0) && cls[mw] == 1) ++on_car_old, black && ++on_black_old;
                    if (mw_n != ~std::size_t(0) && cls[mw_n] == 1) ++on_car_new, black && ++on_black_new;
                }
                if (mw == pw || mw == ~std::size_t(0) || pw == ~std::size_t(0)) continue;
                const bool a = cls[mw] == 1 && cls[pw] == 2, b = cls[mw] == 2 && cls[pw] == 1;
                if (!a && !b) continue;
                (a ? dust_over : car_over) += 1;
                if (a && (polys[pw].pmod & 0x100)) ++mesh_loser;
                if (a && printed < 6) {
                    ++printed;
                    const gfx::Vdp1Poly3D& c = polys[pw];
                    std::fprintf(stderr,
                                 "dust_dbg   point (%.1f, %.1f): modern shows dust #%zu z %.2f half %.2f; painter shows "
                                 "car #%zu z %.2f pmod %04x colr %04x kind %u\n",
                                 x, y, mw, mz, double(polys[mw].bias), pw, depth_at(c, x, y), c.pmod, c.colr, c.kind);
                }
            }
    }
    if (dust_over || car_over || over_car[0] || over_car[1] || over_car[2])
        std::fprintf(stderr,
                     "dust_dbg field %llu: dust points %llu; modern dust where painter has the car %llu (mesh car %llu), "
                     "modern car where painter has the dust %llu; dust over a car surface: in front %llu, behind < half "
                     "%llu, behind > half %llu (black: %llu %llu %llu)\n",
                     static_cast<unsigned long long>(field), static_cast<unsigned long long>(points),
                     static_cast<unsigned long long>(dust_over), static_cast<unsigned long long>(mesh_loser),
                     static_cast<unsigned long long>(car_over), static_cast<unsigned long long>(over_car[0]),
                     static_cast<unsigned long long>(over_car[1]), static_cast<unsigned long long>(over_car[2]),
                     static_cast<unsigned long long>(over_black[0]), static_cast<unsigned long long>(over_black[1]),
                     static_cast<unsigned long long>(over_black[2]));
    if (on_car_old || on_car_new)
        std::fprintf(stderr,
                     "dust_dbg field %llu: dust shown over a car: 2-unit rule %llu (black %llu), particle rule %llu "
                     "(black %llu)\n",
                     static_cast<unsigned long long>(field), static_cast<unsigned long long>(on_car_old),
                     static_cast<unsigned long long>(on_black_old), static_cast<unsigned long long>(on_car_new),
                     static_cast<unsigned long long>(on_black_new));
}

// (debug, STRATOS_PROBE=from,to,x,y,r) The polygons whose screen centroid (native dots from the view's centre, Y down)
// lies within r of (x, y), one line each a frame in from..to: where they came from (c captured, e host model entry, h
// host scenery or course), the model, the sprite and scenery flags, the centroid and corner A in camera space.
struct ProbeInfo {
    std::uint32_t model;
    char src;
    bool billboard, scenery, block;
    std::int64_t bucket = 0;  // (ray mode) its order key in its chain: -bucket, sequence
    std::uint32_t seq = 0;
};
// The place of each command in the list as the VDP1 walks it from 0 (vdp1_list.cpp's walk; debug tools only).
std::unordered_map<std::uint32_t, std::uint32_t> walk_order(const std::uint8_t* vram) {
    std::unordered_map<std::uint32_t, std::uint32_t> at;
    if (!vram) return at;
    std::uint32_t addr = 0, ret = 0, count = 0;
    bool have_ret = false;
    while (count < 20000) {
        const unsigned ctrl = unsigned(vram[addr] << 8 | vram[addr + 1]);
        if (ctrl & 0x8000) break;
        at.emplace(addr, count++);
        const std::uint32_t link = unsigned(vram[addr + 2] << 8 | vram[addr + 3]);
        switch ((ctrl >> 12) & 3) {
            case 0: addr += 0x20; break;
            case 1: addr = link * 8; break;
            case 2: ret = addr + 0x20, have_ret = true, addr = link * 8; break;
            default: addr = have_ret ? ret : addr + 0x20, have_ret = false; break;
        }
        addr &= 0x7ffe0;
    }
    return at;
}

// Each command's place in the list as the VDP1 walks it from 0 (counted from 1), and the place of the local-coordinate
// command before it (its view: 0 before any).
std::unordered_map<std::uint32_t, std::pair<std::uint32_t, std::uint32_t>> walk_views(const std::uint8_t* vram) {
    std::unordered_map<std::uint32_t, std::pair<std::uint32_t, std::uint32_t>> at;
    if (!vram) return at;
    std::uint32_t addr = 0, ret = 0, count = 0, view = 0;
    bool have_ret = false;
    while (count < 20000) {
        const unsigned ctrl = unsigned(vram[addr] << 8 | vram[addr + 1]);
        if (ctrl & 0x8000) break;
        ++count;
        if ((ctrl & 0x4000) == 0 && (ctrl & 0xf) == 10) view = count;
        at.emplace(addr, std::make_pair(count, view));
        const std::uint32_t link = unsigned(vram[addr + 2] << 8 | vram[addr + 3]);
        switch ((ctrl >> 12) & 3) {
            case 0: addr += 0x20; break;
            case 1: addr = link * 8; break;
            case 2: ret = addr + 0x20, have_ret = true, addr = link * 8; break;
            default: addr = have_ret ? ret : addr + 0x20, have_ret = false; break;
        }
        addr &= 0x7ffe0;
    }
    return at;
}

void probe(const char* env, const std::vector<gfx::Vdp1Poly3D>& polys, const std::vector<ProbeInfo>& info,
           const std::uint8_t* vram = nullptr) {
    unsigned long long from = 0, to = 0;
    double px = 0, py = 0, r = 0;
    if (std::sscanf(env, "%llu,%llu,%lf,%lf,%lf", &from, &to, &px, &py, &r) != 5) return;
    const std::uint64_t field = sat::machine().field;
    if (field < from || field > to) return;
    if (r < 0) {
        // r < 0: the polygons the ray through (x, y) meets (each fan triangle 0-1-2, 0-2-3 in camera space), in list
        // order, with the depth where it meets them (polygons crossing the near plane included), and where the walk
        // meets their anchor.
        auto at = walk_order(vram);
        for (std::size_t i = 0; i < polys.size(); ++i) {
            const gfx::Vdp1Poly3D& p = polys[i];
            if (p.focal == 0) continue;
            const double d[3] = {px / p.focal, -py / p.focal, 1.0};
            for (int t = 0; t < 2; ++t) {
                const int ia = 0, ib = t ? 2 : 1, ic = t ? 3 : 2;
                double e1[3], e2[3], a[3];
                for (int c = 0; c < 3; ++c)
                    a[c] = p.corner[ia][c], e1[c] = p.corner[ib][c] - a[c], e2[c] = p.corner[ic][c] - a[c];
                const double h[3] = {d[1] * e2[2] - d[2] * e2[1], d[2] * e2[0] - d[0] * e2[2], d[0] * e2[1] - d[1] * e2[0]};
                const double det = e1[0] * h[0] + e1[1] * h[1] + e1[2] * h[2];
                if (std::fabs(det) < 1e-12) continue;
                const double s[3] = {-a[0], -a[1], -a[2]};
                const double u = (s[0] * h[0] + s[1] * h[1] + s[2] * h[2]) / det;
                if (u < 0 || u > 1) continue;
                const double q[3] = {s[1] * e1[2] - s[2] * e1[1], s[2] * e1[0] - s[0] * e1[2], s[0] * e1[1] - s[1] * e1[0]};
                const double v = (d[0] * q[0] + d[1] * q[1] + d[2] * q[2]) / det;
                if (v < 0 || u + v > 1) continue;
                const double z = (e2[0] * q[0] + e2[1] * q[1] + e2[2] * q[2]) / det;
                if (!(z > 0)) continue;
                std::fprintf(stderr,
                             "ray field %llu: #%zu %c model %08x bb %d scen %d block %d kind %u anchor %05x bias %.2f "
                             "solid %d part %d tri %d z %.4f corners z %.2f %.2f %.2f %.2f near %.3f half_y %.0f key %lld/%u walk %d\n",
                             static_cast<unsigned long long>(field), i, info[i].src, info[i].model, info[i].billboard,
                             info[i].scenery, info[i].block, p.kind, p.anchor, double(p.bias), p.corner[2][3] != 0,
                             p.corner[1][3] != 0, t, z, double(p.corner[0][2]), double(p.corner[1][2]),
                             double(p.corner[2][2]), double(p.corner[3][2]), double(p.near_plane),
                             double(p.corner[0][3]), static_cast<long long>(info[i].bucket), info[i].seq,
                             at.count(p.anchor) ? int(at[p.anchor]) : -1);
                break;
            }
        }
        return;
    }
    for (std::size_t i = 0; i < polys.size(); ++i) {
        const gfx::Vdp1Poly3D& p = polys[i];
        double sx = 0, sy = 0, cx = 0, cy = 0, cz = 0;
        bool front = true;
        for (int k = 0; k < 4; ++k) {
            if (!(p.corner[k][2] > 0)) front = false;
            cx += p.corner[k][0] / 4, cy += p.corner[k][1] / 4, cz += p.corner[k][2] / 4;
        }
        if (!front || p.focal == 0) continue;
        for (int k = 0; k < 4; ++k)
            sx += p.focal * p.corner[k][0] / p.corner[k][2] / 4, sy += -p.focal * p.corner[k][1] / p.corner[k][2] / 4;
        if ((sx - px) * (sx - px) + (sy - py) * (sy - py) > r * r) continue;
        std::fprintf(stderr,
                     "probe field %llu: %c model %08x bb %d scen %d block %d kind %u tex %ux%u srca %05x screen (%.3f, "
                     "%.3f) centre (%.4f, %.4f, %.4f) A (%.4f, %.4f, %.4f)\n",
                     static_cast<unsigned long long>(field), info[i].src, info[i].model, info[i].billboard,
                     info[i].scenery, info[i].block, p.kind, p.tex_w, p.tex_h, p.srca, sx, sy, cx, cy, cz,
                     double(p.corner[0][0]), double(p.corner[0][1]), double(p.corner[0][2]));
    }
}

// The modern renderer's 3D polygons (D0005 decision 8) from a captured frame: every polygon of the 3D scene the game
// queued, cut, dropped at its 4:3 edges or left to the side run, whole (a near-plane cut's pieces as the one polygon
// they came from), anchored at a command of the shown list as the side commands are (above), with a depth tie-break
// by the game's order within its model.
void modern_polys(const wide::Frame& frame, std::vector<gfx::Vdp1Poly3D>& polys, const std::uint8_t* vram) {
    polys.clear();
    // The queued polygons of each chain (CPU, chain) in draw order: the anchors of the others.
    std::vector<std::tuple<std::uint32_t, std::int64_t, std::uint32_t, std::uint32_t>> queued;  // chain, key..., address
    for (const wide::Polygon& q : frame.polygons)
        if (q.queued && !q.offset_model) {
            const auto [b, s] = modern_key(q);
            queued.emplace_back(std::uint32_t(q.cpu) << 8 | q.chain, b, s, std::uint32_t(q.unit) * 8);
        }
    std::sort(queued.begin(), queued.end());
    static const std::uint64_t chain_dump = [] {  // (STRATOS_CHAIN_DUMP=<field>: a developer's dump; read once)
        const char* e = std::getenv("STRATOS_CHAIN_DUMP");
        return e ? std::strtoull(e, nullptr, 10) : 0ull;
    }();
    if (chain_dump && chain_dump == sat::machine().field) {
        auto at = walk_order(vram);
        {
            std::vector<std::pair<std::uint32_t, std::uint32_t>> byw;
            for (const auto& [a, n] : at) byw.emplace_back(n, a);
            std::sort(byw.begin(), byw.end());
            for (const auto& [n, a] : byw)
                if ((vram[a + 1] & 0xf) == 10)
                    std::fprintf(stderr, "local walk %u: %d %d\n", n, std::int16_t(vram[a + 12] << 8 | vram[a + 13]),
                                 std::int16_t(vram[a + 14] << 8 | vram[a + 15]));
        }
        std::vector<std::tuple<int, std::uint32_t, std::int64_t>> w;
        for (const auto& [c, b, s, a] : queued) w.emplace_back(at.count(a) ? int(at[a]) : -1, c, b);
        std::sort(w.begin(), w.end());
        for (std::size_t i = 0; i < w.size();) {
            std::size_t j = i;
            while (j + 1 < w.size() && std::get<1>(w[j + 1]) == std::get<1>(w[i])) ++j;
            std::fprintf(stderr, "chain %03x walk %d..%d key %lld..%lld\n", std::get<1>(w[i]), std::get<0>(w[i]),
                         std::get<0>(w[j]), static_cast<long long>(std::get<2>(w[i])),
                         static_cast<long long>(std::get<2>(w[j])));
            i = j + 1;
        }
    }
    // The command of the polygon's chain it is drawn with: the first queued polygon after it in the chain's order.
    // When its chain queued nothing nearer (worker BG, D0005 "Cars overtaken in the bumper view"), the chain's last
    // command is not its place: in a one-player race the two CPUs' chains are merged into one list by depth, so the
    // other chain's nearer commands (the road beside the camera) are drawn after that command, and they won over a
    // host car nearer than them within the order window. Its place is then before the first nearer command of any
    // chain in the same view (the same local coordinates in the walk; in the 2-player race each chain is a view of
    // its own and never anchors the other's), else at that view's last command.
    struct Merged {
        std::uint32_t view;  // the local-coordinate command before it in the walk
        std::int64_t bucket;
        std::uint32_t walk, address;
        bool operator<(const Merged& o) const {
            return std::tie(view, bucket, walk) < std::tie(o.view, o.bucket, o.walk);
        }
    };
    std::vector<Merged> merged;
    std::unordered_map<std::uint32_t, std::pair<std::uint32_t, std::uint32_t>> view_last;  // view: walk, address
    std::unordered_map<std::uint32_t, std::uint32_t> view_of;                              // address: view
    {
        const auto at = walk_views(vram);
        for (const auto& [c, qb, qs, a] : queued) {
            const auto it = at.find(a);
            if (it == at.end()) continue;
            const auto [walk, view] = it->second;
            merged.push_back({view, qb, walk, a});
            view_of[a] = view;
            auto& last = view_last[view];
            if (last.first == 0 || walk > last.first) last = {walk, a};
        }
        std::sort(merged.begin(), merged.end());
    }
    static const bool chain_only = std::getenv("STRATOS_ANCHOR_CHAIN") != nullptr;  // (debug: the rule before BG)
    const auto anchor_of = [&](std::uint32_t chain, const std::tuple<std::int64_t, std::uint32_t>& k,
                               std::uint32_t& anchor) {
        const auto [b, s] = k;
        auto it = std::upper_bound(queued.begin(), queued.end(), std::make_tuple(chain, b, s, 0xffffffffu));
        if (it != queued.end() && std::get<0>(*it) == chain) {
            anchor = std::get<3>(*it);
            return true;
        }
        if (it == queued.begin() || std::get<0>(*std::prev(it)) != chain) return false;
        anchor = std::get<3>(*std::prev(it));  // the chain's last
        const auto v = view_of.find(anchor);
        if (chain_only || v == view_of.end()) return true;
        const auto m = std::upper_bound(merged.begin(), merged.end(), Merged{v->second, b, 0xffffffffu, 0});
        if (m != merged.end() && m->view == v->second) anchor = m->address;
        else anchor = view_last[v->second].second;
        return true;
    };
    std::vector<std::tuple<std::int64_t, std::uint32_t>> source;
    std::vector<std::uint8_t> cls;  // (debug, dust_debug) 1 dust card, 2 car, 0 other
    std::vector<ProbeInfo> info;    // (debug, probe)
    std::uint32_t last_group = 0;
    // With the full draw distance a polygon the game's full bucket refused is drawn too (else it flickers out).
    const bool full = wide::full_distance();
    const std::unordered_set<std::uint32_t> handled(frame.handled.begin(), frame.handled.end());
    for (const wide::Polygon& p : frame.polygons) {
        if (p.offset_model || !p.has_view) continue;
        // An animated object the host draws at its own clock's frame (game/far.cpp; still an anchor above).
        if (p.replaced) continue;
        if (p.block_model && wide::float_geometry()) continue;  // (float geometry: the host draws the block)
        if (wide::float_geometry() && handled.count(p.model)) continue;  // (float geometry: the host made this entry)
        if (p.clipped && !p.queued && !p.offscreen && !p.side && !full) continue;  // the bucket refused it
        if (p.near_group && p.near_group == last_group) continue;         // (the cut's other piece)
        last_group = p.near_group;
        gfx::Vdp1Poly3D g{};
        if (!fill_poly(p, g)) continue;
        g.corner[0][3] = float(p.half_y);  // (its view's rows: the walk clips to them)
        if (!p.billboard) g.corner[2][3] = car_class(p.model_addr);  // (hides dust by depth; car_class)
        if (p.queued) {
            g.anchor = std::uint32_t(p.unit) * 8;
        } else if (!anchor_of(std::uint32_t(p.cpu) << 8 | p.chain, modern_key(p), g.anchor)) {
            continue;  // no command of its chain shown
        }
        polys.push_back(g);
        source.push_back(modern_key(p));
        cls.push_back(p.particle ? 1 : 0);
        info.push_back({p.model_addr, 'c', p.billboard, false, p.block_model != 0});
    }
    // (float geometry) A host polygon of a model entry the game also drew takes the place of the game's own copy of it
    // (the queued polygon of the same entry with the same corners): the game's draw order exactly, so a dust card of
    // another chain stays over or under the car as the game has it. The others (the game culled or refused them) are
    // anchored by their key below.
    std::unordered_map<std::uint32_t, std::vector<const wide::Polygon*>> twins;
    if (wide::float_geometry())
        for (const wide::Polygon& q : frame.polygons)
            if (q.queued && q.has_view && !q.offset_model && !q.near_group && handled.count(q.model))
                twins[q.model].push_back(&q);
    // Both lists are in the model's polygon order (the game's less its culls), so the search starts after the last
    // twin found in the entry: about one compare per polygon.
    std::unordered_map<std::uint32_t, std::size_t> cursor;
    const auto twin_of = [&twins, &cursor](const wide::HostPoly& h) -> const wide::Polygon* {
        if (!h.entry) return nullptr;
        const auto it = twins.find(h.entry);
        if (it == twins.end()) return nullptr;
        const auto& list = it->second;
        std::size_t& at = cursor[h.entry];
        for (std::size_t n = 0; n < list.size(); ++n) {
            const std::size_t i = (at + n) % list.size();
            const wide::Polygon* q = list[i];
            bool eq = true;
            for (int k = 0; k < 4 && eq; ++k)
                for (int c = 0; c < 3 && eq; ++c)
                    eq = std::fabs(h.corner[k][c] - q->view[q->corner[k]][c] / 65536.0f) < 1.0f / 256.0f;
            if (eq) {
                at = i + 1;
                return q;
            }
        }
        return nullptr;
    };
    // (float geometry) The same for the course: a host polygon of a course block that the game also queued (the same
    // block, chain and corners) takes the game's copy's place (D0005, worker AO: the forest start). Anchored by its key
    // alone, a block polygon went to the next command its chain queued, which can lie many buckets nearer, after the
    // other chain's car: the road then won over the car's lower half within the order window.
    std::unordered_map<std::uint64_t, std::vector<const wide::Polygon*>> course_twins;
    const auto course_id = [](std::uint32_t model, std::uint32_t cpu, std::uint32_t chain) {
        return std::uint64_t(model) << 16 | cpu << 8 | chain;
    };
    if (wide::float_geometry())
        for (const wide::Polygon& q : frame.polygons)
            if (q.queued && q.has_view && q.block_model && !q.offset_model)
                course_twins[course_id(q.block_model, q.cpu, q.chain)].push_back(&q);
    std::unordered_map<std::uint64_t, std::size_t> course_cursor;
    const auto course_twin_of = [&](const wide::HostPoly& h) -> const wide::Polygon* {
        if (h.entry || h.billboard || h.scenery) return nullptr;
        const std::uint64_t id = course_id(h.model, h.cpu, h.chain);
        const auto it = course_twins.find(id);
        if (it == course_twins.end()) return nullptr;
        const auto& list = it->second;
        std::size_t& at = course_cursor[id];
        for (std::size_t n = 0; n < list.size(); ++n) {
            const std::size_t i = (at + n) % list.size();
            const wide::Polygon* q = list[i];
            bool eq = true;
            for (int k = 0; k < 4 && eq; ++k) {
                const float* v = q->near_group ? q->orig[q->orig_corner[k]] : q->view[q->corner[k]];
                for (int c = 0; c < 3 && eq; ++c) eq = std::fabs(h.corner[k][c] - v[c] / 65536.0f) < 1.0f / 256.0f;
            }
            if (eq) {
                at = i + 1;
                return q;
            }
        }
        return nullptr;
    };
    // The host's own polygons (game/far.cpp: the full draw distance, the scenery the game culled at its 4:3 edges),
    // anchored as the side polygons are.
    for (const wide::HostPoly& h : frame.host) {
        if (h.offset) continue;  // (an offset entry's: a HUD model here, 2D; menu_models draws the menus' cars)
        gfx::Vdp1Poly3D g{};
        g.kind = (h.ctrl & 0xf) == 2 ? 0 : 1;
        if ((h.ctrl & 0xf) != 2 && (h.ctrl & 0xf) != 4) continue;
        g.pmod = h.pmod, g.colr = h.colr, g.srca = std::uint32_t(h.srca) * 8;
        g.tex_w = ((h.size >> 8) & 0x3f) * 8u, g.tex_h = h.size & 0xffu;
        g.flip = (h.ctrl >> 4) & 3u;
        g.gouraud_on = (g.pmod & 7) == 4 && h.has_gouraud ? 1 : 0;
        for (int i = 0; i < 4; ++i) g.gouraud[i] = h.gouraud[i] & 0x7fffu;
        for (int k = 0; k < 4; ++k)
            for (int c = 0; c < 3; ++c) g.corner[k][c] = h.corner[k][c];
        g.corner[0][3] = float(h.half_y);  // (its view's rows: the walk clips to them)
        if (!h.billboard) g.corner[2][3] = car_class(h.model);  // (hides dust by depth; car_class)
        g.corner[3][3] = h.fade;  // (far.cpp's backdrop rule: the share of its pixels dithered out)
        g.disc = h.disc;          // (far.cpp round_wheel: a wheel's side square cut to a circle)
        if (h.billboard) {
            float lo[2] = {1e30f, 1e30f}, hi[2] = {-1e30f, -1e30f};
            for (int k = 0; k < 4; ++k)
                for (int c = 0; c < 2; ++c) lo[c] = std::min(lo[c], g.corner[k][c]), hi[c] = std::max(hi[c], g.corner[k][c]);
            g.bias = 0.5f * std::max(hi[0] - lo[0], hi[1] - lo[1]);
            if (h.particle) g.corner[1][3] = 1.0f;  // (worker BF: dust the game culled at 4:3, as fill_poly's)
        } else if (h.scenery) {
            // Distinct surfaces (D0005 step 3): the depth test is plain for scenery (tolerance - bias = 0).
            g.bias = -gfx::kModernDepthTolerance;
        }
        g.focal = float(h.focal);
        g.near_plane = float(h.near_plane) / 65536.0f;
        std::tuple<std::int64_t, std::uint32_t> k{-std::int64_t((std::uint32_t(h.z) >> 10) & ~1u), h.seq};
        const wide::Polygon* q = twin_of(h);
        if (!q) q = course_twin_of(h);
        if (q) {
            g.anchor = std::uint32_t(q->unit) * 8;
            k = modern_key(*q);
        } else if (!anchor_of(std::uint32_t(h.cpu) << 8 | h.chain, k, g.anchor)) {
            continue;
        }
        polys.push_back(g);
        source.push_back(k);
        cls.push_back(h.particle ? 1 : (h.entry && !h.scenery && !h.billboard) ? 2 : 0);  // (host sprites: spectators,
                                                                                          // or culled dust)
        info.push_back({h.model, h.entry ? 'e' : 'h', h.billboard, h.scenery, false});
    }
    static const char* probe_env = std::getenv("STRATOS_PROBE");
    if (probe_env) {
        double r = 0;
        if (std::sscanf(probe_env, "%*llu,%*llu,%*lf,%*lf,%lf", &r) == 1 && r >= 0) probe(probe_env, polys, info);
    }
    // By anchor (the walk finds them), and at one anchor in the game's draw order of its chain (farther bucket first,
    // then queue order): the renderer draws them in the order the walk meets their anchors.
    // (A stable merge sort: the polygons come nearly in order, which it uses; an introsort of small keys measured
    // slower, 2026-12-13.)
    std::vector<std::size_t> idx(polys.size());
    for (std::size_t i = 0; i < idx.size(); ++i) idx[i] = i;
    std::stable_sort(idx.begin(), idx.end(), [&](std::size_t a, std::size_t b) {
        if (polys[a].anchor != polys[b].anchor) return polys[a].anchor < polys[b].anchor;
        return source[a] < source[b];
    });
    std::vector<gfx::Vdp1Poly3D> sorted;
    sorted.reserve(polys.size());
    for (std::size_t i : idx) sorted.push_back(polys[i]);
    polys.swap(sorted);
    if (probe_env) {  // (r < 0: the ray mode, in draw order)
        std::vector<ProbeInfo> info_sorted;
        for (std::size_t i : idx) {
            info_sorted.push_back(info[i]);
            info_sorted.back().bucket = std::get<0>(source[i]), info_sorted.back().seq = std::get<1>(source[i]);
        }
        double r = 0;
        if (std::sscanf(probe_env, "%*llu,%*llu,%*lf,%*lf,%lf", &r) == 1 && r < 0) probe(probe_env, polys, info_sorted, vram);
    }
    static const bool dust_dbg = std::getenv("STRATOS_DUST_DBG") != nullptr;
    if (dust_dbg) {
        std::vector<std::uint8_t> c(idx.size());
        for (std::size_t i = 0; i < idx.size(); ++i) c[i] = cls[idx[i]];
        dust_debug(vram, polys, c);
    }
}

}  // namespace

void menu_models(const std::uint8_t* vram, std::vector<gfx::Vdp1Poly3D>& out) {
    out.clear();
    for (const wide::Frame& f : wide::sealed()) {
        std::size_t queued = 0, same = 0;
        for (const wide::Polygon& p : f.polygons) {
            if (!p.queued) continue;
            ++queued;
            same += shown(vram, p);
        }
        if (!queued || same != queued) continue;
        // One view centre per model (D0005, worker AO: car select's polygon fighting). The game projects every vertex
        // of an offset model with the same screen offset (0x06019590: the projection, truncated, plus +160 / +162), so
        // the model has one centre. Placing each polygon by its own corner A (rounded to a dot) moved neighbouring
        // polygons apart by up to a dot (6.75 pixels at 4K): seams, overlaps and the background between them. The
        // centre is the mean over the model's corners of the command's point less the projection (plus half a dot,
        // the dot's centre); each polygon carries it relative to its own corner A (Vdp1Poly3D::cx, cy), and the walk
        // (vdp1_list.cpp QuadEmit::model) adds A's place in the list's coordinates.
        struct Sum {
            double x = 0, y = 0;
            std::uint64_t n = 0;
        };
        std::unordered_map<std::uint32_t, Sum> centre;
        const auto cmd_pt = [](const wide::Polygon& p, int k, int& x, int& y) {
            x = std::int16_t(p.out[std::size_t(12 + 4 * k)] << 8 | p.out[std::size_t(13 + 4 * k)]);
            y = std::int16_t(p.out[std::size_t(14 + 4 * k)] << 8 | p.out[std::size_t(15 + 4 * k)]);
        };
        std::vector<const wide::Polygon*> taken;
        if (const char* e = std::getenv("STRATOS_MENU_DUMP")) {  // (debug: field,x,y: the menu's polygons at a dot)
            unsigned long long field = 0;
            int qx = 0, qy = 0;
            if (std::sscanf(e, "%llu,%d,%d", &field, &qx, &qy) == 3 && field == sat::machine().field) {
                int n = 0;
                std::fprintf(stderr, "menu frame %llu: %zu polygons\n", static_cast<unsigned long long>(f.id),
                             f.polygons.size());
                for (const wide::Polygon& p : f.polygons) {
                    ++n;
                    if (!p.offset_model) continue;
                    int x[4], y[4], lo[2] = {9999, 9999}, hi[2] = {-9999, -9999};
                    for (int k = 0; k < 4; ++k) {
                        cmd_pt(p, k, x[k], y[k]);
                        lo[0] = std::min(lo[0], x[k]), hi[0] = std::max(hi[0], x[k]);
                        lo[1] = std::min(lo[1], y[k]), hi[1] = std::max(hi[1], y[k]);
                    }
                    if (qx > -9000 && p.queued &&
                        (qx < lo[0] - 1 || qx > hi[0] + 1 || qy < lo[1] - 1 || qy > hi[1] + 1))
                        continue;
                    std::fprintf(stderr,
                                 "menu #%d model %08x q %d view %d near %u clipped %d tri %d units %u pmod %04x colr "
                                 "%04x pts (%d,%d) (%d,%d) (%d,%d) (%d,%d) z %.4f %.4f %.4f %.4f\n",
                                 n, p.model_addr, p.queued, p.has_view, p.near_group, p.clipped, p.triangle, p.units,
                                 unsigned(p.out[4] << 8 | p.out[5]), unsigned(p.out[6] << 8 | p.out[7]), x[0], y[0],
                                 x[1], y[1], x[2], y[2], x[3], y[3], double(p.view[p.corner[0]][2]) / 65536.0,
                                 double(p.view[p.corner[1]][2]) / 65536.0, double(p.view[p.corner[2]][2]) / 65536.0,
                                 double(p.view[p.corner[3]][2]) / 65536.0);
                }
            }
        }
        for (const wide::Polygon& p : f.polygons) {
            if (!p.queued || !p.offset_model || !p.has_view || p.near_group) continue;
            taken.push_back(&p);
            Sum& s = centre[p.model];
            for (int k = 0; k < 4; ++k) {
                const float* v = p.view[p.corner[k]];
                if (!(v[2] > 0)) continue;
                int x, y;
                cmd_pt(p, k, x, y);
                s.x += x + 0.5 - double(p.focal) * v[0] / v[2];
                s.y += y + 0.5 + double(p.focal) * v[1] / v[2];
                ++s.n;
            }
        }
        // (float geometry; worker BG, D0005 "Polygon fighting on close cars") A model the host made from its data
        // (far.cpp offset_entry: every polygon, the facing test in float) is drawn from those polygons: one that
        // equals a captured polygon of the model (the same corners) at that polygon's command, the others (the game's
        // whole-dot facing test culled them: the holes at the car's silhouette) at the command before them in the
        // model. The model's captured polygons then only give the centre and take their commands' places.
        std::unordered_map<std::uint32_t, std::vector<const wide::HostPoly*>> made;
        static const bool captured_only = std::getenv("STRATOS_MENU_CAPTURED") != nullptr;  // (debug: as before BG)
        if (wide::float_geometry() && !captured_only)
            for (const wide::HostPoly& h : f.host)
                if (h.offset && h.entry && ((h.ctrl & 0xf) == 2 || (h.ctrl & 0xf) == 4)) made[h.entry].push_back(&h);
        std::unordered_map<std::uint32_t, std::vector<const wide::Polygon*>> of_model;
        for (const wide::Polygon* pp : taken)
            if (made.count(pp->model)) of_model[pp->model].push_back(pp);
        for (const auto& [model, list] : of_model) {
            const Sum& s = centre[model];
            const auto place = [&](gfx::Vdp1Poly3D& g, const wide::Polygon& at) {
                int ax, ay;
                cmd_pt(at, 0, ax, ay);
                g.anchor = std::uint32_t(at.unit) * 8;
                g.cx = float(s.x / double(s.n) - ax), g.cy = float(s.y / double(s.n) - ay);
            };
            if (!s.n) {  // (no corner in front: as captured)
                made.erase(model);
                continue;
            }
            for (const wide::Polygon* q : list) {
                gfx::Vdp1Poly3D none{};
                none.kind = gfx::kPolyNone;
                none.anchor = std::uint32_t(q->unit) * 8;
                out.push_back(none);
            }
            std::size_t cursor = 0;
            const wide::Polygon* last = list.front();
            for (const wide::HostPoly* hp : made[model]) {
                const wide::HostPoly& h = *hp;
                gfx::Vdp1Poly3D g{};
                g.kind = (h.ctrl & 0xf) == 2 ? 0 : 1;
                g.pmod = h.pmod, g.colr = h.colr, g.srca = std::uint32_t(h.srca) * 8;
                g.tex_w = ((h.size >> 8) & 0x3f) * 8u, g.tex_h = h.size & 0xffu;
                g.flip = (h.ctrl >> 4) & 3u;
                g.gouraud_on = (g.pmod & 7) == 4 && h.has_gouraud ? 1 : 0;
                for (int i = 0; i < 4; ++i) g.gouraud[i] = h.gouraud[i] & 0x7fffu;
                for (int k = 0; k < 4; ++k)
                    for (int c = 0; c < 3; ++c) g.corner[k][c] = h.corner[k][c];
                if (!(g.corner[0][2] > 0.0f)) continue;
                g.corner[2][3] = 1.0f;  // (a car's part: vdp1m.hlsl kCarWindow)
                g.focal = float(h.focal);
                g.near_plane = float(h.near_plane) / 65536.0f;
                g.seen = gfx::kPolySeen;
                bool twin = false;
                for (std::size_t n = 0; n < list.size(); ++n) {
                    const std::size_t i = (cursor + n) % list.size();
                    const wide::Polygon* q = list[i];
                    bool eq = true;
                    for (int k = 0; k < 4 && eq; ++k)
                        for (int c = 0; c < 3 && eq; ++c)
                            eq = std::fabs(h.corner[k][c] - q->view[q->corner[k]][c] / 65536.0f) < 1.0f / 256.0f;
                    if (eq) {
                        cursor = i + 1;
                        last = q;
                        twin = true;
                        break;
                    }
                }
                if (!twin) {
                    // A polygon the game culled that float keeps: one that fills a hole at the silhouette, or a face
                    // seen edge-on (a pillar's side: 5 dots long, 0.1 wide), which float would draw as a hairline
                    // across the parts behind it. The second kind stays culled: thinner than a quarter of a dot (its
                    // area over its longest edge), where the game's whole-dot test never shows a face.
                    double px[4], py[4], area = 0, longest = 0;
                    bool front = true;
                    for (int k = 0; k < 4; ++k) {
                        front = front && h.corner[k][2] > 0.0f;
                        px[k] = s.x / double(s.n) + double(h.focal) * h.corner[k][0] / h.corner[k][2];
                        py[k] = s.y / double(s.n) - double(h.focal) * h.corner[k][1] / h.corner[k][2];
                    }
                    for (int k = 0; k < 4; ++k) {
                        area += px[k] * py[(k + 1) & 3] - px[(k + 1) & 3] * py[k];
                        longest = std::max(longest, std::hypot(px[(k + 1) & 3] - px[k], py[(k + 1) & 3] - py[k]));
                    }
                    const bool sliver = front && std::fabs(area) / 2 < 0.25 * longest;
                    if (std::getenv("STRATOS_MENU_DUMP"))  // (debug: the polygons the game culled)
                        std::fprintf(stderr,
                                 "menu host field %llu model %08x colr %04x pmod %04x area %.3f pts (%.1f,%.1f) "
                                 "(%.1f,%.1f) (%.1f,%.1f) (%.1f,%.1f) z %.3f %.3f %.3f %.3f\n",
                                 static_cast<unsigned long long>(sat::machine().field), model, unsigned(h.colr),
                                 unsigned(h.pmod), area / 2, px[0], py[0], px[1], py[1], px[2], py[2], px[3], py[3],
                                 double(h.corner[0][2]), double(h.corner[1][2]), double(h.corner[2][2]),
                                 double(h.corner[3][2]));
                    if (sliver) continue;
                }
                place(g, *last);
                out.push_back(g);
            }
        }
        for (const wide::Polygon* pp : taken) {
            const wide::Polygon& p = *pp;
            if (made.count(p.model)) continue;  // (the host's polygons above)
            gfx::Vdp1Poly3D g{};
            if (!fill_poly(p, g)) continue;
            g.anchor = std::uint32_t(p.unit) * 8;
            g.seen = gfx::kPolySeen;
            // A menu's model is a car (car select, the result screens, the name entry): its parts against each other
            // by depth, the game's order only for faces lying on one another (vdp1m.hlsl kCarWindow; worker BG).
            if (!p.billboard) g.corner[2][3] = 1.0f;
            const Sum& s = centre[p.model];
            int ax, ay;
            cmd_pt(p, 0, ax, ay);
            if (s.n) g.cx = float(s.x / double(s.n) - ax), g.cy = float(s.y / double(s.n) - ay);
            else g.cx = g.cy = std::nanf("");  // (no corner in front: the walk places it by A as before)
            out.push_back(g);
        }
        std::stable_sort(out.begin(), out.end(),
                         [](const gfx::Vdp1Poly3D& a, const gfx::Vdp1Poly3D& b) { return a.anchor < b.anchor; });
        return;
    }
}

bool build_wide(const std::uint8_t* vram, const gfx::Vdp2View& vdp2, int width, int height, int margin, int hud,
                gfx::Vdp1Wide& out, WideStats* stats, bool modern, const std::vector<std::array<int, 4>>* hud_cells) {
    if (stats) ++stats->pictures;
    static std::uint64_t serial = 0;
    // Afresh, but the 3D polygons' storage is kept (thousands of them in a race: no regrowth every field).
    std::vector<gfx::Vdp1Poly3D> keep = std::move(out.polys);
    keep.clear();
    out = {};
    out.polys = std::move(keep);
    out.serial = ++serial;
    out.width = width;
    out.margin = margin;
    out.hud = hud;
    out.vdp2_hud_layers = vdp2_hud_layers(vdp2.regs);
    if (hud == 0) {
        if (hud_cells) out.hud_boxes = *hud_cells;
        else wide_hud_cells(vdp2.regs, vdp2.vram, out.vdp2_hud_layers, width, height, out.hud_boxes);
    }
    // Sega Rally's race HUD, element by element (D0005's table): the speed and "MPH" below the middle-left belong to
    // the tachometer's instrument and go left with it; the rest follow the centre rule (time and lap panels left,
    // position and best times right, the countdown and messages centred).
    out.anchor_regions.push_back({width * 96 / 352, height * 176 / 224, width * 170 / 352, height - 1, 0});
    out.anchor_regions.push_back({width * 96 / 352, height * 64 / 224, width * 170 / 352, height * 111 / 224, 0});  // 2P top
    // The captured frame whose queued polygons are the shown list's.
    const wide::Frame* frame = nullptr;
    for (const wide::Frame& f : wide::sealed()) {
        std::size_t queued = 0, same = 0, clipped = 0;
        for (const wide::Polygon& p : f.polygons) {
            if (!p.queued) continue;
            ++queued;
            clipped += p.clipped && !p.offset_model;
            same += shown(vram, p);
        }
        if (queued && same == queued) {
            if (clipped >= 20) frame = &f;  // a 3D scene (the course's clipped polygons); else 2D: shown 4:3
            break;
        }
    }
    if (!frame) {
        if (stats) ++stats->unmatched;
        return false;
    }
    for (const wide::Polygon& p : frame->polygons)
        if (p.queued && !p.offset_model)
            for (int c = 0; c < p.units / 4; ++c) out.scene.push_back(std::uint32_t(p.unit) * 8 + 32u * std::uint32_t(c));
    std::sort(out.scene.begin(), out.scene.end());
    if (modern) {
        out.modern = true;
        static const bool timed = std::getenv("STRATOS_MODERN_MS") != nullptr;  // (debug: the build's cost)
        const auto t0 = std::chrono::steady_clock::now();
        modern_polys(*frame, out.polys, vram);
        if (timed) {
            static std::vector<double> ms;
            ms.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
            if (ms.size() % 10 == 0) {
                std::vector<double> s = ms;
                std::sort(s.begin(), s.end());
                std::fprintf(stderr, "modern_polys: %zu builds, median %.3f ms, p99 %.3f ms, max %.3f ms\n", s.size(),
                             s[s.size() / 2], s[s.size() * 99 / 100], s.back());
            }
        }
        if (stats) {
            ++stats->widened;
            stats->scene += out.scene.size();
        }
        return true;
    }
    // The side commands: clipped polygons past the 4:3 screen that the game dropped or cut at its edges, clipped again
    // against the wider extents, anchored in the list's order.
    std::vector<const wide::Polygon*> order;
    for (const wide::Polygon& s : frame->polygons)
        if ((s.clipped || s.side) && !s.offset_model) order.push_back(&s);
    std::stable_sort(order.begin(), order.end(),
                     [](const wide::Polygon* a, const wide::Polygon* b) { return key(*a) < key(*b); });
    // The screen's half extents (a side run's plain polygon has none of its own).
    int screen_hx = 176, screen_hy = 120;
    for (const wide::Polygon& q : frame->polygons)
        if (q.clipped && q.queued) {
            screen_hx = game::clip::x(q.extents), screen_hy = game::clip::y(q.extents);
            break;
        }
    for (const wide::Polygon* sp : order) {
        const wide::Polygon& s = *sp;
        const int hx = s.clipped ? game::clip::x(s.extents) : screen_hx;
        const int hy = s.clipped ? game::clip::y(s.extents) : screen_hy;
        const int n = s.triangle ? 3 : 4;
        int x0 = 1 << 30, x1 = -(1 << 30), y0 = 1 << 30, y1 = -(1 << 30);
        for (int i = 0; i < n; ++i) {
            const int x = game::clip::x(s.pts[i]), y = game::clip::y(s.pts[i]);
            x0 = std::min(x0, x), x1 = std::max(x1, x), y0 = std::min(y0, y), y1 = std::max(y1, y);
        }
        if (!(x1 > hx || -hx > x0)) continue;  // within the 4:3 columns: the game's own command is it
        if (y0 > hy || -hy > y1) continue;      // above or below the view
        // A queued polygon past the 4:3 columns: drawn whole by the game's command (the guard band's path within its
        // band), else cut by the game (at the screen's edges, or at the guard band): redrawn from its set-up, clipped
        // against the wide extents, in place of the game's pieces.
        if (s.queued && (s.attr & 0x40) && !(x1 >= s.guard_x || -s.guard_x >= x0)) continue;
        if (s.queued) {
            std::array<std::uint8_t, 96> cmds{};
            const int units = wide::clip(s, hx + margin, hy, s.guard_x + margin, s.guard_y, cmds, false);
            if (units == 0) continue;
            const std::uint32_t at = std::uint32_t(s.unit) * 8;
            for (int c = 0; c < s.units / 4; ++c) out.suppressed.push_back(at + 32u * std::uint32_t(c));
            for (int c = 0; c < units / 4; ++c) {
                gfx::Vdp1Command cmd{};
                std::copy_n(cmds.begin() + c * 32, 32, cmd.b);
                cmd.has_gouraud = s.has_gouraud;
                std::copy_n(s.gouraud, 4, cmd.gouraud);
                out.replace.emplace_back(at, cmd);
            }
            if (stats) ++stats->replaced;
            continue;
        }
        std::array<std::uint8_t, 96> cmds{};
        int units = 4;
        if (s.clipped) units = wide::clip(s, hx + margin, hy, s.guard_x + margin, s.guard_y, cmds, false);
        else cmds = s.out;  // a side run's plain polygon: whole, the strips clip it
        if (units == 0) continue;
        std::uint32_t at = 0;
        bool is_after = false;
        if (s.queued) {
            at = std::uint32_t(s.unit) * 8;
        } else {
            const wide::Polygon* next = nullptr;
            const wide::Polygon* last = nullptr;
            for (const wide::Polygon& q : frame->polygons) {
                if (!q.clipped || !q.queued || q.cpu != s.cpu || q.chain != s.chain) continue;
                if (key(q) > key(s) && (!next || key(q) < key(*next))) next = &q;
                if (!last || key(q) > key(*last)) last = &q;
            }
            if (next) at = std::uint32_t(next->unit) * 8;
            else if (last) at = (std::uint32_t(last->unit) + std::uint32_t(last->units) - 4) * 8, is_after = true;
            else continue;
        }
        for (int c = 0; c < units / 4; ++c) {
            gfx::Vdp1Command cmd{};
            std::copy_n(cmds.begin() + c * 32, 32, cmd.b);
            cmd.has_gouraud = s.has_gouraud;
            std::copy_n(s.gouraud, 4, cmd.gouraud);
            (is_after ? out.after : out.before).emplace_back(at, cmd);
        }
        if (stats) stats->side += std::uint64_t(units / 4);
        if (stats && s.side) stats->side_run += std::uint64_t(units / 4);
    }
    const auto by_address = [](const auto& a, const auto& b) { return a.first < b.first; };
    std::stable_sort(out.before.begin(), out.before.end(), by_address);
    std::stable_sort(out.after.begin(), out.after.end(), by_address);
    std::stable_sort(out.replace.begin(), out.replace.end(), by_address);
    std::sort(out.suppressed.begin(), out.suppressed.end());
    if (stats) {
        ++stats->widened;
        stats->scene += out.scene.size();
    }
    return true;
}

}  // namespace stratos::app
