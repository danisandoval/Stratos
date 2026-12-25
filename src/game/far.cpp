// The host-drawn geometry of the modern renderer (wide.h set_host_draw; D0005 decision 8, worker AE).
//
// Read-only: game memory is read straight from work RAM (no G<>, no fault records, no SatStack), nothing is written to
// it and no game code runs. Every value the game computes on the way (its matrices, vertex transforms, light levels,
// back-face test, depth keys, command words) is computed again here with the game's own integer steps, so a polygon
// the host makes is the polygon the game would have made.
//
// - Full draw distance: once per course, the course's block models (the 128-slot table at 0x06048000) are copied into
//   host arrays (models are cached by address; the cache is dropped when the slots change). Each frame, for each view
//   the game drew its course blocks in (0x060187c0 / 0x06018750: the view's matrix, near plane, focal and chain),
//   every block model on the widened screen is transformed with that matrix and its polygons the game did not draw
//   (its clipper or near-plane path never saw them: other blocks, the far plane, the polygon budget, the command
//   space) are emitted. The scenery of the blocks absent from the game's scenery list is drawn from its 64-byte
//   object nodes, read as they are (their handlers do not run, so their state is the game's). A block out of the
//   game's list whose lowest vertex stands high above the horizon (it would float in the painted backdrop's sky) is
//   left out with its scenery, fading when it changes state on screen ("The backdrop rule", worker AP).
// - Culled scenery: a scenery handler whose sphere test failed (0x0601d8d4) calls culled() with its matrix at the
//   test; the object is drawn when it is on the widened screen (and, with full distance, past the depth limit 250),
//   by the same steps the handler takes after the test. The game steps an animated object's frame only when it draws
//   it (0x0601ce8c), so its frame comes from a host animation clock (worker AG, below), and the game's own draw of
//   such an object is replaced by the host's when the two frames differ.
#include "game/far.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <unordered_map>
#include <unordered_set>

#include "game/fixed.h"
#include "game/hw.h"
#include "game/rate.h"
#include "sat/machine.h"

namespace stratos::game::wide {

namespace {

constexpr std::uint32_t kMaster = 0x060d1400, kSlave = 0x060d1c00, kCommands = 0x060c0000;

bool g_modern = false, g_full = false, g_check = false;
bool g_float_geo = false;  // (D0005 step 2) [video] geometry = float, as set by set_float_geometry
double g_aspect = 4.0 / 3.0;
HostStats g_stats;
HostCheck g_hcheck;
// D0005 step 1 (debug counts): the float keeps of the other 3D models, by the model's address (current_model_addr).
std::unordered_map<std::uint32_t, std::uint64_t> g_keep_models;
// (D0005 step 2) The model entries the host made this frame (object_entry), into Frame::handled at the seal.
std::vector<std::uint32_t> g_handled;
// (D0005 step 2) The race cars' part models (car_desc).
std::unordered_set<std::uint32_t> g_car_models;
std::unordered_set<std::uint32_t> g_car_solid;  // of those, the solid parts (body, extra, wheels; not the shadow)
std::unordered_set<std::uint32_t> g_car_wheel;  // of those, the wheels (wheel_car_model)

// ---- Reads (work RAM high and low, big-endian; nothing else) ----------------------------------------------------

const std::uint8_t* g_h = nullptr;
const std::uint8_t* g_l = nullptr;
bool g_bad = false;  // a read fell outside work RAM in this pass

void bind() {
    auto& mem = sat::machine().mem;
    g_h = mem.wram_h.size() >= 0x100000 ? mem.wram_h.data() : nullptr;
    g_l = mem.wram_l.size() >= 0x100000 ? mem.wram_l.data() : nullptr;
}

const std::uint8_t* ram(std::uint32_t a, std::uint32_t n) {
    a &= 0x0fffffffu;  // (the cache-through mirror)
    if (g_h && a >= 0x06000000u && a + n <= 0x06100000u) return g_h + (a - 0x06000000u);
    if (g_l && a >= 0x00200000u && a + n <= 0x00300000u) return g_l + (a - 0x00200000u);
    g_bad = true;
    return nullptr;
}
std::uint8_t u8(std::uint32_t a) {
    const auto* p = ram(a, 1);
    return p ? p[0] : 0;
}
std::uint16_t u16(std::uint32_t a) {
    const auto* p = ram(a, 2);
    return p ? std::uint16_t(p[0] << 8 | p[1]) : 0;
}
std::uint32_t u32(std::uint32_t a) {
    const auto* p = ram(a, 4);
    return p ? std::uint32_t(p[0]) << 24 | std::uint32_t(p[1]) << 16 | std::uint32_t(p[2]) << 8 | p[3] : 0;
}
std::int16_t s16(std::uint32_t a) { return std::int16_t(u16(a)); }
std::int32_t s32(std::uint32_t a) { return std::int32_t(u32(a)); }
std::int8_t s8(std::uint32_t a) { return std::int8_t(u8(a)); }

std::int32_t add(std::int32_t a, std::int32_t b) { return std::int32_t(std::uint32_t(a) + std::uint32_t(b)); }

// ---- The game's matrix steps on a host copy (src/game/code_06017.cpp, fixed.h) ----------------------------------

struct Mat {
    std::int32_t m[12];
};

Mat read_mat(std::uint32_t a) {
    Mat r{};
    for (std::uint32_t i = 0; i < 12; ++i) r.m[i] = s32(a + 4 * i);
    return r;
}

// 0x06017dd0 / 0x06017dbc
void translate(Mat& t, std::int32_t x, std::int32_t y, std::int32_t z) {
    for (int row = 0; row < 3; ++row) {
        std::int32_t* r = t.m + row * 4;
        r[3] = add(sh2::mid(std::int64_t(r[0]) * x + std::int64_t(r[1]) * y + std::int64_t(r[2]) * z), r[3]);
    }
}
void translate_at(Mat& t, std::uint32_t v) { translate(t, s32(v), s32(v + 4), s32(v + 8)); }

// 0x06017ebc
void scale(Mat& t, std::int32_t sx, std::int32_t sy, std::int32_t sz) {
    for (int row = 0; row < 3; ++row) {
        std::int32_t* r = t.m + row * 4;
        r[0] = sh2::fixmul(r[0], sx), r[1] = sh2::fixmul(r[1], sy), r[2] = sh2::fixmul(r[2], sz);
    }
}

// matrix::rotate_matrix with matrix::sin_cos's table (0x060A15A0)
void rotate(Mat& t, int a, int b, std::int32_t angle) {
    const std::uint32_t e = 0x060a15a0 + ((std::uint32_t(angle) >> 2) & 0x3ffc);
    const std::int32_t s = std::int32_t(s16(e)) * 4, c = std::int32_t(s16(e + 2)) * 4;
    for (int row = 0; row < 3; ++row) {
        std::int32_t* r = t.m + row * 4;
        const std::int32_t va = r[a], vb = r[b];
        r[a] = sh2::mid(std::int64_t(c) * va - std::int64_t(s) * vb);
        r[b] = sh2::mid(std::int64_t(s) * va + std::int64_t(c) * vb);
    }
}
void rot_x(Mat& t, std::int32_t angle) { rotate(t, 1, 2, angle); }  // 0x06017f76
void rot_y(Mat& t, std::int32_t angle) { rotate(t, 2, 0, angle); }  // 0x06017fc2
void rot_z(Mat& t, std::int32_t angle) { rotate(t, 0, 1, angle); }  // 0x06018012

// ---- Models (cached by address) ---------------------------------------------------------------------------------

struct HPoly {
    std::uint16_t attr = 0, colour = 0;
    std::uint16_t v[4] = {};
    std::int32_t normal[3] = {};  // (0x06018be0: the words shifted up 2 bits)
    float disc = 0;  // (round_wheel) a side square's round cut-out, in half its size (HostPoly::disc); 0 none
};

struct HostModel {
    bool ok = false;
    std::vector<std::int16_t> xyz;          // vertices (3 words each)
    std::vector<std::int32_t> vnormal;      // vertex normals (0x06019718), 3 each, when the model has them
    std::vector<HPoly> polys;
    std::uint32_t tex = 0;                  // the texture table (+12, past its 8-byte header)
    float centre[3] = {}, radius = 0;       // model units
    std::uint32_t y_min = 0, y_max = 0;     // the vertices lowest and highest in Y (the backdrop rule's quick test)
};

std::unordered_map<std::uint32_t, HostModel> g_models;  // by address and kind (sprite: bit 0)

const HostModel& model_of(std::uint32_t model, bool sprite) {
    const std::uint32_t key = model | (sprite ? 1u : 0u);
    auto it = g_models.find(key);
    if (it != g_models.end()) return it->second;
    HostModel& h = g_models[key];
    g_bad = false;
    const int nv = s16(model);
    const int np = sprite ? 1 : s16(model + 2);
    if (nv <= 0 || nv > 8192 || np <= 0 || np > 8192 || g_bad) return h;
    const std::uint32_t src = u32(model + 4);
    h.xyz.resize(std::size_t(nv) * 3);
    for (int i = 0; i < nv * 3; ++i) h.xyz[std::size_t(i)] = s16(src + 2 * std::uint32_t(i));
    if (!sprite) {
        const std::int32_t normals = s32(model + 16);
        if (normals > 0) {
            h.vnormal.resize(std::size_t(nv) * 3);
            for (int i = 0; i < nv * 3; ++i)
                h.vnormal[std::size_t(i)] = std::int32_t(s16(std::uint32_t(normals) + 2 * std::uint32_t(i))) * 4;
        }
    }
    h.tex = u32(model + 12) + 8;
    std::uint32_t s = u32(model + 8);
    h.polys.resize(std::size_t(np));
    for (HPoly& p : h.polys) {
        p.attr = u16(s), p.colour = u16(s + 2);
        s += 4;
        const int n = (p.attr & 1) ? 3 : 4;
        for (int i = 0; i < n; ++i) {
            const std::int16_t off = s16(s + 2 * std::uint32_t(i));
            if (off < 0 || (off & 15) || off / 16 >= nv) return h;  // (not a model: kept empty)
            p.v[i] = std::uint16_t(off / 16);
        }
        if (n == 3) p.v[3] = p.v[2];
        s += 2 * std::uint32_t(n);
        if (p.attr & 0x20) {
            for (int i = 0; i < 3; ++i) p.normal[i] = std::int32_t(s16(s + 2 * std::uint32_t(i))) * 4;
            s += 6;
        }
    }
    if (g_bad) return h;
    float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f};
    for (int i = 0; i < nv; ++i)
        for (int c = 0; c < 3; ++c) {
            const float v = h.xyz[std::size_t(i) * 3 + std::size_t(c)];
            lo[c] = std::min(lo[c], v), hi[c] = std::max(hi[c], v);
        }
    for (int c = 0; c < 3; ++c) h.centre[c] = 0.5f * (lo[c] + hi[c]);
    for (int i = 0; i < nv; ++i) {
        if (h.xyz[std::size_t(i) * 3 + 1] < h.xyz[std::size_t(h.y_min) * 3 + 1]) h.y_min = std::uint32_t(i);
        if (h.xyz[std::size_t(i) * 3 + 1] > h.xyz[std::size_t(h.y_max) * 3 + 1]) h.y_max = std::uint32_t(i);
    }
    for (int i = 0; i < nv; ++i) {
        float d2 = 0;
        for (int c = 0; c < 3; ++c) {
            const float d = h.xyz[std::size_t(i) * 3 + std::size_t(c)] - h.centre[c];
            d2 += d * d;
        }
        h.radius = std::max(h.radius, std::sqrt(d2));
    }
    h.ok = true;
    return h;
}

// ---- Round wheels (owner, 2026-12-12; D0005 "Round wheels") --------------------------------------------------------
// A race car's wheel model is a tread of six flat untextured quads around its axle (model X), a hexagonal prism, and
// two textured squares on its sides holding the round tyre and rim. In the enhanced renderer (float geometry) the host
// draws the tread with kRoundSides sides of the same width, colour and winding, in the place of the six, at the radius
// the side squares' tyre texture covers (side_tyre_radius); the sides are unchanged. A model whose tread is not that
// prism is drawn as it is. The game's model data and its own polygons are untouched (read-only; original mode and the
// oracle never come here).
constexpr int kRoundSides = 96;  // (owner, 2026-12-13: "truly round"; under half a pixel off a circle 1600 wide)
std::unordered_map<std::uint32_t, HostModel> g_round;  // by the wheel model's address (not ok: drawn as it is)

// Off for the checks that compare the host's polygons with the game's (STRATOS_OBJ_CHECK, STRATOS_CAR_CHECK), and with
// STRATOS_WHEELS=game (developer: the game's own wheels, for comparisons).
bool round_wheels_on() {
    static const bool on = [] {
        const char* w = std::getenv("STRATOS_WHEELS");
        return !std::getenv("STRATOS_OBJ_CHECK") && !std::getenv("STRATOS_CAR_CHECK") && !(w && std::strcmp(w, "game") == 0);
    }();
    return on;
}

// A wheel's side square (all four corners at one side, |X| = w, centred on the axle): the radius in model units of
// the largest circle about the axle its texture covers with opaque texels, read from VDP1 VRAM (code 0 is clear unless
// the polygon's mode sets SPD; end codes are not met). Half a texel is kept back for the bilinear filter's fringe.
// Infinity for any other polygon.
double side_tyre_radius(const HostModel& h, const HPoly& p, double w) {
    constexpr double kNone = 1e30;
    double ylo = 1e9, yhi = -1e9, zlo = 1e9, zhi = -1e9;
    for (int k = 0; k < 4; ++k) {
        const double x = h.xyz[std::size_t(p.v[k]) * 3], y = h.xyz[std::size_t(p.v[k]) * 3 + 1],
                     z = h.xyz[std::size_t(p.v[k]) * 3 + 2];
        if (std::fabs(std::fabs(x) - w) > 1 || x * h.xyz[std::size_t(p.v[0]) * 3] <= 0) return kNone;
        ylo = std::min(ylo, y), yhi = std::max(yhi, y), zlo = std::min(zlo, z), zhi = std::max(zhi, z);
    }
    if (std::fabs(ylo + yhi) > 2 || std::fabs(zlo + zhi) > 2 || yhi < 1 || zhi < 1) return kNone;
    const std::uint32_t t = h.tex + std::uint32_t(std::int32_t(std::int16_t(p.colour)));
    const unsigned pmod = u16(t), srca = unsigned(u16(t + 4)) * 8, size = u16(t + 6);
    const unsigned tw = ((size >> 8) & 0x3f) * 8, th = size & 0xff, mode = (pmod >> 3) & 7;
    if (tw == 0 || th == 0 || mode > 5) return kNone;
    if (pmod & 0x40) return std::min(yhi, zhi);  // (SPD: every texel drawn)
    const auto& vram = sat::machine().mem.vdp1_vram;
    const auto byte = [&vram](std::size_t a) { return unsigned(vram[a % vram.size()]); };
    // The texture's axes against the square's Y and Z depend on its corner order and flip: both are tried, the
    // smaller radius kept.
    double best = kNone;
    for (int swap = 0; swap < 2; ++swap) {
        const double su = 2 * (swap ? yhi : zhi) / tw, sv = 2 * (swap ? zhi : yhi) / th;
        double r = std::min(tw * su, th * sv) / 2;  // (all opaque: the square's inscribed circle)
        for (unsigned y = 0; y < th; ++y)
            for (unsigned x = 0; x < tw; ++x) {
                const std::size_t i = std::size_t(y) * tw + x;
                const unsigned code = mode <= 1   ? (byte(srca + i / 2) >> ((x & 1) ? 0 : 4)) & 15
                                      : mode <= 4 ? byte(srca + i)
                                                  : byte(srca + 2 * i) << 8 | byte(srca + 2 * i + 1);
                if (code != 0) continue;
                const double cu = tw / 2.0, cv = th / 2.0;  // (the texel's nearest point to the centre)
                const double du = std::max({0.0, x - cu, cu - (x + 1.0)}) * su,
                             dv = std::max({0.0, y - cv, cv - (y + 1.0)}) * sv;
                r = std::min(r, std::hypot(du, dv));
            }
        best = std::min(best, r - 0.5 * std::max(su, sv));
    }
    return best;
}

const HostModel& round_wheel(std::uint32_t model, const HostModel& h) {
    auto it = g_round.find(model);
    if (it != g_round.end()) return it->second.ok ? it->second : h;
    HostModel& r = g_round[model];
    const auto vx = [&h](int i, int c) { return double(h.xyz[std::size_t(i) * 3 + std::size_t(c)]); };
    const auto angle = [&](int i) { return std::atan2(vx(i, 2), vx(i, 1)); };
    std::vector<std::size_t> tread;
    for (std::size_t i = 0; i < h.polys.size(); ++i) {  // (a quad across the axle: two corners each side of X = 0)
        const HPoly& p = h.polys[i];
        if (p.attr & 1) continue;
        int pos = 0, neg = 0;
        for (int k = 0; k < 4; ++k) {
            if (vx(p.v[k], 0) > 0) ++pos;
            if (vx(p.v[k], 0) < 0) ++neg;
        }
        if (pos == 2 && neg == 2) tread.push_back(i);
    }
    if (tread.size() != 6) return h;
    // The prism: each tread quad two corners at +w and two at -w on X, all four at one radius, two angles 60 degrees
    // apart; the same attributes and colour throughout.
    double w = -1, radius = 0;
    int n = 0;
    for (std::size_t t : tread) {
        const HPoly& p = h.polys[t];
        if (p.attr != h.polys[tread[0]].attr || p.colour != h.polys[tread[0]].colour) return h;
        for (int k = 0; k < 4; ++k) {
            const double x = std::fabs(vx(p.v[k], 0)), rr = std::hypot(vx(p.v[k], 1), vx(p.v[k], 2));
            if (w < 0) w = x;
            if (std::fabs(x - w) > 1 || rr < 1) return h;
            radius += rr, ++n;
        }
    }
    radius /= n;
    for (std::size_t t : tread)
        for (int k = 0; k < 4; ++k)
            if (std::fabs(std::hypot(vx(h.polys[t].v[k], 1), vx(h.polys[t].v[k], 2)) - radius) > 2) return h;
    // The round tread stays inside the tyre the side squares show (owner, 2026-12-13: "holes or not closed object for
    // the wheels"). Their texture is a round rim in a tyre that reaches the square's edge across but only the
    // hexagon's flats up and down (the Lancia's: 354 across, about 300 up); a tread at the hexagon's corner radius
    // ran past the tyre above and below, and through that open ring the culled tread's inside showed the ground.
    double tyre = radius;
    for (std::size_t i = 0; i < h.polys.size(); ++i) {
        if (std::find(tread.begin(), tread.end(), i) != tread.end()) continue;
        tyre = std::min(tyre, side_tyre_radius(h, h.polys[i], w));
    }
    if (tyre < 0.7 * radius) return h;  // (not the tyre texture expected: the game's wheel as it is)
    radius = tyre;
    // The first quad's pattern: per corner its side on X and whether it is at the edge's first angle (counterclockwise
    // in Y, Z) or its second.
    const HPoly& p0 = h.polys[tread[0]];
    double a_lo = angle(p0.v[0]);
    for (int k = 1; k < 4; ++k) {
        double d = std::remainder(angle(p0.v[k]) - a_lo, 2 * 3.14159265358979);
        if (d < -0.1) a_lo = angle(p0.v[k]);
    }
    int side[4], second[4];
    for (int k = 0; k < 4; ++k) {
        side[k] = vx(p0.v[k], 0) > 0 ? 1 : 0;
        const double d = std::remainder(angle(p0.v[k]) - a_lo, 2 * 3.14159265358979);
        if (std::fabs(d) > 0.01 && std::fabs(d - 3.14159265358979 / 3) > 0.01) return h;
        second[k] = std::fabs(d) > 0.01 ? 1 : 0;
    }
    r = h;
    const std::size_t base = r.xyz.size() / 3;
    for (int s = 0; s < kRoundSides; ++s) {
        const double a = a_lo + 2 * 3.14159265358979 * s / kRoundSides;
        for (int x = 0; x < 2; ++x) {
            r.xyz.push_back(std::int16_t(x ? std::lround(w) : -std::lround(w)));
            r.xyz.push_back(std::int16_t(std::lround(radius * std::cos(a))));
            r.xyz.push_back(std::int16_t(std::lround(radius * std::sin(a))));
        }
    }
    std::vector<HPoly> polys;
    for (std::size_t i = 0; i < h.polys.size(); ++i) {
        if (i == tread[0]) {
            for (int s = 0; s < kRoundSides; ++s) {
                HPoly q = p0;
                for (int k = 0; k < 4; ++k) {
                    const int seg = (s + second[k]) % kRoundSides;
                    q.v[k] = std::uint16_t(base + std::size_t(seg) * 2 + std::size_t(side[k]));
                }
                polys.push_back(q);
            }
        }
        if (std::find(tread.begin(), tread.end(), i) != tread.end()) continue;
        HPoly q = h.polys[i];
        // A side square is cut to an exact circle a unit past the tread (its corners are rounded to whole units),
        // still inside the opaque texels (side_tyre_radius kept half a texel back): from the side the tyre is round,
        // not the texture's texel edge.
        if (side_tyre_radius(h, q, w) < 1e29) {
            double half = 0;
            for (int k = 0; k < 4; ++k) half = std::max(half, std::fabs(vx(q.v[k], 1)));
            q.disc = float((radius + 1) / half);
        }
        polys.push_back(q);
    }
    r.polys = std::move(polys);
    if (!r.vnormal.empty()) return r.ok = false, h;  // (vertex-lit wheels: not met; left as they are)
    return r;
}

// ---- The emitter -------------------------------------------------------------------------------------------------

enum class Path {
    clip,    // 0x06018a10: the transform with clip flags; near-plane cuts drawn (the GPU clips), far plane >=
    plain,   // 0x06018908: vertex light; a polygon with a vertex behind the near plane dropped, far plane >
    sprite,  // 0x06019870: the sprite transform; as plain
};

struct Ctx {
    Mat m{};               // the model's matrix (16.16), as passed to the model entry
    int shift = 6;         // the loader's rotation shift (0x06018ab8: 6, 0x06018ae8: 11)
    Path path = Path::plain;
    std::int32_t size = 1; // sprite: its width sign (0x060198cc)
    std::uint32_t block = kMaster;
    std::int32_t near_plane = 0, far_plane = 0;
    std::int16_t focal = 0;
    std::uint8_t cpu = 0, chain = 0;
    bool keep_far = false;  // draw what the far plane drops (full distance)
    const std::vector<std::uint8_t>* taken = nullptr;  // polygons the game drew (skipped)
    std::vector<std::int32_t>* index_out = nullptr;    // (the check) each emitted polygon's index
    bool no_cull = false;                               // (the check) every polygon, culled or not
    bool float_geo = false;  // (D0005 step 2) float geometry: every polygon, its facing test in float (no `taken`)
    bool scenery = false;    // (D0005 step 3) a model entry (object_entry), not a course block
    bool scale_y = false;    // (worker BF) sprite: 0x06019994's transform (Y scaled by `size`), not 0x060198cc's
    bool particle = false;   // (worker BF) sprite: a dust or puff card (0x06019936)
    bool round = false;      // a race's model (object_entry, car_model): a car's wheel drawn round (round_wheel)
};

struct Vert {
    std::int32_t x, y, z, zm;
    bool behind;
    std::int16_t sx, sy;
    std::uint16_t light;
};

std::vector<Vert> g_verts;
std::vector<HostPoly>* g_out = nullptr;  // the frame being built
std::vector<HostPoly> g_building;
std::uint32_t g_seq = 0;

// 0x060190b4: the light level of `n` turned by the matrix `m` against the block's light vector (+80..+88).
int light_level(const Mat& m, const std::int32_t* n, std::uint32_t block) {
    const std::int64_t n0 = n[0], n1 = n[1], n2 = n[2];
    const std::int32_t z = sh2::mid(std::int64_t(m.m[8]) * n0 + std::int64_t(m.m[9]) * n1 + std::int64_t(m.m[10]) * n2);
    const std::int32_t y = sh2::mid(std::int64_t(m.m[4]) * n0 + std::int64_t(m.m[5]) * n1 + std::int64_t(m.m[6]) * n2);
    const std::int32_t x = sh2::mid(std::int64_t(m.m[0]) * n0 + std::int64_t(m.m[1]) * n1 + std::int64_t(m.m[2]) * n2);
    const std::int64_t sum = std::int64_t(x) * s32(block + 80) + std::int64_t(y) * s32(block + 84) +
                             std::int64_t(z) * s32(block + 88);
    return std::clamp(std::int32_t(std::uint64_t(sum) >> 32), -16, 15);
}

// Corner A..D -> vertex by the point pattern (high byte of the attributes; 0x06018d24's table at 0x06018D78).
void corners_of(std::uint8_t attr_high, std::uint8_t (&corner)[4]) {
    static const std::uint8_t kCases[5][4] = {{0, 1, 2, 3}, {0, 0, 1, 2}, {0, 1, 1, 2}, {0, 1, 2, 2}, {0, 1, 2, 0}};
    int c = 0;
    switch (0x06018d30 + std::uint32_t(s16(0x06018d78 + (attr_high & 0xeu)))) {
    case 0x06018d40: c = 1; break;
    case 0x06018d4e: c = 2; break;
    case 0x06018d5c: c = 3; break;
    case 0x06018d6a: c = 4; break;
    default: c = 0; break;
    }
    std::memcpy(corner, kCases[c], 4);
}

// The depth key (0x06018dec / 0x06018e54) of the polygon's masked depths.
std::int32_t depth_key(const std::int32_t* z, bool triangle, std::uint16_t attr) {
    if (!triangle) {
        switch (0x06018dfe + std::uint32_t(s16(0x06018eac + (attr & 0xeu)))) {
        case 0x06018e0a:
        case 0x06018e0c: return std::min(std::min(z[0], z[3]), std::min(z[2], z[1]));
        case 0x06018e24: return std::max(std::max(z[0], z[3]), std::max(z[2], z[1]));
        case 0x06018e38: return add(std::max(std::max(z[0], z[3]), std::max(z[2], z[1])), 0x40000);
        default:
            return std::int32_t((std::uint32_t(z[0]) + std::uint32_t(z[1]) + std::uint32_t(z[2]) + std::uint32_t(z[3])) >> 2);
        }
    }
    switch (0x06018e64 + std::uint32_t(s16(0x06018eb4 + (attr & 0xeu)))) {
    case 0x06018e70: return std::min(std::min(z[0], z[2]), z[1]);
    case 0x06018e7e: return std::max(std::max(z[0], z[2]), z[1]);
    case 0x06018e8c: return add(std::max(std::max(z[0], z[2]), z[1]), 0x40000);
    default: return sh2::mul_high(std::int32_t(std::uint32_t(z[0]) + std::uint32_t(z[1]) + std::uint32_t(z[2])), 0x55555555);
    }
}

// (D0005 step 2) The back-face test in float: the screen cross product of the first three corners, unrounded (x =
// focal X / z, y = -focal Y / z, the step-1 count's projection), with the sign test of 0x06018DAA (0x4011: culled when
// >= 0; 0x4015: when > 0). A corner behind the camera has no screen point: the same sign in camera space, the
// determinant (the cross product is -det / (z0 z1 z2) times focal^2 with all three in front).
bool float_culled(const Vert* const* v, std::int16_t focal, std::uint16_t test) {
    double cross;
    if (v[0]->z > 0 && v[1]->z > 0 && v[2]->z > 0) {
        double x[3], y[3];
        for (int i = 0; i < 3; ++i) {
            const double z = double(v[i]->z);
            x[i] = double(focal) * double(v[i]->x) / z;
            y[i] = -double(focal) * double(v[i]->y) / z;
        }
        cross = (x[1] - x[0]) * (y[2] - y[1]) + (y[0] - y[1]) * (x[2] - x[1]);
    } else {
        const double a[3] = {double(v[0]->x), double(v[0]->y), double(v[0]->z)};
        const double b[3] = {double(v[1]->x), double(v[1]->y), double(v[1]->z)};
        const double d[3] = {double(v[2]->x), double(v[2]->y), double(v[2]->z)};
        cross = -(a[0] * (b[1] * d[2] - b[2] * d[1]) - a[1] * (b[0] * d[2] - b[2] * d[0]) +
                  a[2] * (b[0] * d[1] - b[1] * d[0]));
    }
    return test == 0x4015 ? cross > 0 : cross >= 0;
}

// (worker BF) Whether the eye sits inside the model's own box (its vertices' extent in model space) at the matrix `m`
// with `shift` as emit transforms it, at least `margin` units from each face. The eye is taken into model space by
// the inverse of emit's transform, so a car turned against the view keeps its own tight box.
bool eye_in_model(const Mat& m, int shift, const HostModel& h, double margin = 0.0) {
    const std::size_t nv = h.xyz.size() / 3;
    if (nv == 0) return false;
    double a[3][3];
    for (int row = 0; row < 3; ++row)
        for (int i = 0; i < 3; ++i) a[row][i] = double(std::int32_t(std::uint32_t(m.m[row * 4 + i]) << shift)) / 65536.0;
    const double det = a[0][0] * (a[1][1] * a[2][2] - a[1][2] * a[2][1]) -
                       a[0][1] * (a[1][0] * a[2][2] - a[1][2] * a[2][0]) +
                       a[0][2] * (a[1][0] * a[2][1] - a[1][1] * a[2][0]);
    if (std::fabs(det) < 1e-12) return false;
    const double b[3] = {-double(m.m[3]), -double(m.m[7]), -double(m.m[11])};
    double e[3];  // Cramer's rule: a e = b
    for (int k = 0; k < 3; ++k) {
        double t[3][3];
        for (int r = 0; r < 3; ++r)
            for (int i = 0; i < 3; ++i) t[r][i] = i == k ? b[r] : a[r][i];
        e[k] = (t[0][0] * (t[1][1] * t[2][2] - t[1][2] * t[2][1]) - t[0][1] * (t[1][0] * t[2][2] - t[1][2] * t[2][0]) +
                t[0][2] * (t[1][0] * t[2][1] - t[1][1] * t[2][0])) / det;
    }
    for (int k = 0; k < 3; ++k) {
        std::int32_t lo = INT32_MAX, hi = INT32_MIN;
        for (std::size_t i = 0; i < nv; ++i) {
            const std::int32_t q = h.xyz[i * 3 + std::size_t(k)];
            lo = std::min(lo, q), hi = std::max(hi, q);
        }
        // the margin in model units: units per model unit is the length of the transform's column k (16.16)
        const double per = std::sqrt(a[0][k] * a[0][k] + a[1][k] * a[1][k] + a[2][k] * a[2][k]) / 65536.0;
        const double in = per > 0 ? margin / per : 0.0;
        if (!(e[k] > lo + in && e[k] < hi - in)) return false;
    }
    return true;
}

// The model's polygons with the context's matrix into the frame's host list.
void emit(const Ctx& c, std::uint32_t model_addr, bool sprite) {
    const HostModel& game_model = model_of(model_addr, sprite);
    const bool round =
        c.round && c.float_geo && !c.no_cull && !sprite && g_car_wheel.count(model_addr) != 0 && round_wheels_on();
    const HostModel& h = round ? round_wheel(model_addr, game_model) : game_model;
    if (!h.ok) return;
    const std::size_t nv = h.xyz.size() / 3;
    g_verts.resize(nv);
    const Mat& m = c.m;
    if (sprite) {
        // 0x060198cc: X scaled by the size shifted up 22 bits (negated when 0x06018db4 patched 0x060198CE to neg), Y
        // shifted up 6 bits, at the depth of the matrix's origin.
        const std::uint16_t op = u16(0x060198ce);
        const std::int32_t s = op == 0x686b ? -c.size : c.size;
        const std::int32_t sc = std::int32_t(std::uint32_t(s) << 22);
        for (std::size_t i = 0; i < nv; ++i) {
            const std::int32_t wx = h.xyz[i * 3], wy = h.xyz[i * 3 + 1];
            Vert& v = g_verts[i];
            const std::int32_t x6 = std::int32_t(std::uint32_t(wx) << 6), y6 = std::int32_t(std::uint32_t(wy) << 6);
            if (c.scale_y) {  // 0x06019994: X shifted up 6 bits, Y shifted up 6 bits and scaled by the size
                v.x = add(x6, m.m[3]);
                v.y = add(sh2::mid(std::int64_t(c.size) * y6), m.m[7]);
            } else {
                v.x = add(sh2::mid(std::int64_t(sc) * wx), m.m[3]);
                v.y = add(y6, m.m[7]);
            }
            v.z = m.m[11];
        }
    } else {
        std::int32_t l[12];
        for (int row = 0; row < 3; ++row) {
            for (int i = 0; i < 3; ++i) l[row * 4 + i] = std::int32_t(std::uint32_t(m.m[row * 4 + i]) << c.shift);
            l[row * 4 + 3] = m.m[row * 4 + 3];
        }
        for (std::size_t i = 0; i < nv; ++i) {
            const std::int64_t x = h.xyz[i * 3], y = h.xyz[i * 3 + 1], z = h.xyz[i * 3 + 2];
            Vert& v = g_verts[i];
            v.z = add(sh2::mid(l[8] * x + l[9] * y + l[10] * z), l[11]);
            v.x = add(sh2::mid(l[0] * x + l[1] * y + l[2] * z), l[3]);
            v.y = add(sh2::mid(l[4] * x + l[5] * y + l[6] * z), l[7]);
        }
    }
    // (worker BF) A race car's solid part in float geometry is cut at a near plane of 1/64 unit, not the game's (about
    // 0.3; the GPU clips at half of it): a rival passing beside the camera, its flank a few tenths from the eye, is
    // otherwise sliced open there, a lone streak or slab of it left in the strip. Not for a part whose own box holds
    // the eye (the player's own car in the in-car view: its inside is never drawn).
    std::int32_t near_plane = c.near_plane;
    if (!sprite && c.float_geo && g_car_solid.count(model_addr) && !eye_in_model(m, c.shift, h))
        near_plane = std::min(near_plane, 0x400);
    for (Vert& v : g_verts) {
        v.zm = std::int32_t(std::uint32_t(v.z) & 0xffffff00u);
        v.behind = near_plane > v.zm;
        v.sx = v.sy = 0;
        if (!v.behind) {
            const std::int32_t q = sh2::div64(std::int64_t(c.focal) << 32, v.z);
            v.sx = std::int16_t(sh2::mul_high(q, v.x));
            v.sy = std::int16_t(sh2::mul_high(q, -v.y));
        }
    }
    // 0x06019718: vertex light (the plain path, models with vertex normals).
    const bool vertex_light = (c.path == Path::plain || c.float_geo) && !h.vnormal.empty();
    if (vertex_light)
        for (std::size_t i = 0; i < nv; ++i)
            g_verts[i].light = u16(0x0601976c + std::uint32_t(light_level(m, &h.vnormal[i * 3], c.block) * 2));
    const std::uint16_t test = u16(0x06018daa);
    const std::uint16_t colour_ctrl = u16(c.block + 146);
    // The depth a cut polygon is drawn from: the GPU clips at half the near plane (vdp1m.hlsl vs_main). A polygon wholly
    // nearer than the near plane is left out only when it is nearer than that too: else the part of a wall between the
    // two, drawn while the wall's far edge was past the near plane, went for the one frame before the next polygon took
    // its place (the backdrop showed there; D0005 "A wall missing for one frame"). A car's parts keep the game's plane
    // (the player's own car around the eye).
    const std::int32_t drawn_from = g_car_models.count(model_addr) ? near_plane : near_plane / 2;
    for (std::size_t pi = 0; pi < h.polys.size(); ++pi) {
        if (c.taken && pi < c.taken->size() && (*c.taken)[pi]) {
            ++g_stats.course_skipped_drawn;
            continue;
        }
        const HPoly& p = h.polys[pi];
        const bool tri = p.attr & 1;
        const Vert* v[4] = {&g_verts[p.v[0]], &g_verts[p.v[1]], &g_verts[p.v[2]], &g_verts[p.v[3]]};
        const bool any_behind = v[0]->behind || v[1]->behind || v[2]->behind || v[3]->behind;
        const bool all_behind = v[0]->behind && v[1]->behind && v[2]->behind && v[3]->behind;
        if (!c.no_cull) {
            if (c.path != Path::clip && any_behind) {  // (0x06018b16: dropped, not cut, as the game does)
                if (!all_behind) ++g_stats.near_dropped;
                continue;
            }
            if (all_behind && v[0]->zm <= drawn_from && v[1]->zm <= drawn_from && v[2]->zm <= drawn_from &&
                v[3]->zm <= drawn_from)
                continue;
        }
        // The back-face test (0x06018d84): the screen points' cross product, the sign test patched at 0x06018DAA; a
        // polygon crossing the near plane (no screen points) by the same sign in camera space.
        if ((p.attr & 0x10) && !c.no_cull) {
            bool culled;
            if (c.float_geo) {
                culled = float_culled(v, c.focal, test);
            } else if (!v[0]->behind && !v[1]->behind && !v[2]->behind) {
                const std::int32_t cross =
                    std::int32_t(std::uint32_t(std::int16_t(v[1]->sx - v[0]->sx) * std::int16_t(v[2]->sy - v[1]->sy)) +
                                 std::uint32_t(std::int16_t(v[0]->sy - v[1]->sy) * std::int16_t(v[2]->sx - v[1]->sx)));
                culled = test == 0x4015 ? cross > 0 : cross >= 0;
            } else {
                const double a[3] = {double(v[0]->x), double(v[0]->y), double(v[0]->z)};
                const double b[3] = {double(v[1]->x), double(v[1]->y), double(v[1]->z)};
                const double d[3] = {double(v[2]->x), double(v[2]->y), double(v[2]->z)};
                const double det = a[0] * (b[1] * d[2] - b[2] * d[1]) - a[1] * (b[0] * d[2] - b[2] * d[0]) +
                                   a[2] * (b[0] * d[1] - b[1] * d[0]);
                culled = -det >= 0;  // the screen cross product is -det / (z0 z1 z2) times focal squared
            }
            if (culled) continue;
        }
        const std::int32_t zs[4] = {v[0]->zm, v[1]->zm, v[2]->zm, v[3]->zm};
        const std::int32_t z = depth_key(zs, tri, p.attr);
        if (!c.keep_far && !c.no_cull) {
            if (c.path == Path::clip ? z >= c.far_plane : z > c.far_plane) continue;
        }
        HostPoly o;
        // 0x06018f34: the command words by the polygon's kind.
        const std::uint32_t kind = (p.attr >> 4) & 0x1e;
        const std::uint8_t attr_high = std::uint8_t(p.attr >> 8);
        int level = 0;
        bool lit = false, per_vertex = false, textured = false;
        std::uint16_t pmod = 0;
        switch (0x06018f4e + std::uint32_t(s16(0x06018f50 + kind))) {
        case 0x06018f8c: pmod = 0x04c0; break;
        case 0x06018f9c: pmod = 0x05c0; break;
        case 0x06018fac: lit = true, pmod = 0x04c4; break;
        case 0x06018fc8: textured = true; break;
        case 0x06018fe4: lit = true, textured = true; break;
        case 0x06018ff4: per_vertex = true, pmod = 0x04c4; break;
        case 0x06019004: per_vertex = true, textured = true; break;
        default: continue;
        }
        if (textured) {
            const std::uint32_t t = h.tex + std::uint32_t(std::int32_t(std::int16_t(p.colour)));
            o.pmod = u16(t), o.colr = u16(t + 2), o.srca = u16(t + 4), o.size = u16(t + 6);
            o.ctrl = std::uint16_t(0x1002 | (attr_high & 0x30));
            o.disc = p.disc;
        } else {
            o.pmod = pmod, o.colr = p.colour, o.ctrl = colour_ctrl;
        }
        if (lit) {
            level = light_level(m, p.normal, c.block);
            ++g_stats.lit;
            if ((o.pmod & 7) == 4) {
                const std::uint32_t at = kCommands + std::uint32_t(0x2010 + level) * 8u;
                o.has_gouraud = true;
                for (std::uint32_t i = 0; i < 4; ++i) o.gouraud[i] = u16(at + 2 * i);
            }
        } else if (per_vertex && (o.pmod & 7) == 4) {
            if (vertex_light) {
                const std::uint16_t a = v[0]->light, b = v[1]->light, cc = v[2]->light, d = v[3]->light;
                std::uint16_t col[4] = {a, b, cc, d};
                switch (0x0601905a + std::uint32_t(s16(0x060190a8 + (attr_high & 0xeu)))) {
                case 0x0601906a: col[0] = a, col[1] = a, col[2] = b, col[3] = cc; break;
                case 0x06019078: col[0] = a, col[1] = b, col[2] = b, col[3] = cc; break;
                case 0x06019086: col[0] = a, col[1] = b, col[2] = cc, col[3] = cc; break;
                case 0x06019094: col[0] = a, col[1] = b, col[2] = cc, col[3] = a; break;
                default: break;
                }
                o.has_gouraud = true;
                std::memcpy(o.gouraud, col, sizeof col);
            } else {
                ++g_stats.vertex_gouraud_stale;  // (the clip path has no vertex light: the game's colours are stale)
            }
        }
        // Corners A..D: a triangle's (and the clip path's) by the point pattern, a plain quad's as given.
        std::uint8_t corner[4] = {0, 1, 2, 3};
        if (tri || c.path == Path::clip) corners_of(attr_high, corner);
        for (int k = 0; k < 4; ++k) {
            const Vert& w = *v[corner[k]];
            o.corner[k][0] = float(w.x) / 65536.0f, o.corner[k][1] = float(w.y) / 65536.0f;
            o.corner[k][2] = float(w.z) / 65536.0f;
        }
        o.billboard = sprite;
        o.particle = sprite && c.particle;
        o.half_y = s16(c.block + 26);
        o.focal = c.focal;
        o.near_plane = near_plane;
        o.z = z;
        o.cpu = c.cpu, o.chain = c.chain;
        o.seq = 0x80000000u + g_seq++;
        o.model = model_addr;
        o.scenery = c.scenery && !g_car_models.count(model_addr);
        g_out->push_back(o);
        if (c.index_out) c.index_out->push_back(std::int32_t(pi));
    }
}

// ---- Views ---------------------------------------------------------------------------------------------------------

struct View {
    bool valid = false;
    std::uint32_t m_addr = 0;
    Mat m{};
    std::uint32_t block = kMaster;
    std::int32_t near_plane = 0, far_plane = 0;
    std::int16_t focal = 0;
    std::int16_t hx = 176, hy = 120;  // the block's half extents (+24, +26)
    std::uint8_t cpu = 0, chain = 0;
};
View g_view[2];

// The polygons of course block models the game drew this frame, by (view, model).
std::unordered_map<std::uint64_t, std::vector<std::uint8_t>> g_taken;
struct Current {
    bool valid = false;
    std::uint8_t view = 0;
    std::uint32_t model = 0;
    std::int32_t index = -1;
} g_cur;

// The course copy: the slots' models (unique), and the signature it was made from.
std::vector<std::uint32_t> g_slot_models;
std::vector<std::uint32_t> g_signature;
std::unordered_map<std::uint32_t, int> g_model_slot;  // block model -> its (first) slot

// The backdrop rule's state per view (below, "The backdrop rule").
struct FadeView {
    bool valid = false, cut = false;  // cut: the camera jumped since the last frame (or none was seen)
    double eye[3] = {};               // the camera's position (world units)
    bool in_list[128] = {};           // this frame's game list
    // Per slot: left out (the hysteresis state), the share left out as drawn, the host frame + 1 it was decided in.
    bool hidden[128] = {};
    float share[128] = {};
    std::uint64_t seen[128] = {};
    bool known[128] = {};             // decided (its piece's state sticks while it stays on screen)
    std::int32_t label[128] = {};     // its piece's name, kept while the piece is on screen
    std::int32_t next_label = 0;
    float reach[128] = {};            // (the reach, below) the share of the slot drawn, 0..1, eased by kFadeStep
};
FadeView g_fade[2];

// ---- The reach (owner, 2026-12-13: "draw_distance = extended") --------------------------------------------------------
// With a reach of N slots the host draws the course blocks within N slots along the course of a block in the game's
// list for the view (before and after it; the course's slots are in order along it and wrap at its last), not the
// whole course: the pop-in at the end of the game's list moves N blocks further out, and the course far away (a road
// climbing the hillside the backdrop paints) is not drawn. A block entering or leaving the reach fades over
// 1 / kFadeStep frames by the backdrop rule's dither, so its edge never pops; its scenery and its cars go with it. 0:
// the whole course (draw_distance = full).
int g_reach = 0;
int g_slot_count = 0;  // the course's slots: the last with a block, plus one

bool in_reach(const FadeView& f, int slot) {
    if (g_reach <= 0 || f.in_list[slot]) return true;
    // (wrapped at the course's last slot and at 128, the selection's own wrap: either may be the lap's seam)
    for (const int n : {std::max(g_slot_count, 1), 128})
        for (int d = 1; d <= g_reach; ++d)
            if (f.in_list[(slot + d) % n] || f.in_list[((slot - d) % n + n) % n]) return true;
    return false;
}

void course_copy() {
    std::vector<std::uint32_t> sig;
    sig.reserve(256);
    for (std::uint32_t slot = 0; slot < 128; ++slot) {
        const std::uint32_t m = u32(0x06048000 + slot * 4);
        sig.push_back(m);
        sig.push_back(ram(m, 4) ? u32(m) : 0);
    }
    if (sig == g_signature) return;
    g_signature = sig;
    g_models.clear();
    g_round.clear();
    g_slot_models.clear();
    g_model_slot.clear();
    g_fade[0] = g_fade[1] = {};
    for (std::uint32_t slot = 0; slot < 128; ++slot) {
        const std::uint32_t m = sig[slot * 2];
        if (m == 0 || !ram(m, 20)) continue;
        g_model_slot.emplace(m, int(slot));
        if (std::find(g_slot_models.begin(), g_slot_models.end(), m) != g_slot_models.end()) continue;
        if (!model_of(m, false).ok) continue;
        g_slot_models.push_back(m);
        ++g_stats.models;
    }
    g_slot_count = 0;
    for (int slot = 0; slot < 128; ++slot)
        if (sig[std::size_t(slot) * 2] != 0) g_slot_count = slot + 1;
    ++g_stats.copies;
    g_stats.slots += g_slot_models.size();
    // (debug) LOD: block models whose boxes mostly overlap (a low-detail model of the same ground would).
    if (std::getenv("STRATOS_HOST_DEBUG")) {
        struct Box {
            float lo[3], hi[3];
            std::size_t polys;
        };
        std::vector<Box> boxes;
        for (const std::uint32_t m : g_slot_models) {
            const HostModel& h = model_of(m, false);
            Box b{{1e30f, 1e30f, 1e30f}, {-1e30f, -1e30f, -1e30f}, h.polys.size()};
            for (std::size_t i = 0; i < h.xyz.size(); ++i)
                b.lo[i % 3] = std::min(b.lo[i % 3], float(h.xyz[i])), b.hi[i % 3] = std::max(b.hi[i % 3], float(h.xyz[i]));
            boxes.push_back(b);
        }
        int overlapping = 0, doubled = 0;
        std::size_t polys = 0;
        for (std::size_t i = 0; i < boxes.size(); ++i) {
            polys += boxes[i].polys;
            for (std::size_t j = i + 1; j < boxes.size(); ++j) {
                double inter = 1, vi = 1, vj = 1;
                for (int c : {0, 2}) {  // (ground plan)
                    inter *= std::max(0.0f, std::min(boxes[i].hi[c], boxes[j].hi[c]) - std::max(boxes[i].lo[c], boxes[j].lo[c]));
                    vi *= std::max(1.0f, boxes[i].hi[c] - boxes[i].lo[c]), vj *= std::max(1.0f, boxes[j].hi[c] - boxes[j].lo[c]);
                }
                if (!(inter > 0.5 * std::min(vi, vj))) continue;
                ++overlapping;
                // Surfaces drawn twice: polygon centres of one model lying on a polygon of the other (in plan, within
                // one unit of height: 32 model units).
                const HostModel& a = model_of(g_slot_models[i], false);
                const HostModel& b = model_of(g_slot_models[j], false);
                std::size_t on = 0;
                for (const HPoly& p : a.polys) {
                    float c[3] = {};
                    for (int k = 0; k < 4; ++k)
                        for (int d = 0; d < 3; ++d) c[d] += 0.25f * a.xyz[std::size_t(p.v[k]) * 3 + std::size_t(d)];
                    for (const HPoly& q : b.polys) {
                        const auto P = [&](int k, int d) { return float(b.xyz[std::size_t(q.v[k]) * 3 + std::size_t(d)]); };
                        bool inside = true;
                        float sign = 0;
                        for (int k = 0; k < 4 && inside; ++k) {
                            const int n = (k + 1) & 3;
                            const float cr = (P(n, 0) - P(k, 0)) * (c[2] - P(k, 2)) - (P(n, 2) - P(k, 2)) * (c[0] - P(k, 0));
                            if (cr != 0) {
                                if (sign == 0) sign = cr;
                                else if ((cr > 0) != (sign > 0)) inside = false;
                            }
                        }
                        const float y = 0.25f * (P(0, 1) + P(1, 1) + P(2, 1) + P(3, 1));
                        if (inside && std::abs(y - c[1]) < 32) {
                            ++on;
                            break;
                        }
                    }
                }
                if (on * 5 > a.polys.size()) ++doubled;
            }
        }
        std::fprintf(stderr, "host course copy: %zu models, %zu polygons, %d pairs overlapping over half their plan, "
                     "%d with a fifth of one's polygons on the other's\n", boxes.size(), polys, overlapping, doubled);
    }
}

// On the widened screen: the sphere (camera centre, radius; 16.16) within the frustum of the half extents (hx widened
// by the aspect, hy), in front of the near plane.
bool on_wide_screen(const View& vw, double x, double y, double z, double r) {
    if (z + r < double(vw.near_plane)) return false;
    const double wide = g_aspect / (4.0 / 3.0);
    const double tx = (double(vw.hx) * std::max(wide, 1.0) + 4.0) / double(vw.focal);
    const double ty = (double(vw.hy) + 4.0) / double(vw.focal);
    if ((std::abs(x) - tx * z) > r * std::sqrt(1.0 + tx * tx)) return false;
    if ((std::abs(y) - ty * z) > r * std::sqrt(1.0 + ty * ty)) return false;
    return true;
}

// ---- (worker AP, survey) The game's block selection as it last ran, per view -------------------------------------
struct SelSeen {
    bool valid = false;
    std::uint8_t sector = 0, limit = 0;
    std::uint32_t base = 0;
    std::int32_t cap = 0;
};
SelSeen g_sel_seen[2];

// 0x060081b8's walk (read-only) for `sector`: the slots, with or without its count limit and its size cap.
void sel_walk(const SelSeen& s, std::uint32_t sector, bool use_limit, bool use_cap, bool (&out)[128]) {
    std::uint32_t at = u32(0x0600821c + ((sector & 0xf) << 2));
    std::uint32_t limit = s.limit;
    if (s8(at++) != 0) limit >>= 4;
    limit &= 0xf;
    std::uint32_t offset = std::uint32_t(std::int32_t(s8(at++)));
    std::int32_t total = 0;
    for (int guard = 0; guard < 256; ++guard) {
        const std::uint32_t slot = (offset + s.base) & 0x1fc;
        const std::uint32_t entry = u32(0x06048000 + slot);
        total += std::int32_t(u32(entry) & 0xffff);
        if (use_cap && total > s.cap) break;
        out[slot >> 2] = true;
        const std::int8_t next = s8(at++);
        if (next == -1) break;
        offset = std::uint32_t(std::int32_t(next));
        if (use_limit && --limit == 0) break;
    }
}

void survey_print();
bool survey_on() {
    static const bool on = [] {
        if (!std::getenv("STRATOS_FAR_SURVEY")) return false;
        std::atexit(survey_print);
        return true;
    }();
    return on;
}
std::uint64_t survey_field() {
    static const std::uint64_t f = [] {
        const char* e = std::getenv("STRATOS_FAR_SURVEY");
        return e ? std::strtoull(e, nullptr, 10) : 0ull;
    }();
    return f;
}
// Classes of a block the host draws: 0 in the game's list, 1 in its sector's whole list (past the count limit or the
// size cap), 2 in a neighbouring sector's whole list only, 3 in none.
constexpr int kElevBins = 11;
constexpr double kElevEdges[kElevBins - 1] = {-10, -2, 2, 12, 24, 28, 32, 36, 40, 48};
struct Survey {
    std::uint64_t blocks[4] = {}, polys[4] = {}, frames = 0;
    std::uint64_t depth_hist[4][6] = {};  // block centre depth: <100, <200, <300, <400, <600, >=600 units
    // The block's lowest vertex, in dots above the horizon (focal * height over the camera / horizontal distance), by
    // kElevEdges.
    std::uint64_t elev_hist[4][kElevBins] = {};
    std::uint64_t scenery_objects[4] = {}, scenery_polys[4] = {};
};
Survey g_survey;
std::int8_t g_cls[2][128];
// Dots above the horizon of the camera-space point (x, y, z) for the view's matrix (its column 1 is the world's Y
// axis in camera space).
double elevation(const View& vw, double x, double y, double z) {
    double u[3] = {double(vw.m.m[1]), double(vw.m.m[5]), double(vw.m.m[9])};
    const double n = std::sqrt(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]);
    if (n <= 0) return 0;
    for (double& c : u) c /= n;
    const double h = x * u[0] + y * u[1] + z * u[2];
    const double d2 = x * x + y * y + z * z - h * h;
    const double d = std::sqrt(std::max(d2, 1e-6));
    return double(vw.focal) * h / d;
}
int elev_bin(double e) {
    int b = 0;
    while (b < kElevBins - 1 && e >= kElevEdges[b]) ++b;
    return b;
}
void survey_print() {
    static const char* const kName[4] = {"game list", "sector list past its caps", "neighbour sectors only", "none"};
    std::fprintf(stderr, "far survey: %llu views\n", static_cast<unsigned long long>(g_survey.frames));
    for (int k = 0; k < 4; ++k)
        std::fprintf(stderr, "far survey: class %d (%s): blocks %llu, polygons %llu; depth <100 %llu, <200 %llu, <300 %llu, "
                     "<400 %llu, <600 %llu, more %llu\n", k, kName[k],
                     static_cast<unsigned long long>(g_survey.blocks[k]), static_cast<unsigned long long>(g_survey.polys[k]),
                     static_cast<unsigned long long>(g_survey.depth_hist[k][0]),
                     static_cast<unsigned long long>(g_survey.depth_hist[k][1]),
                     static_cast<unsigned long long>(g_survey.depth_hist[k][2]),
                     static_cast<unsigned long long>(g_survey.depth_hist[k][3]),
                     static_cast<unsigned long long>(g_survey.depth_hist[k][4]),
                     static_cast<unsigned long long>(g_survey.depth_hist[k][5]));
    for (int k = 0; k < 4; ++k) {
        std::fprintf(stderr, "far survey: class %d lowest vertex above the horizon (dots):", k);
        for (int b = 0; b < kElevBins; ++b)
            std::fprintf(stderr, " %s%g %llu", b < kElevBins - 1 ? "<" : ">=",
                         kElevEdges[b < kElevBins - 1 ? b : b - 1],
                         static_cast<unsigned long long>(g_survey.elev_hist[k][b]));
        std::fprintf(stderr, "; scenery objects %llu, polygons %llu\n",
                     static_cast<unsigned long long>(g_survey.scenery_objects[k]),
                     static_cast<unsigned long long>(g_survey.scenery_polys[k]));
    }
}

// ---- The backdrop rule (worker AP; owner, 2026-12-04) ---------------------------------------------------------------
//
// The game draws its course blocks near the car and leaves the rest to the painted VDP2 backdrop, whose picture of
// distant hills and forest stands where the far course would be. The full draw distance draws every block on the
// widened screen; one far from the ground the backdrop paints (a road climbing a hillside the game never models)
// then hangs in the sky. The decision is made per visually connected piece, never per block, so a stretch is kept or
// left out whole (a terrace cut in two looks worse than either):
// - Candidates: blocks on the widened screen that the game's list for this view does not hold, with their lowest
//   vertex more than kLow dots (of the 224-line picture) above the horizon. The rest are drawn.
// - A coarse picture (cells of kCell dots) is drawn on the CPU from this view's polygons: the host's course blocks and
//   the game's captured 3D polygons (its scenery, cars, spectators), each cell keeping its nearest owner (a candidate
//   slot, or "other geometry").
// - Pieces: candidates (and blocks already decided, while on screen) whose visible cells touch, or whose slots follow
//   each other, are one piece (union-find).
// - Support: for each column of a piece, the cell under its lowest visible cell. Other geometry there (any depth), or
//   the picture's edge, or the backdrop at under kLow dots above the horizon (its painted ground) holds it up; the
//   backdrop higher than that (its sky) does not, nor does another piece.
// - Decided once: a piece is left out when more than kHideShare of its columns hang over the sky, judged when it first
//   shows on the widened screen (or on the first picture after a camera cut). The state then sticks while any of its
//   blocks stays on screen: no re-vote. A block joining a decided piece takes its state (drawn if the piece's blocks
//   disagree, after two decided pieces met; each of those keeps its own). The state is forgotten when the blocks
//   leave the screen.
// - A left out piece comes back only when the game takes one of its blocks into its list: it fades in over
//   1 / kFadeStep frames by an ordered dither (vdp1m.hlsl), the one change made in view.
// The scenery of a block the host draws (emit_scenery) takes its block's share. Only the modern renderer with full
// distance.
constexpr double kLow = 12.0, kCell = 4.0;
constexpr double kHideShare = 0.5;
constexpr float kFadeStep = 1.0f / 16.0f;
constexpr double kCut = 64.0;  // units the camera moves in one frame that make a cut (no fading across it)
bool fade_off() {
    static const bool off = std::getenv("STRATOS_FADE_OFF") != nullptr;  // (developer: the picture without the rule)
    return off;
}

// Vertex `i` of the block model in camera space (16.16 units).
void camera_point(const View& vw, const HostModel& h, int shift, std::size_t i, double (&p)[3]) {
    const double k = double(1 << shift) / 65536.0;
    for (int row = 0; row < 3; ++row)
        p[row] = (double(vw.m.m[row * 4]) * h.xyz[i * 3] + double(vw.m.m[row * 4 + 1]) * h.xyz[i * 3 + 1] +
                  double(vw.m.m[row * 4 + 2]) * h.xyz[i * 3 + 2]) * k + double(vw.m.m[row * 4 + 3]);
}

// The lowest vertex of the block model in dots above the horizon (`height`: in units above the eye).
double lowest_elevation(const View& vw, const HostModel& h, int shift, double* height = nullptr) {
    double lowest = 1e30;
    const std::size_t nv = h.xyz.size() / 3;
    for (std::size_t i = 0; i < nv; ++i) {
        double p[3];
        camera_point(vw, h, shift, i, p);
        const double e = elevation(vw, p[0], p[1], p[2]);
        if (e < lowest) {
            lowest = e;
            if (height) {
                const double d = std::sqrt(p[0] * p[0] + p[1] * p[1] + p[2] * p[2]);
                *height = e * d / std::max(1.0, double(vw.focal)) / 65536.0;  // (approximately, for a report)
            }
        }
    }
    return lowest;
}

// Once per frame and view: the game's list, and whether the camera cut.
void fade_update(int vi) {
    const View& vw = g_view[vi];
    FadeView& f = g_fade[vi];
    const std::uint32_t ids = vi ? 0x060aa1d4 : 0x060aa140;
    const int count = s16(vi ? 0x060aa022 : 0x060aa002);
    for (bool& b : f.in_list) b = false;
    for (int i = 0; i < count && i < 128; ++i) f.in_list[u8(ids + std::uint32_t(i)) & 0x7f] = true;
    // The eye in world units: minus the rotation's transpose times the translation.
    double eye[3];
    for (int c = 0; c < 3; ++c)
        eye[c] = -(double(vw.m.m[c]) * vw.m.m[3] + double(vw.m.m[4 + c]) * vw.m.m[7] + double(vw.m.m[8 + c]) * vw.m.m[11]) /
                 (65536.0 * 65536.0);
    const double dx = eye[0] - f.eye[0], dy = eye[1] - f.eye[1], dz = eye[2] - f.eye[2];
    f.cut = !f.valid || dx * dx + dy * dy + dz * dz > kCut * kCut;
    std::memcpy(f.eye, eye, sizeof eye);
    f.valid = true;
    // The reach: eased toward in (1) or out (0); set at once after a cut.
    for (int s = 0; s < 128; ++s) {
        const float target = in_reach(f, s) ? 1.0f : 0.0f;
        float& r = f.reach[s];
        r = f.cut ? target : target > r ? std::min(target, r + kFadeStep) : std::max(target, r - kFadeStep);
    }
}

// The share of the slot left out by the reach (0: drawn whole).
float reach_share(int vi, int slot) {
    if (g_reach <= 0 || slot < 0 || slot > 127) return 0.0f;
    return 1.0f - g_fade[vi].reach[slot];
}

// A candidate: out of the game's list, its lowest vertex more than kLow dots above the horizon.
bool candidate(int vi, int slot, const HostModel& h) {
    const FadeView& f = g_fade[vi];
    if (f.in_list[slot] || !h.ok) return false;
    // Quick test: the lowest vertex stands no higher than the vertices lowest and highest in Y (one of them is the
    // lowest in the world), so a block with either of them at or under kLow is no candidate (most blocks).
    const View& vw = g_view[vi];
    double a[3], b[3];
    camera_point(vw, h, 11, h.y_min, a);
    camera_point(vw, h, 11, h.y_max, b);
    if (std::min(elevation(vw, a[0], a[1], a[2]), elevation(vw, b[0], b[1], b[2])) <= kLow) return false;
    return lowest_elevation(vw, h, 11) > kLow;
}

// The coarse picture of one view: per cell its nearest owner (-1 none: the backdrop; -2 other geometry; 0..127 a
// candidate slot) and that owner's depth.
struct Coarse {
    int w = 0, h = 0;
    double x0 = 0, y0 = 0;  // dots of the left and top edges (screen Y down)
    std::vector<float> depth;
    std::vector<std::int16_t> owner;
    void reset(const View& vw) {
        const double wide = std::max(g_aspect / (4.0 / 3.0), 1.0);
        x0 = -(double(vw.hx) * wide + kCell), y0 = -(double(vw.hy) + kCell);
        w = int(std::ceil(-2.0 * x0 / kCell)), h = int(std::ceil(-2.0 * y0 / kCell));
        depth.assign(std::size_t(w) * std::size_t(h), 3e38f);
        owner.assign(std::size_t(w) * std::size_t(h), std::int16_t(-1));
    }
    // A polygon of camera-space corners (units) for `who`: its cells by their centres, at its mean depth. Corners behind
    // the near plane are projected at it (the cover grows; enough for a support test).
    void fill(const View& vw, const float (&p)[4][3], std::int16_t who) {
        const double near = std::max(double(vw.near_plane) / 65536.0, 1.0 / 64.0);
        double sx[4], sy[4], z = 0;
        for (int k = 0; k < 4; ++k) {
            const double pz = std::max(double(p[k][2]), near);
            sx[k] = double(vw.focal) * p[k][0] / pz, sy[k] = -double(vw.focal) * p[k][1] / pz;
            z += 0.25 * double(p[k][2]);
        }
        const double lo_x = std::min({sx[0], sx[1], sx[2], sx[3]}), hi_x = std::max({sx[0], sx[1], sx[2], sx[3]});
        const double lo_y = std::min({sy[0], sy[1], sy[2], sy[3]}), hi_y = std::max({sy[0], sy[1], sy[2], sy[3]});
        const int c0 = std::max(0, int(std::floor((lo_x - x0) / kCell))), c1 = std::min(w - 1, int(std::floor((hi_x - x0) / kCell)));
        const int r0 = std::max(0, int(std::floor((lo_y - y0) / kCell))), r1 = std::min(h - 1, int(std::floor((hi_y - y0) / kCell)));
        if (c0 > c1 || r0 > r1) return;
        const auto inside = [&](int a, int b, int c, double x, double y) {
            const double e0 = (sx[b] - sx[a]) * (y - sy[a]) - (sy[b] - sy[a]) * (x - sx[a]);
            const double e1 = (sx[c] - sx[b]) * (y - sy[b]) - (sy[c] - sy[b]) * (x - sx[b]);
            const double e2 = (sx[a] - sx[c]) * (y - sy[c]) - (sy[a] - sy[c]) * (x - sx[c]);
            return (e0 >= 0 && e1 >= 0 && e2 >= 0) || (e0 <= 0 && e1 <= 0 && e2 <= 0);
        };
        for (int r = r0; r <= r1; ++r)
            for (int c = c0; c <= c1; ++c) {
                const double x = x0 + (c + 0.5) * kCell, y = y0 + (r + 0.5) * kCell;
                if (!inside(0, 1, 2, x, y) && !inside(0, 2, 3, x, y)) continue;
                const std::size_t i = std::size_t(r) * std::size_t(w) + std::size_t(c);
                if (float(z) < depth[i]) depth[i] = float(z), owner[i] = who;
            }
    }
};
Coarse g_coarse;
const Frame* g_frame = nullptr;  // the frame being sealed (its captured polygons)

int uf_find(std::array<int, 128>& p, int a) {
    while (p[std::size_t(a)] != a) a = p[std::size_t(a)] = p[std::size_t(p[std::size_t(a)])];
    return a;
}

// The pieces' decisions for one view, after its blocks are emitted: `range` holds each slot's polygons in g_out (begin,
// end; -1 not drawn), `cand` the candidates. Sets each drawn slot's share in g_fade.
void decide(int vi, const std::array<std::pair<std::int64_t, std::int64_t>, 128>& range, const std::array<bool, 128>& cand_in) {
    const View& vw = g_view[vi];
    FadeView& f = g_fade[vi];
    const std::uint64_t now = g_stats.frames;
    // Decided, on screen last frame and no camera cut since: its state carries.
    std::array<bool, 128> was{};
    for (int s = 0; s < 128; ++s) was[std::size_t(s)] = !f.cut && f.seen[std::size_t(s)] == now && f.known[std::size_t(s)];
    const auto known = [&](int s) { return was[std::size_t(s)]; };
    // A decided block stays with its piece while it is on screen, whatever its height now.
    std::array<bool, 128> cand = cand_in;
    for (int s = 0; s < 128; ++s)
        if (range[std::size_t(s)].first >= 0 && known(s)) cand[std::size_t(s)] = true;
    bool any = false;
    for (int s = 0; s < 128; ++s) any |= cand[std::size_t(s)];
    std::array<int, 128> state;  // per slot: -1 undecided (drawn), 0 drawn, 1 left out
    state.fill(-1);
    std::array<std::int32_t, 128> label{}, fresh{};  // the piece's lasting name; a new piece's (per root)
    std::array<int, 128> piece_root{};
    static const bool log = std::getenv("STRATOS_FADE_LOG") != nullptr;  // (developer: the decisions, by field)
    if (any) {
        Coarse& g = g_coarse;
        g.reset(vw);
        for (int s = 0; s < 128; ++s) {
            if (range[std::size_t(s)].first < 0) continue;
            for (std::int64_t i = range[std::size_t(s)].first; i < range[std::size_t(s)].second; ++i)
                g.fill(vw, (*g_out)[std::size_t(i)].corner, std::int16_t(cand[std::size_t(s)] ? s : -2));
        }
        if (g_frame)
            for (const Polygon& q : g_frame->polygons) {
                if (!q.has_view || q.offset_model || q.particle || q.cpu != vw.cpu) continue;
                float p[4][3];
                for (int k = 0; k < 4; ++k)
                    for (int c = 0; c < 3; ++c) p[k][c] = q.view[q.corner[k] & 3][c] / 65536.0f;
                g.fill(vw, p, -2);
            }
        // Pieces: candidates whose visible cells touch.
        std::array<int, 128> parent{};
        for (int s = 0; s < 128; ++s) parent[std::size_t(s)] = s;
        const auto at = [&](int r, int c) { return g.owner[std::size_t(r) * std::size_t(g.w) + std::size_t(c)]; };
        for (int r = 0; r < g.h; ++r)
            for (int c = 0; c < g.w; ++c) {
                const int a = at(r, c);
                if (a < 0) continue;
                if (c + 1 < g.w && at(r, c + 1) >= 0) parent[std::size_t(uf_find(parent, a))] = uf_find(parent, at(r, c + 1));
                if (r + 1 < g.h && at(r + 1, c) >= 0) parent[std::size_t(uf_find(parent, a))] = uf_find(parent, at(r + 1, c));
            }
        // ... and runs of consecutive candidate slots (the course's own order: membership that does not depend on which
        // fragments show this frame).
        for (int s = 0; s < 128; ++s)
            if (cand[std::size_t(s)] && cand[std::size_t((s + 1) & 127)])
                parent[std::size_t(uf_find(parent, s))] = uf_find(parent, (s + 1) & 127);
        // Support, per piece and column.
        std::array<int, 128> cols{}, hangs{};
        for (int c = 0; c < g.w; ++c) {
            std::array<int, 128> bottom;  // per piece root: its lowest visible cell in this column
            bottom.fill(-1);
            for (int r = 0; r < g.h; ++r) {
                const int a = at(r, c);
                if (a >= 0) bottom[std::size_t(uf_find(parent, a))] = r;
            }
            for (int root = 0; root < 128; ++root) {
                const int r = bottom[std::size_t(root)];
                if (r < 0) continue;
                ++cols[std::size_t(root)];
                if (r + 1 >= g.h) continue;
                const int below = at(r + 1, c);
                bool held = below == -2;
                if (below == -1) {
                    const double x = g.x0 + (c + 0.5) * kCell, y = g.y0 + (r + 1.5) * kCell;
                    held = elevation(vw, x, -y, double(vw.focal)) <= kLow;  // (the backdrop's painted ground)
                }
                if (!held) ++hangs[std::size_t(root)];
            }
        }
        // Pieces already decided: their members carried from the last frame. A piece whose decided blocks disagree (two
        // decided pieces met) keeps each block's own state: nothing changes in view.
        struct Piece {
            int known = 0, out = 0;
            std::int32_t label_in = 0x7fffffff, label_out = 0x7fffffff;
        };
        std::array<Piece, 128> pc{};
        for (int s = 0; s < 128; ++s) {
            if (!cand[std::size_t(s)] || !known(s)) continue;
            Piece& p = pc[std::size_t(uf_find(parent, s))];
            ++p.known;
            std::int32_t& l = f.hidden[std::size_t(s)] ? p.label_out : p.label_in;
            if (f.hidden[std::size_t(s)]) ++p.out;
            l = std::min(l, f.label[std::size_t(s)]);
        }
        for (int s = 0; s < 128; ++s) {
            if (!cand[std::size_t(s)]) continue;
            const int root = uf_find(parent, s);
            const Piece& p = pc[std::size_t(root)];
            piece_root[std::size_t(s)] = root;
            if (known(s)) {  // decided: its state sticks
                state[std::size_t(s)] = f.hidden[std::size_t(s)] ? 1 : 0;
                label[std::size_t(s)] = f.label[std::size_t(s)];
            } else if (p.known) {  // joins a decided piece: its state (drawn if the piece's blocks disagree)
                const bool out = p.out == p.known;
                state[std::size_t(s)] = out ? 1 : 0;
                label[std::size_t(s)] = out ? p.label_out : p.label_in;
                if (log && p.out && !out)
                    std::fprintf(stderr, "backdrop rule: field %llu view %d slot %d joins a mixed piece (drawn)\n",
                                 static_cast<unsigned long long>(sat::machine().field), vi, s);
            } else if (cols[std::size_t(root)] > 0) {  // a new piece, seen: decided once, now
                const double sky = double(hangs[std::size_t(root)]) / double(cols[std::size_t(root)]);
                state[std::size_t(s)] = sky > kHideShare ? 1 : 0;
                if (fresh[std::size_t(root)] == 0) {
                    fresh[std::size_t(root)] = ++f.next_label;
                    if (log)
                        std::fprintf(stderr, "backdrop rule: field %llu view %d piece %d decided %s (over the sky %.2f, %d columns)\n",
                                     static_cast<unsigned long long>(sat::machine().field), vi, root,
                                     state[std::size_t(s)] ? "out" : "drawn", sky, cols[std::size_t(root)]);
                }
                label[std::size_t(s)] = fresh[std::size_t(root)];
            }  // else hidden behind other geometry: undecided, drawn (it shows nothing)
        }
    }
    // A left out piece comes back when the game takes one of its blocks into its list: it fades in.
    for (int s = 0; s < 128; ++s)
        if (f.in_list[s] && known(s) && f.hidden[std::size_t(s)])
            for (int t = 0; t < 128; ++t)
                if (state[std::size_t(t)] == 1 && label[std::size_t(t)] == f.label[std::size_t(s)]) state[std::size_t(t)] = 0;
    for (int s = 0; s < 128; ++s) {
        f.known[std::size_t(s)] = false;
        if (range[std::size_t(s)].first < 0) {
            if (f.in_list[s]) f.seen[std::size_t(s)] = now + 1;  // (on screen, the game's)
            continue;
        }
        const bool h = state[std::size_t(s)] == 1;
        if (log && known(s) && h != f.hidden[std::size_t(s)])
            std::fprintf(stderr, "backdrop rule: field %llu view %d slot %d piece %d %s (%s)\n",
                         static_cast<unsigned long long>(sat::machine().field), vi, s, piece_root[std::size_t(s)],
                         h ? "fades out" : "fades in", h ? "IN VIEW" : "list");
        const float target = h ? 1.0f : 0.0f;
        float& share = f.share[std::size_t(s)];
        // Only a piece coming back (from the game's list) changes in view; it fades in.
        const float step = rate::halves() ? kFadeStep * 0.5f : kFadeStep;  // (a seal a step at tick 60; D0007)
        share = known(s) ? std::clamp(target, share - step, share + step) : target;
        f.hidden[std::size_t(s)] = h;
        f.known[std::size_t(s)] = state[std::size_t(s)] >= 0;
        f.label[std::size_t(s)] = label[std::size_t(s)];
        f.seen[std::size_t(s)] = now + 1;
    }
}

// The share left out of the slot's scenery this frame: its block's, when the block was drawn this frame.
float slot_share(int vi, int slot) {
    if (slot < 0 || slot > 127) return 0.0f;
    const float reach = reach_share(vi, slot);
    if (fade_off()) return reach;
    const FadeView& f = g_fade[vi];
    return std::max(reach, f.seen[std::size_t(slot)] == g_stats.frames + 1 ? f.share[std::size_t(slot)] : 0.0f);
}

void emit_course(int vi) {
    const View& vw = g_view[vi];
    fade_update(vi);
    // (survey) the classes of the slots
    std::int8_t cls[128];
    const bool survey = survey_on();
    if (survey) {
        bool listed[128] = {}, whole[128] = {}, side[128] = {};
        const std::uint32_t ids = vi ? 0x060aa1d4 : 0x060aa140;
        const int count = s16(vi ? 0x060aa022 : 0x060aa002);
        for (int i = 0; i < count && i < 128; ++i) listed[u8(ids + std::uint32_t(i)) & 0x7f] = true;
        const SelSeen& s = g_sel_seen[vi];
        if (s.valid) {
            sel_walk(s, s.sector, false, false, whole);
            sel_walk(s, s.sector + 1, false, false, side);
            sel_walk(s, s.sector + 15, false, false, side);
        }
        for (int i = 0; i < 128; ++i) cls[i] = std::int8_t(listed[i] ? 0 : whole[i] ? 1 : side[i] ? 2 : 3);
        std::memcpy(g_cls[vi], cls, sizeof cls);
        ++g_survey.frames;
    }
    Ctx c;
    c.m = vw.m, c.shift = 11, c.path = Path::clip, c.block = vw.block;
    c.near_plane = vw.near_plane, c.far_plane = vw.far_plane, c.focal = vw.focal, c.cpu = vw.cpu, c.chain = vw.chain;
    c.keep_far = true;
    c.float_geo = g_float_geo && g_full;
    const bool rule = !fade_off();
    std::array<std::pair<std::int64_t, std::int64_t>, 128> range;
    range.fill({-1, -1});
    std::array<bool, 128> cand{};
    const std::size_t first = g_out->size();
    for (const std::uint32_t model : g_slot_models) {
        const HostModel& h = model_of(model, false);
        // The block's sphere in camera space (the loader's shift: a model unit is 2^shift / 65536 of a unit).
        const double k = double(1 << c.shift) / 65536.0;
        double cc[3];
        for (int row = 0; row < 3; ++row)
            cc[row] = (double(vw.m.m[row * 4]) * h.centre[0] + double(vw.m.m[row * 4 + 1]) * h.centre[1] +
                       double(vw.m.m[row * 4 + 2]) * h.centre[2]) * k + double(vw.m.m[row * 4 + 3]);
        const double r = double(h.radius) * double(1 << c.shift) * 1.01 + 65536.0;
        if (!on_wide_screen(vw, cc[0], cc[1], cc[2], r)) {
            ++g_stats.course_blocks_culled;
            continue;
        }
        if (const auto ms = g_model_slot.find(model); ms != g_model_slot.end() && reach_share(vi, ms->second) >= 1.0f) {
            ++g_stats.course_blocks_culled;  // (out of the reach)
            continue;
        }
        auto it = g_taken.find(std::uint64_t(vi) << 32 | model);
        // Float geometry: the block's polygons all come from here (the game's own copies are not drawn).
        c.taken = !c.float_geo && it != g_taken.end() ? &it->second : nullptr;
        const std::size_t before = g_out->size();
        emit(c, model, false);
        g_stats.course_polys += g_out->size() - before;
        // (the backdrop rule, below: the slot's polygons and whether it is a candidate)
        const auto ms = g_model_slot.find(model);
        if (ms != g_model_slot.end() && range[std::size_t(ms->second)].first < 0) {
            range[std::size_t(ms->second)] = {std::int64_t(before), std::int64_t(g_out->size())};
            if (rule) cand[std::size_t(ms->second)] = candidate(vi, ms->second, h);
        }
        const float share = 0.0f;  // (survey print: decided after the loop)
        if (survey && g_out->size() > before) {
            int slot = -1;
            for (std::uint32_t sl = 0; sl < 128 && slot < 0; ++sl)
                if (u32(0x06048000 + sl * 4) == model) slot = int(sl);
            const int cl = slot < 0 ? 3 : cls[slot];
            const double zc = cc[2] / 65536.0;
            ++g_survey.blocks[cl];
            g_survey.polys[cl] += g_out->size() - before;
            ++g_survey.depth_hist[cl][zc < 100 ? 0 : zc < 200 ? 1 : zc < 300 ? 2 : zc < 400 ? 3 : zc < 600 ? 4 : 5];
            double elo = 1e9, ehi = -1e9;
            for (std::size_t i = before; i < g_out->size(); ++i)
                for (int q = 0; q < 4; ++q) {
                    const HostPoly& o = (*g_out)[i];
                    const double e = elevation(vw, o.corner[q][0], o.corner[q][1], o.corner[q][2]);
                    elo = std::min(elo, e), ehi = std::max(ehi, e);
                }
            double height = 0;
            const double low = lowest_elevation(vw, h, c.shift, &height);
            ++g_survey.elev_hist[cl][elev_bin(low)];
            if (sat::machine().field <= survey_field() && sat::machine().field + 2 > survey_field()) {
                // screen box of the emitted polygons (dots of the 4:3 picture, the half extents' frame)
                double lo[2] = {1e9, 1e9}, hi[2] = {-1e9, -1e9};
                for (std::size_t i = before; i < g_out->size(); ++i)
                    for (int q = 0; q < 4; ++q) {
                        const HostPoly& o = (*g_out)[i];
                        if (o.corner[q][2] <= 0) continue;
                        const double sx = double(vw.focal) * o.corner[q][0] / o.corner[q][2];
                        const double sy = -double(vw.focal) * o.corner[q][1] / o.corner[q][2];
                        lo[0] = std::min(lo[0], sx), lo[1] = std::min(lo[1], sy);
                        hi[0] = std::max(hi[0], sx), hi[1] = std::max(hi[1], sy);
                    }
                const SelSeen& s = g_sel_seen[vi];
                const int along = slot < 0 ? 999 : ((slot - int(s.base >> 2)) % 128 + 192) % 128 - 64;
                std::fprintf(stderr, "far survey: field %llu view %d slot %3d (along %+4d) model %08x class %d depth %7.1f "
                             "r %6.1f polys %4zu screen x %6.0f..%6.0f y %6.0f..%6.0f elev %6.1f..%6.1f lowest vertex %6.1f "
                             "(%6.1f units up) share %.2f sector %u base %u limit %02x\n",
                             static_cast<unsigned long long>(sat::machine().field), vi, slot, along, model, cl, zc,
                             r / 65536.0, g_out->size() - before, lo[0], hi[0], lo[1], hi[1], elo, ehi, low, height,
                             double(share), s.sector,
                             s.base >> 2, s.limit);
            }
        }
    }
    if (!rule && g_reach <= 0) return;
    // The backdrop rule: the pieces' decisions, then each slot's polygons faded or left out (and by the reach).
    if (rule) decide(vi, range, cand);
    const FadeView& f = g_fade[vi];
    std::vector<HostPoly>& out = *g_out;
    std::size_t to = first;
    std::vector<float> share_of(out.size() - first, 0.0f);
    for (int s = 0; s < 128; ++s) {
        const auto& rg = range[std::size_t(s)];
        if (rg.first < 0) continue;
        const float sh = std::max(rule ? f.share[std::size_t(s)] : 0.0f, reach_share(vi, s));
        if (sh >= 1.0f) ++g_stats.backdrop_hidden;
        else if (sh > 0.0f) ++g_stats.backdrop_fading;
        for (std::int64_t i = rg.first; i < rg.second; ++i) share_of[std::size_t(i) - first] = sh;
    }
    for (std::size_t i = first; i < out.size(); ++i) {
        const float sh = share_of[i - first];
        if (sh >= 1.0f) continue;
        out[i].fade = sh;
        if (to != i) out[to] = out[i];
        ++to;
    }
    out.resize(to);
}

// ---- Animation clocks (worker AG) --------------------------------------------------------------------------------
//
// The animated handlers step their frame only when they draw (0x0601ce8c), so a copy the host draws off the game's 4:3
// screen (or past its depth limit, or in a block the game left out) would hold one frame. Each animated object gets a
// host clock, keyed by its node: its frame state as the node keeps it, stepped once per game frame in which the object
// is processed (its handler ran, drawn or culled, or the host drew it from a block the game left out), whether the
// game drew it or not. When the clock equals the node and the game steps it this frame (locked), the step is the
// game's own (the node's state after its handler, read at the seal): an object that stays on the 4:3 screen follows
// the game exactly, random pauses included. Otherwise the clock steps by the handler's rules on host state (its own
// random numbers for the pauses), and the game's draw of the object, when there is one, is replaced by the host's at
// the clock's frame (Polygon::replaced; the modern renderer only), so nothing jumps where the object crosses the 4:3
// line. The game's random seed and memory are never touched.

enum class Anim : std::uint8_t {
    none,
    two_part,  // 0x0601c814 / 0x0601c83c: animations 0x0601CE64 and 0x0601CE78 (back and forth), random pauses
    animal,    // 0x0601c96c / 0x0601c9a2: by its state, 0x0601CDA8 / 0x0601CDB4 / 0x0601CDC0 (looping)
    glide,     // 0x0601cb14 / 0x0601cb52: 0x0601CDDC (looping)
    fly,       // 0x0601cc2c / 0x0601cc46: 0x0601CDF8 (looping)
    flag,      // 0x0601c2f4 / 0x0601c326: frame list +48 (steps whether drawn or not)
    bob,       // 0x0601ccac / 0x0601cccc: the phase +44 (steps whether drawn or not)
};

// The object kind of a handler; `set_up`: the handler runs after the first frame (the node holds the state).
Anim anim_of(std::uint32_t handler, bool& set_up) {
    set_up = true;
    switch (handler) {
    case 0x0601c83c: return Anim::two_part;
    case 0x0601c9a2: return Anim::animal;
    case 0x0601cb52: return Anim::glide;
    case 0x0601cc46: return Anim::fly;
    case 0x0601c326: return Anim::flag;
    case 0x0601cccc: return Anim::bob;
    default: break;
    }
    set_up = false;
    switch (handler) {
    case 0x0601c814: return Anim::two_part;
    case 0x0601c96c: return Anim::animal;
    case 0x0601cb14: return Anim::glide;
    case 0x0601cc2c: return Anim::fly;
    case 0x0601c2f4: return Anim::flag;
    case 0x0601ccac: return Anim::bob;
    default: return Anim::none;
    }
}

struct Clock {
    Anim kind = Anim::none;
    std::int8_t f = 0, s = 1;            // +14 frame, +15 step (two_part: the first animation's)
    std::int8_t f2 = 0, s2 = 0;          // +16, +17: two_part's second animation
    std::int16_t pause = 0, pause2 = 0;  // +18, +48: two_part's pause counts
    std::int16_t frame48 = 0;            // flag: +48, the byte offset in its frame list
    std::uint32_t phase = 0;             // bob: +44
    std::uint32_t seed = 0;              // the host's own random numbers (two_part's pauses)
    std::uint16_t heading = 0;           // animal, first frame not run: the heading the host draws it at (a node hash;
                                         // the game's own is drawn from its seed by the first frame, never here)
    std::uint32_t handler = 0;           // as last seen
    std::uint64_t seen = ~0ull;          // the frame (g_stats.frames) it was last processed in
    std::uint64_t touched = 0;           // the frame it was last looked up in
    std::uint64_t drawn = ~0ull;         // the frame it was last drawn in (by the game or the host)
    bool locked = false;                 // this frame: equal to the node, and the game steps it
};

std::unordered_map<std::uint32_t, Clock> g_clocks;  // by node address
bool g_side_run = false;                            // worker Z's side run is running the game's code
bool g_replacing = false;                           // anim_begin: the game's polygons are replaced
std::uint32_t g_anim_tag = 0, g_next_tag = 1;       // (the check) the game-drawn object being compared
std::unordered_map<std::uint32_t, std::vector<HostPoly>> g_anim_check;  // (the check) by tag, the host's polygons

// A host-only number per node (the random starts the game would draw from its seed): a hash of the node address.
std::uint32_t node_hash(std::uint32_t node) {
    std::uint32_t x = node * 0x9e3779b9u;
    x ^= x >> 16, x *= 0x85ebca6bu, x ^= x >> 13, x *= 0xc2b2ae35u, x ^= x >> 16;
    return x;
}

// The node's state as the clock keeps it.
void from_node(Clock& c, std::uint32_t o) {
    c.f = s8(o + 14), c.s = s8(o + 15), c.f2 = s8(o + 16), c.s2 = s8(o + 17);
    c.pause = s16(o + 18), c.pause2 = s16(o + 48);
    c.frame48 = s16(o + 48);
    c.phase = u32(o + 44);
}

// A clock for an object whose first frame has not run: its first frame's set-up, the random parts from node_hash.
void first_frame(Clock& c, std::uint32_t o) {
    const std::uint32_t h = node_hash(o);
    c.f = 0, c.s = 1, c.f2 = 0, c.s2 = 0, c.pause = 0, c.pause2 = 0, c.frame48 = 0, c.phase = 0;
    switch (c.kind) {
    case Anim::two_part: c.pause = std::int16_t(h & 0xff), c.pause2 = std::int16_t((h >> 8) & 0xff); break;  // & 0xff
    case Anim::glide: c.f = std::int8_t(h & 0x1f); break;                                                    // & 0x1f
    case Anim::flag: c.frame48 = std::int16_t(h & 0x7c); break;                                              // & 0x7c
    case Anim::bob: c.phase = h & 0x7fff; break;                                                             // & 0x7fff
    default: break;
    }
}

bool equal_to_node(const Clock& c, std::uint32_t o) {
    switch (c.kind) {
    case Anim::two_part:
        return c.f == s8(o + 14) && c.s == s8(o + 15) && c.f2 == s8(o + 16) && c.s2 == s8(o + 17) &&
               c.pause == s16(o + 18) && c.pause2 == s16(o + 48);
    case Anim::animal:
    case Anim::glide:
    case Anim::fly: return c.f == s8(o + 14) && c.s == s8(o + 15);
    case Anim::flag: return c.frame48 == s16(o + 48);
    case Anim::bob: return c.phase == u32(o + 44);
    default: return false;
    }
}

// The clock of an animated object (null for the others), made on first sight: from the node when the game has set
// it up, else as its first frame would. A first-frame handler put back on a node that already had a clock (the lists
// are rebuilt) keeps the clock.
Clock* clock_for(std::uint32_t o, std::uint32_t handler) {
    bool set_up = false;
    const Anim kind = anim_of(handler, set_up);
    if (kind == Anim::none) return nullptr;
    auto it = g_clocks.find(o);
    if (it != g_clocks.end() && it->second.kind == kind) {
        it->second.touched = g_stats.frames;
        return &it->second;
    }
    Clock& c = g_clocks[o];
    c = {};
    c.kind = kind;
    c.touched = g_stats.frames;
    c.seed = node_hash(o ^ 0x5a5a5a5au);
    c.heading = std::uint16_t(node_hash(o ^ 0x3c3c3c3cu));
    if (set_up) from_node(c, o);
    else first_frame(c, o);
    ++g_stats.clocks;
    g_stats.clocks_max = std::max<std::uint64_t>(g_stats.clocks_max, g_clocks.size());
    return &c;
}

// The object is processed this frame; `game_steps`: the game steps its state this frame (it drew it, or the kind
// steps regardless). The first sighting of a frame decides. A clock that is not the node's takes the node's state when
// nobody drew the object in the last frame (nothing on screen jumps): when the game steps it, it follows the game from
// then on.
void processed(Clock& c, std::uint32_t o, std::uint32_t handler, bool game_steps) {
    if (c.seen == g_stats.frames) return;
    c.seen = g_stats.frames;
    c.handler = handler;
    bool set_up = false;
    anim_of(handler, set_up);
    const bool equal = set_up && equal_to_node(c, o);
    if (set_up && !equal && !(c.drawn != ~0ull && c.drawn + 1 >= g_stats.frames)) {
        const std::uint32_t seed = c.seed;
        from_node(c, o);
        c.seed = seed;
        ++g_stats.clock_resyncs;
    }
    c.locked = game_steps && set_up && equal_to_node(c, o);
}

// 0x0601ce8c's step on host state: returns the frame reached.
int step_frame(std::int8_t& f, std::int8_t s, std::uint32_t anim, int mode) {
    const int frames = s16(anim);
    const int next = int(f) + int(s);
    f = std::int8_t(next);
    const int reached = std::abs(next);
    if (reached < frames) return reached;
    const int value = mode == 0 ? 0 : mode == 1 ? 1 - frames : frames - 1;
    f = std::int8_t(value);
    return value;
}

// 0x0601c83c's two_part_step on host state, the pause from the host's own random numbers (the game's generator,
// 0x0601d6cc, on the clock's seed).
void two_part(Clock& c, std::int8_t& f, std::int8_t& s, std::int16_t& pause, std::uint32_t anim, int turn,
              std::uint32_t mask, int pause_add) {
    if (pause != 0) {
        --pause;
        s = 0;
        step_frame(f, s, anim, 1);
        return;
    }
    s = 1;
    const int reached = step_frame(f, s, anim, 1);
    if ((turn != 0 && reached == turn) || reached == 0) {
        c.seed = c.seed * 5 + 0x3537;
        pause = std::int16_t((c.seed & mask) + std::uint32_t(pause_add));
    }
}

// The animal's animation by its state (table 0x0601CB08); 0 when it draws nothing (running past 90 frames). Before its
// first frame (state not set up): grazing.
std::uint32_t animal_anim(std::uint32_t o, std::uint32_t handler) {
    if (handler != 0x0601c9a2) return 0x0601cda8;
    switch (u32(0x0601cb08 + std::uint32_t(std::int32_t(s16(o + 18))))) {
    case 0x0601c9e4: return 0x0601cda8;
    case 0x0601ca58: return 0x0601cdb4;
    case 0x0601ca84: return s16(o + 48) > 0x5a ? 0u : 0x0601cdc0u;
    default: return 0;
    }
}

// One game frame of the clock (at the seal): the game's step when locked (the node after its handler), else the
// handler's step on host state.
void step_clock(Clock& c, std::uint32_t o) {
    if (c.locked) {
        const std::uint32_t seed = c.seed;
        from_node(c, o);
        c.seed = seed;
        ++g_stats.clock_game_steps;
        return;
    }
    ++g_stats.clock_host_steps;
    // At tick 60 (D0007) a seal is a step: the frames step on the even sub-step, as the handlers' (code_0601c.cpp), and
    // the bobbing phase takes half its step each.
    if (c.kind == Anim::bob) {
        c.phase += std::uint32_t(rate::half(91));
        return;
    }
    if (!rate::full()) return;
    switch (c.kind) {
    case Anim::two_part:
        two_part(c, c.f, c.s, c.pause, 0x0601ce64, 29, 0x7f, 64);
        two_part(c, c.f2, c.s2, c.pause2, 0x0601ce78, 0, 0x7f, 0);
        return;
    case Anim::animal:
        if (const std::uint32_t anim = animal_anim(o, c.handler)) step_frame(c.f, c.s, anim, 0);
        return;
    case Anim::glide: step_frame(c.f, c.s, 0x0601cddc, 0); return;
    case Anim::fly: step_frame(c.f, c.s, 0x0601cdf8, 0); return;
    case Anim::flag: c.frame48 = std::int16_t((c.frame48 + 4) & 0x7c); return;
    case Anim::bob: c.phase += 91; return;
    default: return;
    }
}

// 0x0601cccc's lift: 0.1 x the sine of the phase (0x0601b76c).
std::int32_t bob_lift(std::uint32_t phase) {
    const std::int32_t sine = std::int32_t(s16(0x060a15a0 + ((phase >> 2) & 0x3ffc))) * 4;
    return sh2::mul_high(sine, 0x19999999);
}

// (debug) STRATOS_ANIM_DEBUG: a line per animated object drawn (host, game, substituted).
bool anim_debug() {
    static const bool on = std::getenv("STRATOS_ANIM_DEBUG") != nullptr;
    return on;
}

// ---- Scenery objects ---------------------------------------------------------------------------------------------

// The handlers' steps before their sphere test: the object's matrix at the test and its radius; false when it is not
// drawn at all (removed, waiting, uninitialised or unknown).
// `ck`: the object's animation clock (the bobbing object's phase), when it has one.
bool before_test(std::uint32_t handler, const Mat& cam, std::uint32_t o, Mat& t, std::int32_t& radius,
                 const Clock* ck) {
    t = cam;
    const auto common = [&](bool turn, std::int32_t r) {
        translate_at(t, o + 20);
        if (turn) rot_y(t, s32(o + 36));
        radius = r;
    };
    switch (handler) {
    case 0x0601c2a0:
    case 0x0601c2ae: common(true, 0x40000); return true;
    case 0x0601c470:
    case 0x0601c488: {
        common(true, 0x30000);
        const std::int32_t sc =
            sh2::fixmul(std::int32_t(std::uint32_t(std::int32_t(s16(o + 18))) << 16), 0x199a) + 0x10000;
        scale(t, sc, sc, sc);
        return true;
    }
    case 0x0601c4e4:
    case 0x0601c4f8: common(false, 0x10000); return true;
    case 0x0601c530:
        if (s16(0x060aa860) != 0) return false;
        [[fallthrough]];
    case 0x0601c554:
        if (u8(0x060d0102) != 0) return false;
        common(false, 0x10000);
        return true;
    case 0x0601c326:
        if (s16(o + 18) == 0 && u8(0x060d0102) != 0) return false;
        common(true, 0x20000);
        return true;
    case 0x0601c39a:  // (the start gantry: no test; a sphere for the host's)
        if (u8(0x060d0102) != 0) return false;
        common(true, 0x100000);
        scale(t, 0xe666, 0xe666, 0x10000);
        return true;
    case 0x0601c06c:
    case 0x0601c078: {
        common(true, 0x40000);
        const std::uint32_t entry = 0x0601c190 + std::uint32_t(std::int32_t(s16(o + 18))) * 16;
        translate(t, s32(entry + 4), s32(entry + 8), 0);
        scale(t, s32(entry), 0x10000, 0x10000);
        return true;
    }
    case 0x0601c83c: common(false, 0x20000); return true;
    case 0x0601c9a2:
        if (s16(0x060b00ca) != 0) return false;
        common(false, 0x10000);
        return true;
    case 0x0601cb52: {
        const std::int32_t kind = s16(o + 18);
        const std::int32_t age = std::int32_t(s16(o + 16)) + (rate::full() ? 1 : 0);  // (as 0x0601cb52; D0007)
        if (s8(0x0601cc1c + std::uint32_t(kind)) == 0 || age > 600) return false;
        if (s16(0x060b00ca) != 0) return false;
        common(false, 0x10000);
        return true;
    }
    case 0x0601cc2c:
    case 0x0601cc46: common(false, 0x20000); return true;
    case 0x0601cccc: {
        const std::int32_t lift = bob_lift(ck ? ck->phase : u32(o + 44));
        translate(t, s32(o + 20), add(s32(o + 24), lift), s32(o + 28));
        radius = 0x10000;
        return true;
    }
    case 0x0601c564:
    case 0x0601c684:
    case 0: return false;
    // First frames that have not run (blocks the game has not drawn yet): drawn as their first frame sets them up,
    // with a random start (frame, heading, phase) taken as 0, so the object is there before its block is.
    case 0x0601c2f4:  // raised by 1.0, a random frame
        if (s16(0x060aa860) != 0) return false;
        ++g_stats.uninitialised;
        translate(t, s32(o + 20), add(s32(o + 24), 0x10000), s32(o + 28));
        rot_y(t, s32(o + 36));
        radius = 0x20000;
        return true;
    case 0x0601c370:  // raised by 8.0 (+28)
        if (s16(0x060aa860) != 0) return false;
        ++g_stats.uninitialised;
        translate(t, s32(o + 20), s32(o + 24), add(s32(o + 28), 0x80000));
        rot_y(t, s32(o + 36));
        scale(t, 0xe666, 0xe666, 0x10000);
        radius = 0x100000;
        return true;
    case 0x0601c814: ++g_stats.uninitialised; common(false, 0x20000); return true;
    case 0x0601c96c:
    case 0x0601cb14:
        if (s16(0x060aa860) == 6) return false;
        if (handler == 0x0601cb14 && s8(0x0601cc1c + std::uint32_t(std::int32_t(s16(o + 18)))) == 0) return false;
        ++g_stats.uninitialised;
        common(false, 0x10000);
        return true;
    case 0x0601ccac: {  // (with a clock: lifted by its phase, as 0x0601cccc will)
        ++g_stats.uninitialised;
        if (!ck) {
            common(false, 0x10000);
            return true;
        }
        translate(t, s32(o + 20), add(s32(o + 24), bob_lift(ck->phase)), s32(o + 28));
        radius = 0x10000;
        return true;
    }
    default: ++g_stats.unknown; return false;
    }
}

// 0x0601ce8c without its step: the animation `anim` at the frame byte `frame`, each part a plain model.
void animation(const Ctx& base, std::uint32_t anim, std::int8_t frame) {
    const int parts = s16(anim + 2);
    const int f = std::abs(int(frame));
    const std::int32_t step = std::int16_t(std::int16_t(f) * std::int16_t(parts));
    std::uint32_t key = u32(anim + 4) + std::uint32_t(step * 20);
    std::uint32_t models = anim + 8;
    for (int n = parts; n > 0 && n < 64; --n, key += 20, models += 4) {
        Ctx c = base;
        translate_at(c.m, key);
        rot_z(c.m, s16(key + 12));
        rot_y(c.m, s16(key + 14));
        rot_x(c.m, s16(key + 16));
        emit(c, u32(models), false);
    }
}

// The handlers' steps after their test (`t` the matrix at it): what they draw. `ck`: the object's animation clock,
// whose frame is drawn instead of the node's.
void after_test(std::uint32_t handler, const Mat& t, std::uint32_t o, Ctx c, const Clock* ck) {
    c.m = t;
    c.shift = 6;
    const std::int8_t f14 = ck ? ck->f : s8(o + 14);
    const std::int8_t f16 = ck ? ck->f2 : s8(o + 16);
    const std::int16_t w48 = ck ? ck->frame48 : s16(o + 48);
    const auto plain = [&](std::uint32_t model) {
        c.path = Path::plain;
        if (model) emit(c, model, false);
    };
    const auto clipped = [&](std::uint32_t model) {
        c.path = Path::clip;
        if (model) emit(c, model, false);
    };
    const auto sprite = [&](std::uint32_t model, std::int32_t size) {
        c.path = Path::sprite, c.size = size;
        if (model) emit(c, model, true);
    };
    switch (handler) {
    case 0x0601c2a0: clipped(u32(0x0601c2dc + 4 * std::uint32_t(std::int32_t(s16(o + 16))))); return;
    case 0x0601c2ae: clipped(u32(o + 44)); return;
    case 0x0601c470: plain(u32(0x0601c4d4 + 4 * (std::uint32_t(u16(o + 16)) & 3))); return;
    case 0x0601c488: plain(u32(o + 44)); return;
    case 0x0601c4e4:
    case 0x0601c530:
    case 0x0601c4f8:
    case 0x0601c554: {
        const std::uint32_t model = handler == 0x0601c4f8 || handler == 0x0601c554
                                        ? u32(o + 44)
                                        : u32(0x0601c614 + 4 * std::uint32_t(std::int32_t(s16(o + 16))));
        sprite(model, ((u16(o + 18) ^ u8(0x060d0114)) & 1) ? -1 : 1);
        return;
    }
    case 0x0601c326: plain(u32(u32(o + 44) + std::uint32_t(std::int32_t(w48)))); return;
    case 0x0601c39a: clipped(0x060f5fe0); return;
    case 0x0601c06c:
    case 0x0601c078:
    case 0x0601c0f0:
    case 0x0601c116: {
        std::uint32_t kind = handler;
        if (handler == 0x0601c06c || handler == 0x0601c078) {
            const std::uint32_t entry = 0x0601c190 + std::uint32_t(std::int32_t(s16(o + 18))) * 16;
            kind = u32(0x0601c0c4 + u32(entry + 12) * 4);
        }
        const std::uint32_t type = 4 * std::uint32_t(std::int32_t(s16(o + 16)));
        if (kind == 0x0601c0d0 || kind == 0x0601c0f0) clipped(u32(0x0601c290 + type));
        else if (kind == 0x0601c116) {
            if (u8(0x060d0101) != 0) clipped(u32(0x0601c298 + type));
            else if (u8(0x060d0100) != 0) clipped(u32(0x0601c290 + type));
        }
        return;
    }
    case 0x0601c83c: {
        Mat r = t;
        rot_y(r, s32(o + 36));
        c.m = r;
        c.path = Path::plain;
        animation(c, 0x0601ce64, f14);
        animation(c, 0x0601ce78, f16);
        return;
    }
    case 0x0601c9a2: {
        Mat r = t;
        rot_y(r, add(s32(o + 36), 0x8000));
        c.m = r;
        c.path = Path::plain;
        switch (u32(0x0601cb08 + std::uint32_t(std::int32_t(s16(o + 18))))) {
        case 0x0601c9e4: animation(c, 0x0601cda8, f14); break;
        case 0x0601ca58: animation(c, 0x0601cdb4, f14); break;
        case 0x0601ca84:
            if (!(s16(o + 48) > 0x5a)) animation(c, 0x0601cdc0, f14);
            break;
        default: break;
        }
        return;
    }
    case 0x0601cb52: {
        Mat r = t;
        rot_y(r, s32(o + 36));
        scale(r, 0x4ccc, 0x4ccc, 0x4ccc);
        c.m = r;
        c.path = Path::plain;
        animation(c, 0x0601cddc, f14);
        return;
    }
    case 0x0601cc2c:
    case 0x0601cc46: {
        Mat r = t;
        rot_y(r, s32(o + 36));
        c.m = r;
        c.path = Path::plain;
        animation(c, 0x0601cdf8, ck ? f14 : handler == 0x0601cc2c ? std::int8_t(0) : f14);
        return;
    }
    case 0x0601cccc:
    case 0x0601ccac: sprite(0x060fcc24, -1); return;
    case 0x0601c2f4:
        plain(u32((s16(o + 16) == 0 ? 0x060f5ee0u : 0x060f5f60u) + (ck ? std::uint32_t(std::int32_t(w48)) : 0u)));
        return;
    case 0x0601c370: clipped(0x060f5fe0); return;
    case 0x0601c814: {
        Mat r = t;
        rot_y(r, s32(o + 36));
        c.m = r;
        c.path = Path::plain;
        animation(c, 0x0601ce64, ck ? f14 : std::int8_t(0));
        animation(c, 0x0601ce78, ck ? f16 : std::int8_t(0));
        return;
    }
    case 0x0601c96c: {
        // Before its first frame the node's heading (+36) is still 0: the host's heading stands in for the one
        // the first frame will draw (the game's random seed is not drawn here).
        Mat r = t;
        const std::int32_t heading = ck ? std::int32_t(ck->heading) : s32(o + 36);
        rot_y(r, add(heading, 0x8000));
        c.m = r;
        c.path = Path::plain;
        animation(c, 0x0601cda8, ck ? f14 : std::int8_t(0));
        return;
    }
    case 0x0601cb14: {
        Mat r = t;
        rot_y(r, s32(o + 36));
        scale(r, 0x4ccc, 0x4ccc, 0x4ccc);
        c.m = r;
        c.path = Path::plain;
        animation(c, 0x0601cddc, ck ? f14 : std::int8_t(0));
        return;
    }
    default: return;
    }
}

// The sphere test of 0x0601d8d4 at the widened extents (no depth limit with full distance).
bool wide_test(const Mat& t, std::int32_t radius, bool& past_depth) {
    const std::int32_t z = t.m[11];
    if (z <= 0) return false;
    past_depth = !(0x00fa0000 > z);
    if (past_depth && !g_full) return false;
    const std::int64_t dividend = std::int64_t(s16(0x060d148c)) * (std::int64_t(1) << 32) + 1;
    const std::int32_t q = sh2::div64(dividend, z);
    const std::uint32_t half = u32(0x060d1418);
    const std::int32_t hw = std::int16_t(half >> 16), hh = std::int16_t(half);
    const std::int32_t hww = std::int32_t(std::ceil(double(hw) * std::max(1.0, g_aspect / (4.0 / 3.0)))) + 2;
    const std::int32_t x = sh2::mul_high(q, t.m[3]), y = sh2::mul_high(q, t.m[7]);
    // Y as the game tests it (half the radius); X with twice the radius, so an object is there before its edge
    // reaches the widened picture's (the game's half radius drops objects still partly on its screen).
    const std::int32_t r = sh2::mul_high(q, std::int32_t(std::uint32_t(radius) >> 1));
    const std::int32_t rx = sh2::mul_high(q, std::int32_t(std::uint32_t(radius) << 1));
    return x - rx <= hww && x + rx >= -hww && y - r <= hh && y + r >= -hh;
}

Ctx object_ctx(std::uint32_t block) {
    Ctx c;
    c.block = block;
    c.near_plane = s32(0x06018440);
    c.far_plane = s32(block + 4);
    c.focal = s16(block + 140);
    c.cpu = block == kSlave ? 1 : 0;
    c.chain = std::uint8_t(u32(block + 36) & 0xff);
    c.keep_far = g_full;
    return c;
}

// The scenery of the slots absent from the view's scenery list (their handlers do not run this frame).
void emit_scenery(int vi, bool two_views) {
    const View& vw = g_view[vi];
    const bool second = two_views && vi == 1;
    const std::uint32_t ids = vi ? 0x060aa1d4 : 0x060aa140;
    const int count = s16(vi ? 0x060aa022 : 0x060aa002);
    bool listed[128] = {};
    for (int i = 0; i < count && i < 128; ++i) listed[u8(ids + std::uint32_t(i)) & 0x7f] = true;
    const std::uint32_t index = second ? 0x060d0e00 : 0x060d0c00;
    const std::uint32_t objects = second ? 0x060ea000 : 0x060e4000;
    const Ctx base = object_ctx(vw.block);
    // The scenery's camera: the view's matrix as the course blocks got it (0x060D1000; 0x060D1800 for the second view,
    // as the handlers get them).
    const Mat cam = vw.m;
    for (std::uint32_t slot = 0; slot < 128; ++slot) {
        if (listed[slot]) continue;
        const std::uint32_t entry = index + slot * 4;
        std::uint32_t n = u16(entry + 2);
        for (std::uint32_t o = objects + u16(entry); n != 0 && n < 4096; --n, o += 64) {
            const std::uint32_t handler = u32(o);
            Mat t;
            std::int32_t radius = 0;
            Clock* ck = clock_for(o, handler);
            if (!before_test(handler, cam, o, t, radius, ck)) continue;
            if (ck) processed(*ck, o, handler, false);  // (its handler does not run: the host steps it)
            bool past = false;
            if (!wide_test(t, radius, past)) continue;
            const float share = slot_share(vi, int(slot));  // (the backdrop rule: its block's share)
            if (share >= 1.0f) {
                ++g_stats.backdrop_objects_hidden;
                continue;
            }
            if (share > 0.0f) ++g_stats.backdrop_objects_fading;
            const std::size_t before = g_out->size();
            after_test(handler, t, o, base, ck);
            for (std::size_t i = before; i < g_out->size(); ++i) (*g_out)[i].fade = share;
            if (ck && g_out->size() > before) {
                ck->drawn = g_stats.frames;
                if (anim_debug())
                    std::fprintf(stderr, "anim: field %llu node %08x handler %08x host-drawn from a left-out block, "
                                 "frame %d/%d/%d z %.1f\n", static_cast<unsigned long long>(sat::machine().field), o,
                                 handler, ck->f, ck->f2, ck->frame48, t.m[11] / 65536.0);
            }
            ++g_stats.objects;
            g_stats.object_polys += g_out->size() - before;
            if (survey_on() && g_out->size() > before) {
                ++g_survey.scenery_objects[g_cls[vi][slot]];
                g_survey.scenery_polys[g_cls[vi][slot]] += g_out->size() - before;
            }
        }
    }
}

double ms_since(std::chrono::steady_clock::time_point t0) {
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}
double g_hook_ms = 0;

// (run's check) The course polygons the game drew and captured, made again by the host.
void check_frame(const Frame& frame) {
    std::unordered_map<std::uint64_t, std::pair<std::vector<HostPoly>, std::vector<std::int32_t>>> made;
    std::unordered_map<std::uint64_t, std::vector<std::int32_t>> culled_made;
    std::uint32_t last_group = 0;
    for (const Polygon& p : frame.polygons) {
        if (!p.block_model || p.block_index < 0 || !p.has_view) continue;
        if (p.near_group && p.near_group == last_group) continue;  // (a cut's other piece)
        last_group = p.near_group;
        const View& vw = g_view[p.block_view & 1];
        if (!vw.valid) continue;
        const std::uint64_t key = std::uint64_t(p.block_view) << 32 | p.block_model;
        auto it = made.find(key);
        auto& culled_idx = culled_made[key];
        if (it == made.end()) {
            it = made.emplace(key, std::pair<std::vector<HostPoly>, std::vector<std::int32_t>>{}).first;
            Ctx c;
            c.m = vw.m, c.shift = 11, c.path = Path::clip, c.block = vw.block, c.near_plane = vw.near_plane;
            c.far_plane = vw.far_plane, c.focal = vw.focal, c.no_cull = true, c.index_out = &it->second.second;
            std::vector<HostPoly>* keep = g_out;
            g_out = &it->second.first;
            emit(c, p.block_model, false);
            // The same with the host's culling (back faces, behind the near plane; not the far plane).
            std::vector<HostPoly> scratch;
            g_out = &scratch;
            c.no_cull = false, c.keep_far = true, c.index_out = &culled_idx;
            emit(c, p.block_model, false);
            g_out = keep;
        }
        if (std::find(culled_idx.begin(), culled_idx.end(), p.block_index) == culled_idx.end())
            ++(p.near_group ? g_hcheck.culled_near : g_hcheck.culled_screen);
        if (p.near_group) continue;  // (its pieces' vertices are the cut's, not the model's)
        ++g_hcheck.polygons;
        const auto& idx = it->second.second;
        const auto at = std::find(idx.begin(), idx.end(), p.block_index);
        if (at == idx.end()) {
            ++g_hcheck.missing;
            continue;
        }
        const HostPoly& h = it->second.first[std::size_t(at - idx.begin())];
        bool corners = true;
        for (int k = 0; k < 4; ++k)
            for (int i = 0; i < 3; ++i)
                corners = corners && std::abs(h.corner[k][i] - p.view[p.corner[k]][i] / 65536.0f) <= 1.0f / 256.0f;
        const auto w = [&p](int off) { return std::uint16_t(p.setup[std::size_t(off)] << 8 | p.setup[std::size_t(off + 1)]); };
        // (a polygon command's source and size words are stale in the game's: not drawn from)
        const bool sprite_words = (h.ctrl & 0xf) != 2 || (h.srca == w(8) && h.size == w(10));
        const bool words = h.ctrl == w(0) && h.pmod == w(4) && h.colr == w(6) && sprite_words;
        g_hcheck.corners_equal += corners;
        g_hcheck.words_equal += words;
        if (!words && std::getenv("STRATOS_HOST_DEBUG") && g_hcheck.polygons - g_hcheck.words_equal < 12)
            std::fprintf(stderr, "host check: model %08x #%d attr %04x: host %04x %04x %04x %04x %04x game %04x %04x %04x %04x %04x\n",
                         p.block_model, p.block_index, p.attr, h.ctrl, h.pmod, h.colr, h.srca, h.size, w(0), w(4), w(6),
                         w(8), w(10));
    }
}

// (run's check) The animated objects the game drew at their clock's frame, made again by the host: the same polygons
// in the same order, corners and words equal.
void check_anim(const Frame& frame) {
    std::unordered_map<std::uint32_t, std::vector<const Polygon*>> game;
    for (const Polygon& p : frame.polygons)
        if (p.anim_tag && !p.side) game[p.anim_tag].push_back(&p);
    for (const auto& [tag, host] : g_anim_check) {
        ++g_hcheck.anim_objects;
        const auto it = game.find(tag);
        const std::size_t n = it == game.end() ? 0 : it->second.size();
        if (n != host.size()) {
            if (std::getenv("STRATOS_HOST_DEBUG") && g_hcheck.anim_objects - g_hcheck.anim_same_count < 12)
                std::fprintf(stderr, "anim check: tag %u: game %zu polygons, host %zu\n", tag, n, host.size());
            continue;
        }
        ++g_hcheck.anim_same_count;
        for (std::size_t i = 0; i < n; ++i) {
            const Polygon& p = *it->second[i];
            const HostPoly& h = host[i];
            ++g_hcheck.anim_polygons;
            bool corners = p.has_view;
            for (int k = 0; k < 4 && corners; ++k)
                for (int c = 0; c < 3; ++c)
                    corners = corners && std::abs(h.corner[k][c] - p.view[p.corner[k]][c] / 65536.0f) <= 1.0f / 256.0f;
            const auto w = [&p](int off) { return std::uint16_t(p.setup[std::size_t(off)] << 8 | p.setup[std::size_t(off + 1)]); };
            const bool sprite_words = (h.ctrl & 0xf) != 2 || (h.srca == w(8) && h.size == w(10));
            const bool gouraud = !h.has_gouraud || (p.has_gouraud && std::memcmp(h.gouraud, p.gouraud, sizeof h.gouraud) == 0);
            const bool words = h.ctrl == w(0) && h.pmod == w(4) && h.colr == w(6) && sprite_words && gouraud;
            g_hcheck.anim_corners_equal += corners;
            g_hcheck.anim_words_equal += words;
        }
    }
}

}  // namespace

void set_host_draw(bool modern, bool full, double aspect) {
    g_modern = modern;
    g_full = modern && full;
    g_aspect = aspect > 0 ? aspect : 4.0 / 3.0;
}
void set_reach(int slots) {
    g_reach = std::max(0, slots);
    if (const char* e = std::getenv("STRATOS_REACH"); e && g_reach > 0) g_reach = std::max(1, std::atoi(e));  // (developer)
}
bool full_distance() { return g_full && capturing(); }
void set_float_geometry(bool on) { g_float_geo = on; }
bool float_geometry() { return g_float_geo && g_full && capturing(); }
const HostStats& host_stats() { return g_stats; }

std::vector<std::pair<std::uint32_t, std::uint64_t>> keep_models_top(int n) {
    std::vector<std::pair<std::uint32_t, std::uint64_t>> v(g_keep_models.begin(), g_keep_models.end());
    std::sort(v.begin(), v.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
    if (int(v.size()) > n) v.resize(std::size_t(n));
    return v;
}

// D0005 step 1 (AJ): debug counts only. The game's back-face test is repeated in float on the captured camera-space
// vertices (the same projection as check_view, unrounded), and the near-plane drop is classed by how many vertices are
// behind the near plane. Neither writes game memory or changes what the game draws.
// The counts run only with STRATOS_STEP1 set (a developer's check): play pays nothing for them.
bool step1_on() {
    static const bool on = std::getenv("STRATOS_STEP1") != nullptr;
    return on;
}

// The class of the polygon being counted: the capture's (0 course, 1 sprite card, 2 2D) and 3 for a 3D polygon the
// course view does not draw (objects, cars).
int step1_class() {
    const int c = current_class();
    return c == 0 && !g_cur.valid ? 3 : c;
}

void backface_test(Ptr<uint> r, bool culled) {
    if (!step1_on() || !capturing()) return;
    const int cls = step1_class();
    float v[3][3] = {};
    for (int i = 0; i < 3; ++i) {
        const std::uint32_t at = r[10 + i];
        if (!shadow_view(at, v[i])) return;
    }
    const std::uint32_t p = r[14];
    const double focal = G<short>(p + 140).get();
    if (v[0][2] <= 0 || v[1][2] <= 0 || v[2][2] <= 0) {
        ++g_stats.bf_behind[cls];
        return;
    }
    double x[3], y[3];
    for (int i = 0; i < 3; ++i) {
        x[i] = focal * double(v[i][0]) / double(v[i][2]);
        y[i] = -focal * double(v[i][1]) / double(v[i][2]);
    }
    const double cross = (x[1] - x[0]) * (y[2] - y[1]) + (y[0] - y[1]) * (x[2] - x[1]);
    const std::uint16_t test = G<ushort>(0x06018daa).get();
    const bool float_culled = test == 0x4011 ? cross >= 0 : cross > 0;
    ++g_stats.bf_tests[cls];
    if (culled) ++g_stats.bf_game_culled[cls];
    if (culled && !float_culled) {  // the game culls, float keeps
        ++g_stats.bf_float_keeps[cls];
        if (cls != 1 && cls != 2) {
            // The area at the 4K output: |cross| / 2 dot-squares, each (2160 / 224)^2 pixels (approximate).
            const double px = std::fabs(cross) * 0.5 * (2160.0 / 224.0) * (2160.0 / 224.0);
            const int bin = px < 1 ? 0 : px < 10 ? 1 : px < 100 ? 2 : 3;
            ++g_stats.bf_keep_area[cls == 0 ? 0 : 1][bin];
            if (cls == 3) ++g_keep_models[current_model_addr()];
        }
    }
    if (float_culled) ++g_stats.bf_float_culls[cls];             // every float cull
    // The game's own 16-bit cross product: zero means the game culls a flat polygon (edge-on or sub-dot).
    const int gx0 = G<short>(r[10].get()).get(), gy0 = G<short>(r[10].get() + 2).get();
    const int gx1 = G<short>(r[11].get()).get(), gy1 = G<short>(r[11].get() + 2).get();
    const int gx2 = G<short>(r[12].get()).get(), gy2 = G<short>(r[12].get() + 2).get();
    const int gcross = (gx1 - gx0) * (gy2 - gy1) + (gy0 - gy1) * (gx2 - gx1);
    if (culled && gcross == 0) ++g_stats.bf_game_flat[cls];
}

void near_plane_drop(Ptr<uint> r) {
    if (!step1_on() || !capturing()) return;
    const int cls = step1_class();
    const std::uint32_t p = r[14];
    const std::int32_t near_plane = G<int>(p).get();
    const int n = (G<ushort>(p + 128).get() & 1) ? 3 : 4;  // a triangle's third vertex is its fourth
    int behind = 0;
    for (int i = 0; i < n; ++i) {
        float v[3] = {};
        if (!shadow_view(r[10 + i], v)) continue;
        if (v[2] < float(near_plane)) ++behind;
    }
    if (behind == n) ++g_stats.np_drop_all[cls];
    else if (behind > 0) ++g_stats.np_drop_partial[cls];
}
const HostCheck& host_check() { return g_hcheck; }
void set_host_check(bool on) { g_check = on; }

void course_view(std::uint32_t m, std::uint32_t list, std::int32_t near_plane) {
    if (!g_modern || !capturing()) return;
    bind();
    const int vi = list == 0x060aa198u ? 1 : 0;
    View& vw = g_view[vi];
    vw.valid = true;
    vw.m_addr = m;
    vw.m = read_mat(m);
    vw.block = hw::on_slave() ? kSlave : kMaster;
    vw.near_plane = near_plane;
    vw.far_plane = s32(vw.block + 4);
    vw.focal = s16(vw.block + 140);
    vw.hx = s16(vw.block + 24), vw.hy = s16(vw.block + 26);
    vw.cpu = vw.block == kSlave ? 1 : 0;
    vw.chain = std::uint8_t(u32(vw.block + 36) & 0xff);
}

// (D0005 step 2, a debug print) The race car's part models by role, each printed once with STRATOS_CARS set.
void car_desc(std::uint32_t desc, std::uint32_t object) {
    static const bool on = std::getenv("STRATOS_CARS") != nullptr;
    static std::unordered_set<std::uint32_t> seen;
    if (!capturing()) return;
    bind();
    const auto note = [&](const char* role, std::uint32_t model) {
        if (!model) return;
        g_car_models.insert(model);
        if (std::strcmp(role, "shadow") != 0) g_car_solid.insert(model);
        if (std::strcmp(role, "wheel") == 0) g_car_wheel.insert(model);
        if (on && seen.insert(model).second) std::fprintf(stderr, "car: object %08x %s model %08x\n", object, role, model);
    };
    note("body", u32(desc + 12));
    note("extra", u32(desc + 16));
    note("shadow", u32(desc + 4));
    for (std::uint32_t i = 0; i < 4; ++i) note("wheel", u32(u32(desc + 8) + 4 * i));
}

// (D0005 step 3, a debug measurement, STRATOS_PEN) How far the car corners sit behind the course surface in front of
// them. For each corner of a car polygon: the nearest non-car polygon whose screen triangle holds its screen point and
// lies in front of it; the corner's depth less that polygon's plane depth at the same point, in units (camera space).
// Cumulative over the measured frames, printed each time.
void measure_penetration(const std::vector<HostPoly>& host) {
    static const bool on = std::getenv("STRATOS_PEN") != nullptr;
    static std::uint64_t corners = 0, hidden = 0, bins[6] = {};
    static double worst = 0;
    if (!on) return;
    struct Occluder {
        double c[3][3], n[3], d, f;
    };
    std::vector<Occluder> occ;
    for (const HostPoly& h : host) {
        if (g_car_models.count(h.model) || h.billboard || h.focal == 0) continue;
        Occluder o{};
        o.f = h.focal;
        for (int i = 0; i < 3; ++i)
            for (int k = 0; k < 3; ++k) o.c[i][k] = h.corner[i][k];
        const double u[3] = {o.c[1][0] - o.c[0][0], o.c[1][1] - o.c[0][1], o.c[1][2] - o.c[0][2]};
        const double v[3] = {o.c[2][0] - o.c[0][0], o.c[2][1] - o.c[0][1], o.c[2][2] - o.c[0][2]};
        o.n[0] = u[1] * v[2] - u[2] * v[1];
        o.n[1] = u[2] * v[0] - u[0] * v[2];
        o.n[2] = u[0] * v[1] - u[1] * v[0];
        o.d = o.n[0] * o.c[0][0] + o.n[1] * o.c[0][1] + o.n[2] * o.c[0][2];
        if (std::abs(o.n[0]) + std::abs(o.n[1]) + std::abs(o.n[2]) < 1e-12) continue;
        bool front = true;
        for (int i = 0; i < 3; ++i) front = front && o.c[i][2] > 0;
        if (!front) continue;
        occ.push_back(o);
    }
    // The screen point of camera point (x, y, z) and a camera-space ray through a screen point.
    const auto screen = [](double f, double x, double y, double z, double& sx, double& sy) {
        sx = f * x / z, sy = -f * y / z;
    };
    for (const HostPoly& h : host) {
        if (!g_car_models.count(h.model)) continue;
        for (int i = 0; i < 4; ++i) {
            const double x = h.corner[i][0], y = h.corner[i][1], z = h.corner[i][2];
            if (!(z > 0) || h.focal == 0) continue;
            ++corners;
            double sx, sy;
            screen(h.focal, x, y, z, sx, sy);
            const double dir[3] = {sx / h.focal, -sy / h.focal, 1.0};
            double best = 1e30;
            for (const Occluder& o : occ) {
                // Its plane at the ray: t = d / (n . dir); the point is inside its screen triangle.
                const double nd = o.n[0] * dir[0] + o.n[1] * dir[1] + o.n[2] * dir[2];
                if (std::abs(nd) < 1e-12) continue;
                const double t = o.d / nd;
                if (!(t > 0) || t >= z) continue;  // not in front of the corner
                if (t >= best) continue;
                double ax, ay, bx, by, cx, cy;
                screen(o.f, o.c[0][0], o.c[0][1], o.c[0][2], ax, ay);
                screen(o.f, o.c[1][0], o.c[1][1], o.c[1][2], bx, by);
                screen(o.f, o.c[2][0], o.c[2][1], o.c[2][2], cx, cy);
                const double d1 = (sx - bx) * (ay - by) - (ax - bx) * (sy - by);
                const double d2 = (sx - cx) * (by - cy) - (bx - cx) * (sy - cy);
                const double d3 = (sx - ax) * (cy - ay) - (cx - ax) * (sy - ay);
                const bool neg = d1 < 0 || d2 < 0 || d3 < 0, pos = d1 > 0 || d2 > 0 || d3 > 0;
                if (neg && pos) continue;
                best = t;
            }
            if (best >= 1e30) continue;
            const double pen = z - best;
            ++hidden;
            worst = std::max(worst, pen);
            const int bin = pen < 0.25 ? 0 : pen < 0.5 ? 1 : pen < 1 ? 2 : pen < 2 ? 3 : pen < 4 ? 4 : 5;
            ++bins[bin];
        }
    }
    std::fprintf(stderr,
                 "penetration (units, cumulative): car corners %llu, behind the course %llu; <0.25 %llu, <0.5 %llu, <1 "
                 "%llu, <2 %llu, <4 %llu, >=4 %llu; worst %.3f\n",
                 static_cast<unsigned long long>(corners), static_cast<unsigned long long>(hidden),
                 static_cast<unsigned long long>(bins[0]), static_cast<unsigned long long>(bins[1]),
                 static_cast<unsigned long long>(bins[2]), static_cast<unsigned long long>(bins[3]),
                 static_cast<unsigned long long>(bins[4]), static_cast<unsigned long long>(bins[5]), worst);
}

// (D0005 step 2, debug check, STRATOS_OBJ_CHECK) Each captured polygon of a model entry the host made must have a host
// polygon of the same model with the same corners in the same order (A..D, within 1/256 unit). Counts the captured
// polygons without one: no host polygon of that model, or none with equal corners (the first ones printed).
void check_objects(const Frame& frame) {
    static const bool on = std::getenv("STRATOS_OBJ_CHECK") != nullptr;
    static std::uint64_t captured = 0, matched = 0, no_model = 0, differ = 0, printed = 0;
    static std::uint64_t differ_cull = 0, differ_front = 0, differ_nocull = 0;  // (of `differ`: float culls it, behind, no cull bit)
    static std::uint64_t cull_game_cross[5] = {};  // (of `differ_cull`: the game's |cross| 0, 1, 2, 3, >= 4 dot-squares)
    static double float_cross_max = 0;            // (and the largest float cross among them)
    static std::uint64_t cull_dot_safe = 0;       // (and those past the rounding bound: true disagreements)
    if (!on) return;
    const std::unordered_set<std::uint32_t> handled(frame.handled.begin(), frame.handled.end());
    std::unordered_map<std::uint32_t, std::vector<const HostPoly*>> by_model;
    for (const HostPoly& h : frame.host)
        if (h.model && !h.offset) by_model[h.model].push_back(&h);
    for (const wide::Polygon& p : frame.polygons) {
        if (p.offset_model || !p.has_view || p.billboard || p.replaced || p.near_group) continue;
        if (!handled.count(p.model)) continue;
        ++captured;
        float cap[4][3];
        for (int k = 0; k < 4; ++k)
            for (int c = 0; c < 3; ++c) cap[k][c] = p.view[p.corner[k]][c] / 65536.0f;
        const auto it = by_model.find(p.model_addr);
        if (it == by_model.end()) {
            ++no_model;
            continue;
        }
        bool equal = false;
        for (const HostPoly* h : it->second) {
            bool eq = true;
            for (int k = 0; k < 4 && eq; ++k)
                for (int c = 0; c < 3 && eq; ++c) eq = std::fabs(h->corner[k][c] - cap[k][c]) < 1.0f / 256.0f;
            if (eq) {
                equal = true;
                break;
            }
        }
        if (equal) {
            ++matched;
            continue;
        }
        ++differ;
        // Would the float facing test cull it (on the captured corners A..C, the same sign)? (attr bit 4 only.)
        if (p.attr & 0x10) {
            const double focal = p.focal;
            double x[3], y[3];
            bool front = true;
            for (int k = 0; k < 3; ++k) {
                front = front && cap[k][2] > 0;
                x[k] = focal * cap[k][0] / cap[k][2];
                y[k] = -focal * cap[k][1] / cap[k][2];
            }
            const std::uint16_t test = G<ushort>(0x06018daa).get();
            const double cross = (x[1] - x[0]) * (y[2] - y[1]) + (y[0] - y[1]) * (x[2] - x[1]);
            const bool culled = test == 0x4015 ? cross > 0 : cross >= 0;
            if (front && culled) {
                ++differ_cull;
                // The game's own cross product from its screen points (r10..r12 = the polygon's vertices 0..2).
                const auto gx = [&](int i) { return int(std::int16_t(p.vpts[i] >> 16)); };
                const auto gy = [&](int i) { return int(std::int16_t(p.vpts[i] & 0xffff)); };
                const int gcross = (gx(1) - gx(0)) * (gy(2) - gy(1)) + (gy(0) - gy(1)) * (gx(2) - gx(1));
                ++cull_game_cross[std::min(std::abs(gcross), 4)];
                float_cross_max = std::max(float_cross_max, cross);
                // Whole-dot-safe? The game rounds each screen point to a dot (each coordinate within 1/2): the cross
                // product (twice the area) then moves by at most sqrt(1/2) times the perimeter, plus 1 (second order).
                // A float cull past that bound would be a true disagreement, not the rounding of an edge-on sliver.
                const double e01 = std::hypot(x[1] - x[0], y[1] - y[0]), e12 = std::hypot(x[2] - x[1], y[2] - y[1]),
                             e20 = std::hypot(x[0] - x[2], y[0] - y[2]);
                if (std::fabs(cross) > 0.7072 * (e01 + e12 + e20) + 1.0) {
                    ++cull_dot_safe;
                    std::fprintf(stderr, "object check: a whole-dot-safe float cull the game keeps: model %08x cross %.3f\n",
                                 p.model_addr, cross);
                }
                if (differ_cull <= 4 || (std::abs(gcross) >= 4 && cull_game_cross[4] <= 8)) {
                    std::fprintf(stderr,
                                 "float cull (game keeps): model %08x attr %04x test %04x focal %.0f cross_f %.3f game "
                                 "cross %d; screen game (%d,%d) (%d,%d) (%d,%d), float (%.2f,%.2f) (%.2f,%.2f) (%.2f,%.2f)\n",
                                 p.model_addr, unsigned(p.attr), unsigned(test), focal, cross, gcross, gx(0), gy(0), gx(1),
                                 gy(1), gx(2), gy(2), x[0], y[0], x[1], y[1], x[2], y[2]);
                }
            } else if (!front) {
                ++differ_front;
            }
        } else {
            ++differ_nocull;
        }
        if (printed < 6) {
            ++printed;
            const HostPoly* h = it->second.front();
            std::fprintf(stderr,
                         "object check: model %08x captured poly (clipped %d, tri %d, attr %04x, pattern %d%d%d%d) A "
                         "%.3f %.3f %.3f, host A %.3f %.3f %.3f; C %.3f %.3f %.3f, host C %.3f %.3f %.3f\n",
                         p.model_addr, p.clipped, p.triangle, unsigned(p.attr), p.corner[0], p.corner[1], p.corner[2],
                         p.corner[3], cap[0][0], cap[0][1], cap[0][2], h->corner[0][0], h->corner[0][1], h->corner[0][2],
                         cap[2][0], cap[2][1], cap[2][2], h->corner[2][0], h->corner[2][1], h->corner[2][2]);
        }
    }
    if (g_stats.frames % 100 == 0)
        std::fprintf(stderr, "object check (cumulative): captured %llu, matched %llu, no host polygon of its model %llu, "
                             "not matched %llu (float culls %llu, behind %llu, no cull bit %llu)\n",
                     static_cast<unsigned long long>(captured), static_cast<unsigned long long>(matched),
                     static_cast<unsigned long long>(no_model), static_cast<unsigned long long>(differ),
                     static_cast<unsigned long long>(differ_cull), static_cast<unsigned long long>(differ_front),
                     static_cast<unsigned long long>(differ_nocull));
    if (g_stats.frames % 100 == 0)
        std::fprintf(stderr, "object check: float culls by the game's |cross| 0: %llu, 1: %llu, 2: %llu, 3: %llu, >=4: %llu; "
                             "largest float cross %.3f; past the dot rounding bound %llu\n",
                     static_cast<unsigned long long>(cull_game_cross[0]), static_cast<unsigned long long>(cull_game_cross[1]),
                     static_cast<unsigned long long>(cull_game_cross[2]), static_cast<unsigned long long>(cull_game_cross[3]),
                     static_cast<unsigned long long>(cull_game_cross[4]), float_cross_max,
                     static_cast<unsigned long long>(cull_dot_safe));
}

// (D0005 step 2) A model entry (0x06018908 plain, 0x06018a10 clip; not the offset entries) has its projection block
// `p` (the matrix converted by the loader at p+0x200) and is about to draw `model`. With float geometry the host makes
// the model's polygons from its data here, every polygon, and the game's own polygons of this entry are not drawn
// (widescreen.cpp, by `handled`). Not the course (emit_course makes it), not an animation the host replaces
// (g_replacing), not a loader other than the two the port knows.
void object_entry(std::uint32_t p, std::uint32_t model) {
    if (!float_geometry() || g_replacing) return;
    const std::uint32_t loader = u32(p + 148);
    if (loader != 0x06018ab8u && loader != 0x06018ae8u) return;
    const std::uint32_t matrix = u32(p + 44);
    for (int i = 0; i < 2; ++i)
        if (g_view[i].valid && g_view[i].m_addr == matrix) return;  // a course block
    bind();
    const std::uint32_t block = hw::on_slave() ? kSlave : kMaster;
    Ctx c;
    c.m = read_mat(matrix);  // the raw matrix the loader converted (light_level reads it as it is)
    c.shift = loader == 0x06018ae8u ? 11 : 6;
    c.path = Path::clip;
    c.block = block;
    c.near_plane = s32(p), c.far_plane = s32(p + 4);
    c.focal = s16(p + 140);
    c.cpu = block == kSlave ? 1 : 0;
    c.chain = std::uint8_t(u32(block + 36) & 0xff);
    c.keep_far = true;
    c.float_geo = true;
    c.scenery = true;
    c.round = true;  // (a race car's wheel among them: round_wheel)
    std::vector<HostPoly>* keep = g_out;
    g_out = &g_building;
    const std::size_t before = g_out->size();
    emit(c, model, false);
    g_stats.object_polys += g_out->size() - before;
    const std::uint32_t index = current_model_index();
    for (std::size_t i = before; i < g_out->size(); ++i) (*g_out)[i].entry = index;
    g_out = keep;
    if (index) g_handled.push_back(index);
}

// (worker BG, D0005 "Polygon fighting on close cars") An offset entry (0x06018960 / 0x060189b8: car select's turning
// cars, the result screens' car) draws `model` at a screen offset (0x06019590). The game's own polygons of it are
// culled by its whole-dot facing test, so at each silhouette a polygon a dot's rounding turned away is missing and
// the black inside shows through, a different one each field as the car turns. With float geometry the host makes the
// model's polygons here as object_entry does (the facing test in float); app::menu_models draws them in place of the
// entry's captured polygons, at the centre those give. Read-only.
void offset_entry(std::uint32_t p, std::uint32_t model) {
    if (!float_geometry() || g_replacing) return;
    const std::uint32_t loader = u32(p + 148);
    if (loader != 0x06018ab8u && loader != 0x06018ae8u) return;
    bind();
    const std::uint32_t block = hw::on_slave() ? kSlave : kMaster;
    Ctx c;
    c.m = read_mat(u32(p + 44));
    c.shift = loader == 0x06018ae8u ? 11 : 6;
    c.path = Path::clip;
    c.block = block;
    c.near_plane = s32(p), c.far_plane = s32(p + 4);
    c.focal = s16(p + 140);
    c.cpu = block == kSlave ? 1 : 0;
    c.chain = std::uint8_t(u32(block + 36) & 0xff);
    c.keep_far = true;
    c.float_geo = true;
    std::vector<HostPoly>* keep = g_out;
    g_out = &g_building;
    const std::size_t before = g_out->size();
    emit(c, model, false);
    const std::uint32_t index = current_model_index();
    for (std::size_t i = before; i < g_out->size(); ++i) (*g_out)[i].entry = index, (*g_out)[i].offset = true;
    g_out = keep;
}

void model_polygon(std::uint32_t m, std::uint32_t model, std::int32_t index) {
    if (!g_modern || index < 0) {
        g_cur.valid = false;
        return;
    }
    int vi = -1;
    for (int i = 0; i < 2; ++i)
        if (g_view[i].valid && g_view[i].m_addr == m) vi = i;
    if (vi < 0) {
        g_cur.valid = false;
        return;
    }
    g_cur = {true, std::uint8_t(vi), model, index};
}

namespace {

// The matrix at a handler's test, with a bobbing object's lift moved from the node's phase to the clock's.
Mat test_matrix(std::uint32_t local, std::uint32_t object, std::uint32_t handler, const Clock* ck) {
    Mat t = read_mat(local);
    if (ck && handler == 0x0601cccc && ck->phase != u32(object + 44)) {
        const std::int32_t d = std::int32_t(std::uint32_t(bob_lift(ck->phase)) - std::uint32_t(bob_lift(u32(object + 44))));
        for (int row = 0; row < 3; ++row) t.m[row * 4 + 3] = add(t.m[row * 4 + 3], sh2::mid(std::int64_t(t.m[row * 4 + 1]) * d));
    }
    return t;
}

// The clock of an object a hook sees (none in the side run: worker Z's run of the game's code on a copy).
Clock* hook_clock(std::uint32_t object, std::uint32_t handler) {
    if (g_side_run) {
        auto it = g_clocks.find(object);
        return it != g_clocks.end() ? &it->second : nullptr;
    }
    return clock_for(object, handler);
}

}  // namespace

void culled(std::uint32_t local, std::uint32_t object, std::uint32_t handler, std::int32_t radius) {
    if (!g_modern || !capturing()) return;
    const auto t0 = std::chrono::steady_clock::now();
    bind();
    Clock* ck = hook_clock(object, handler);
    // (the flags and the bobbing objects step whether drawn or not: the game's step when the clock is the node's)
    if (ck && !g_side_run) processed(*ck, object, handler, ck->kind == Anim::flag || ck->kind == Anim::bob);
    const Mat t = test_matrix(local, object, handler, ck);
    bool past = false;
    if (wide_test(t, radius, past)) {
        g_out = &g_building;
        const std::size_t before = g_out->size();
        after_test(handler, t, object, object_ctx(hw::on_slave() ? kSlave : kMaster), ck);
        if (ck && !g_side_run && g_out->size() > before) {
            ck->drawn = g_stats.frames;
            if (anim_debug())
                std::fprintf(stderr, "anim: field %llu node %08x handler %08x host-drawn %s, frame %d/%d/%d locked %d "
                             "at x/z %.2f y/z %.2f z %.1f\n",
                             static_cast<unsigned long long>(sat::machine().field), object, handler,
                             past ? "past the depth limit" : "at the side", ck->f, ck->f2, ck->frame48, ck->locked,
                             double(t.m[3]) / double(t.m[11]), double(t.m[7]) / double(t.m[11]), t.m[11] / 65536.0);
        }
        ++(past ? g_stats.culled_depth : g_stats.culled_x);
        g_stats.object_polys += g_out->size() - before;
    }
    g_hook_ms += ms_since(t0);
}

void anim_begin(std::uint32_t local, std::uint32_t object, std::uint32_t handler) {
    g_replacing = false;
    g_anim_tag = 0;
    if (!g_modern || !capturing() || g_side_run) return;
    const auto t0 = std::chrono::steady_clock::now();
    bind();
    Clock* ck = clock_for(object, handler);
    if (!ck) return;
    processed(*ck, object, handler, true);
    ck->drawn = g_stats.frames;
    std::vector<HostPoly>* keep = g_out;
    // (run's check) The game's draw made again by the host at the node's frame, compared at the seal: the host's
    // drawing of these objects is the game's.
    if (g_check) {
        g_anim_tag = g_next_tag++;
        g_out = &g_anim_check[g_anim_tag];
        after_test(handler, read_mat(local), object, object_ctx(hw::on_slave() ? kSlave : kMaster), nullptr);
    }
    if (!ck->locked) {
        g_replacing = true;
        g_out = &g_building;
        const std::size_t before = g_out->size();
        after_test(handler, test_matrix(local, object, handler, ck), object,
                   object_ctx(hw::on_slave() ? kSlave : kMaster), ck);
        ++g_stats.substituted;
        g_stats.substituted_polys += g_out->size() - before;
        if (anim_debug())
            std::fprintf(stderr, "anim: field %llu node %08x handler %08x substituted, host frame %d/%d/%d, game %d/%d/%d "
                         "at x/z %.2f\n",
                         static_cast<unsigned long long>(sat::machine().field), object, handler, ck->f, ck->f2,
                         ck->frame48, s8(object + 14), s8(object + 16), s16(object + 48),
                         double(s32(local + 12)) / double(s32(local + 44)));
    } else if (anim_debug()) {
        std::fprintf(stderr, "anim: field %llu node %08x handler %08x game-drawn, frame %d/%d/%d\n",
                     static_cast<unsigned long long>(sat::machine().field), object, handler, ck->f, ck->f2, ck->frame48);
    }
    g_out = keep;
    g_hook_ms += ms_since(t0);
}

void anim_end() {
    g_replacing = false;
    g_anim_tag = 0;
}

// ---- Race cars the game culled at its 4:3 sphere test (worker BF) ---------------------------------------------------
// 0x060101e8 tests a sphere of 3.0 at the car's position (0x0601d8d4: the 4:3 half extents, by half the radius), and
// near detail tests each wheel (0.25) and the shadow (3.0) the same way: a car or a part past the old 4:3 edge was not
// drawn in the widened picture's strips, then popped in at the line. The host draws it from the car object and the
// part models, read-only, by the steps the game takes after the test (the same detail, wheels, steering and spin,
// shadow), on the same path the game's own draw takes: float geometry as object_entry makes the game-drawn parts, else
// the plain path (0x06018908) with its whole-dot facing test. The dust (0x0601d0e6) is game state and is not thrown.
namespace {

std::int32_t car_angle(std::int32_t radians) { return sh2::mul_high(radians, 0x28be60dc); }

// 0x06010630: the car's part set from `table` for the draw kind `kind` (+900).
std::uint32_t car_part_set(std::uint32_t object, std::uint32_t table, std::int32_t kind) {
    if (kind == 2) table += 4;
    else if (((std::int32_t(s16(object + 180)) - 0x1111) & 0x8888) != 0) table += 4;
    return u32(table + std::uint32_t(u8(object + 92)) * 16);
}

bool car_debug() {
    static const bool on = std::getenv("STRATOS_CAR_EDGE") != nullptr;
    return on;
}

// The context the car's draw routine (+896) would project with: 0x060186fc posts each part to the slave when its
// mailbox (0x002A4000) is clear (the slave's block and chain), else, as 0x06018908, this CPU's block. The same block
// keeps the host's parts in the chain the game's own parts are in, so the order against the road and the dust does not
// change at the 4:3 line.
Ctx car_ctx(std::uint32_t fn) {
    const bool slave = hw::on_slave() || (fn == 0x060186fcu && u32(0x002a4000) == 0);
    Ctx c = object_ctx(slave ? kSlave : kMaster);
    c.shift = 6;  // (the default loader 0x06018AB8)
    if (float_geometry()) {
        c.path = Path::clip, c.float_geo = true, c.keep_far = true, c.scenery = true;
    } else {
        c.path = Path::plain;
    }
    return c;
}

void car_model(const Ctx& base, const Mat& m, std::uint32_t model) {
    if (!model) return;
    Ctx c = base;
    c.m = m;
    c.round = true;
    g_car_models.insert(model);  // (the depth classes: a car part, not scenery)
    emit(c, model, false);
}

// 0x0601029e's wheel `i` after its test: steered (front two), spun.
void car_wheel(const Ctx& c, Mat w, std::uint32_t object, std::uint32_t desc, int i) {
    if (i <= 1) rot_y(w, car_angle(s32(object + 48)));
    rot_x(w, car_angle(-s32(object + 56)));
    const std::uint32_t model = u32(u32(desc + 8) + std::uint32_t(i) * 4);
    g_car_solid.insert(model);
    g_car_wheel.insert(model);
    car_model(c, w, model);
}

// 0x0601029e's shadow matrix: the view (the car's parent) at the car's position on the average ground height.
Mat car_shadow(const Mat& view, std::uint32_t object) {
    Mat s = view;
    const std::int32_t h0 = s32(object + 76), h1 = s32(object + 80), h2 = s32(object + 84), h3 = s32(object + 88);
    translate(s, s32(object + 24), add(add(add(h0, h1), add(h2, h3)) >> 2, -0x51e), s32(object + 32));
    rot_y(s, car_angle(s32(object + 16)));
    rot_x(s, car_angle(sh2::mul_high(0x3ced9168, add(h0, h1) - add(h2, h3))));
    rot_z(s, car_angle(sh2::mul_high(0x553f7cee, add(h0, h2) - add(h1, h3))));
    return s;
}

// wide_test for a car part, and for one level with or behind the eye (centre z <= 0, which wide_test rejects: no
// screen point) the sphere against the widened view's four side planes and the near plane: a rival alongside the
// camera keeps the nose still in the strip (else it pops out when its centre passes the eye). (Round 3: no sideways
// rule here any more, which also dropped a rival whose flank passes a few tenths beside the eye; the player's own car
// in the in-car view is left out by car_whole, its body holding the eye.)
bool car_sphere(const Mat& t, std::int32_t radius, bool& past) {
    past = false;
    if (t.m[11] > 0) return wide_test(t, radius, past);
    const double x = t.m[3] / 65536.0, y = t.m[7] / 65536.0, z = t.m[11] / 65536.0, r = radius / 65536.0;
    if (z + r <= std::max(s32(0x06018440) / 65536.0, 1.0 / 64.0)) return false;
    const double f = s16(0x060d148c);
    const std::uint32_t half = u32(0x060d1418);
    const double hw = std::int16_t(half >> 16) * std::max(1.0, g_aspect / (4.0 / 3.0)), hh = std::int16_t(half);
    const double nw = std::sqrt(f * f + hw * hw), nh = std::sqrt(f * f + hh * hh);
    return (f * x - hw * z) / nw <= r && (-f * x - hw * z) / nw <= r && (f * y - hh * z) / nh <= r &&
           (-f * y - hh * z) / nh <= r;
}

// The owner's rule (2026-12-07): cars at their best level of detail in the enhanced renderer. STRATOS_CAR_LOD=game
// keeps the game's own detail by depth (a debug switch, for comparisons).
bool car_best() {
    static const bool game = [] {
        const char* v = std::getenv("STRATOS_CAR_LOD");
        return v && std::strcmp(v, "game") == 0;
    }();
    return !game;
}

// The whole car at the matrix `t` (moved to its position, turned) by its depth's detail, as 0x060101e8 after its test;
// with `best` at near detail whatever its depth (and past the last distance).
void car_whole(const Ctx& c, const Mat& view, const Mat& t, std::uint32_t object, std::int32_t kind,
               bool every_part = false, bool best = false) {
    constexpr std::uint32_t kDistances = 0x060d01e0;
    const std::int32_t z = t.m[11];
    if (!best && z > s32(kDistances + 8)) return;
    const bool far = !best && z > s32(kDistances + 4), near = best || (!far && s32(kDistances) > z);
    const std::uint32_t desc = car_part_set(object, near ? 0x06010874u : 0x0601087cu, kind);
    if (!desc) return;
    const std::uint32_t body = u32(desc + 12);
    // (round 3) A car whose own body holds the eye well inside (0.4 units from every face) is the player's own in an
    // in-car view: not drawn (its inside). A rival the camera only grazes (the attract camera clips a passing car's
    // edge) is drawn as before.
    if (eye_in_model(t, c.shift, model_of(body, false), 0.4)) return;
    g_car_solid.insert(body);
    car_model(c, t, body);
    std::int32_t avg_lift = 0;
    if (far) avg_lift = add(add(s32(object + 60), s32(object + 64)), add(s32(object + 68), s32(object + 72))) >> 6;
    if (near) {  // 0x0601039c: the extra part
        const std::uint32_t extra = u32(desc + (u8(object + 93) != 0 ? 20u : 16u));
        if (extra) g_car_solid.insert(extra);
        car_model(c, t, extra);
    }
    for (int i = 0; i < 4; ++i) {
        const std::uint32_t at = u32(desc) + std::uint32_t(i) * 12;
        Mat w = t;
        const std::int32_t lift = far ? avg_lift : s32(object + 60 + std::uint32_t(i) * 4) >> 4;
        translate(w, s32(at), add(s32(at + 4), lift), s32(at + 8));
        const std::uint32_t model = u32(u32(desc + 8) + std::uint32_t(i) * 4);
        if (near) {
            bool past = false;
            if (every_part || car_sphere(w, 0x4000, past)) car_wheel(c, w, object, desc, i);
            continue;
        }
        if (!far && i <= 1) rot_y(w, car_angle(s32(object + 48)));
        g_car_solid.insert(model);
        g_car_wheel.insert(model);
        car_model(c, w, model);
    }
    if (near) {
        const Mat s = car_shadow(view, object);
        bool past = false;
        if (every_part || car_sphere(s, 0x30000, past)) car_model(c, s, u32(desc + 4));
    }
}

// (run's check, STRATOS_CAR_CHECK) Every car the game draws, made again by the host with every part (car_drawn), and
// compared at the seal with the game's captured polygons of the car models (check_cars).
std::vector<HostPoly> g_car_scratch;
bool car_check_on() {
    static const bool on = std::getenv("STRATOS_CAR_CHECK") != nullptr;
    return on;
}

}  // namespace

void car_culled(std::uint32_t local, std::uint32_t object, int part, std::uint32_t desc) {
    if (!g_modern || !capturing() || g_side_run) return;
    const auto t0 = std::chrono::steady_clock::now();
    bind();
    const std::uint32_t fn = u32(object + 896);
    if (fn != 0x060186fcu && fn != 0x06018908u) return;  // (0x06010654 counts the car only: not drawn)
    // Only the strips: a 4:3 picture keeps the game's own culling, and nothing past its depth limit is added.
    if (g_aspect <= 4.0 / 3.0 + 1e-6) return;
    Mat t = read_mat(local);
    const std::int32_t radius = part >= 0 && part < 4 ? 0x4000 : 0x30000;
    bool past = false;
    // (past the depth limit only with the full draw distance: a whole car at its best detail is drawn there too)
    if (!car_sphere(t, radius, past) || (past && !(part < 0 && car_best()))) {
        if (part < 0) ++g_stats.cars_off_wide;
        g_hook_ms += ms_since(t0);
        return;
    }
    const Ctx c = car_ctx(fn);
    g_out = &g_building;
    const std::size_t before = g_out->size();
    if (part < 0) {
        const Mat view = read_mat(local - 48);  // (the car's parent: the view matrix 0x060101e8 pushed)
        rot_y(t, car_angle(s32(object + 16)));
        rot_x(t, car_angle(s32(object + 12)));
        rot_z(t, car_angle(s32(object + 20)));
        car_whole(c, view, t, object, s32(object + 900), false, car_best());
        ++g_stats.cars_drawn;
    } else if (part < 4) {
        car_wheel(c, t, object, desc, part);
        ++g_stats.car_parts_drawn;
    } else {
        car_model(c, t, u32(desc + 4));
        ++g_stats.car_parts_drawn;
    }
    g_stats.car_polys += g_out->size() - before;
    if (car_debug())
        std::fprintf(stderr, "car edge: field %llu car %08x part %d x/z %.3f z %.2f polys %zu\n",
                     static_cast<unsigned long long>(sat::machine().field), object, part,
                     double(t.m[3]) / double(t.m[11]), t.m[11] / 65536.0, g_out->size() - before);
    g_hook_ms += ms_since(t0);
}

void car_drawn(std::uint32_t local, std::uint32_t object) {
    if (!car_check_on() || !g_modern || !capturing() || g_side_run) return;
    bind();
    const std::uint32_t fn = u32(object + 896);
    if (fn != 0x060186fcu && fn != 0x06018908u) return;
    std::vector<HostPoly>* keep = g_out;
    g_out = &g_car_scratch;
    car_whole(car_ctx(fn), read_mat(local - 48), read_mat(local), object, s32(object + 900), true);
    g_out = keep;
}

void car_lod(std::uint32_t local, std::uint32_t object) {
    g_replacing = false;
    if (!g_modern || !capturing() || g_side_run || !car_best()) return;
    bind();
    const std::uint32_t fn = u32(object + 896);
    if (fn != 0x060186fcu && fn != 0x06018908u) return;
    const Mat t = read_mat(local);
    constexpr std::uint32_t kDistances = 0x060d01e0;
    if (s32(kDistances) > t.m[11]) return;  // (the game draws it at near detail itself)
    const auto t0 = std::chrono::steady_clock::now();
    // Past the last distance the game draws nothing (0x060101e8 returns): the host's car is all there is.
    const bool past = t.m[11] > s32(kDistances + 8);
    g_out = &g_building;
    const std::size_t before = g_out->size();
    car_whole(car_ctx(fn), read_mat(local - 48), t, object, s32(object + 900), false, true);
    ++(past ? g_stats.cars_best_past : g_stats.cars_best);
    g_stats.car_best_polys += g_out->size() - before;
    // The game's middle or far draw that follows (its body and wheels) is captured as replaced: not drawn, no float
    // twin (object_entry). The dust (0x0601d0e6) after it is not part of it (car_lod_end first).
    g_replacing = !past;
    g_hook_ms += ms_since(t0);
}

void car_lod_end() { g_replacing = false; }

// The helicopter (0x0601dce8) after a failed test, as the game draws it after a passed one; plain draws (0x06018908)
// on this CPU's block. Its rotors turn by the event's +56 / +60 (the game's state: animated as the game's).
void chopper_culled(std::uint32_t local, std::uint32_t event, int part) {
    if (!g_modern || !capturing() || g_side_run) return;
    if (g_aspect <= 4.0 / 3.0 + 1e-6 && !g_full) return;  // (4:3: the game's own culling, save past the depth limit)
    const auto t0 = std::chrono::steady_clock::now();
    bind();
    Mat t = read_mat(local);
    bool past = false;
    if (!wide_test(t, 0x40000, past)) {
        g_hook_ms += ms_since(t0);
        return;
    }
    if (g_aspect <= 4.0 / 3.0 + 1e-6 && !past) {  // (at 4:3 only what the depth limit took)
        g_hook_ms += ms_since(t0);
        return;
    }
    const Ctx c = car_ctx(0x06018908u);
    g_out = &g_building;
    const std::size_t before = g_out->size();
    const auto model = [&](const Mat& m, std::uint32_t addr) {
        Ctx k = c;
        k.m = m;
        emit(k, addr, false);
    };
    if (part == 0) {  // the shadow on the ground: turned back by the heading, tilted by the ground, scaled by height
        rot_y(t, car_angle(-s32(event + 16)));
        rot_z(t, s32(event + 132));
        rot_x(t, s32(event + 136));
        const std::int32_t s = add(0xcccc, sh2::mul_high(s32(event + 128), 0x028f5c28));
        scale(t, s, 0x10000, s);
        model(t, 0x060fd208u);
        rot_y(t, car_angle(s32(event + 56)));
        model(t, 0x060fd150u);
    } else {  // the body, the rotor and the tail rotor
        rot_y(t, car_angle(s32(event + 16)));
        rot_z(t, car_angle(s32(event + 20)));
        rot_x(t, car_angle(s32(event + 12)));
        Mat b = t;
        translate_at(b, 0x0601dfacu);
        model(b, 0x060fccd4u);
        Mat r = t;
        rot_y(r, car_angle(s32(event + 56)));
        model(r, 0x060fd150u);
        translate_at(t, 0x0601dfb8u);
        rot_x(t, car_angle(s32(event + 60)));
        model(t, 0x060fd1acu);
    }
    ++g_stats.chopper_parts;
    g_stats.chopper_polys += g_out->size() - before;
    if (car_debug())
        std::fprintf(stderr, "chopper edge: field %llu part %d x/z %.3f z %.2f past %d polys %zu\n",
                     static_cast<unsigned long long>(sat::machine().field), part,
                     double(read_mat(local).m[3]) / double(read_mat(local).m[11]), read_mat(local).m[11] / 65536.0,
                     int(past), g_out->size() - before);
    g_hook_ms += ms_since(t0);
}

void car_unseen(std::uint32_t m, std::uint32_t object) {
    // Only with full draw distance: the course out of the game's list (under these cars) is drawn only then.
    if (!g_modern || !g_full || !capturing() || g_side_run) return;
    if (g_aspect <= 4.0 / 3.0 + 1e-6) return;  // (as car_culled: a 4:3 picture keeps the game's own culling)
    const auto t0 = std::chrono::steady_clock::now();
    bind();
    // 0x06006988 would draw it as kind 0 (0x060101e8): routine 0x060186fc, at its position, its sphere of 3.0.
    const Mat view = read_mat(m);
    Mat t = view;
    translate_at(t, object + 24);
    bool past = false;
    if (!car_sphere(t, 0x30000, past) || (past && !car_best())) {
        ++g_stats.cars_off_wide;
        g_hook_ms += ms_since(t0);
        return;
    }
    // Its course point is a block slot: a block the backdrop rule leaves out (it would float in the painted sky) takes
    // its cars with it; one fading out takes them at once (no half-faded car).
    // (The decision of the last sealed frame: this frame's is made at its seal, after the game's draw.)
    const int slot = int(u8(object + 240) & 0x7f);
    // The view: the one whose matrix the callback was given (2P draws each view's cars on its own matrix).
    int vi = 0;
    for (int i = 0; i < 2; ++i)
        if (g_view[i].valid && std::memcmp(g_view[i].m.m, view.m, sizeof view.m) == 0) vi = i;
    if (car_debug())
        std::fprintf(stderr, "car edge: out of sight car %08x view %d\n", object, vi);
    const FadeView& fade = g_fade[vi];
    if ((!fade_off() && fade.seen[std::size_t(slot)] == g_stats.frames && fade.share[std::size_t(slot)] > 0.0f) ||
        reach_share(vi, slot) > 0.0f) {  // (out of the reach, or fading at its edge)
        g_hook_ms += ms_since(t0);
        return;
    }
    rot_y(t, car_angle(s32(object + 16)));
    rot_x(t, car_angle(s32(object + 12)));
    rot_z(t, car_angle(s32(object + 20)));
    g_out = &g_building;
    const std::size_t before = g_out->size();
    car_whole(car_ctx(0x060186fcu), view, t, object, 0, false, car_best());
    ++g_stats.cars_unseen_drawn;
    g_stats.car_polys += g_out->size() - before;
    if (car_debug())
        std::fprintf(stderr, "car edge: field %llu car %08x out of sight x/z %.3f z %.2f polys %zu\n",
                     static_cast<unsigned long long>(sat::machine().field), object, double(t.m[3]) / double(t.m[11]),
                     t.m[11] / 65536.0, g_out->size() - before);
    g_hook_ms += ms_since(t0);
}

// Dust and puffs (0x0601d4fc, 0x0601e1bc) culled at the 4:3 sphere test: the card the game would draw (0x06019936),
// read from the pool entry or the puff, when on the widened screen.
void particle_culled(std::uint32_t local, std::uint32_t source, int kind) {
    if (!g_modern || !capturing() || g_side_run) return;
    if (g_aspect <= 4.0 / 3.0 + 1e-6) return;
    const auto t0 = std::chrono::steady_clock::now();
    bind();
    const Mat t = read_mat(local);
    bool past = false;
    if (!wide_test(t, 0x10000, past) || past) {
        g_hook_ms += ms_since(t0);
        return;
    }
    std::uint32_t sprite = 0x060f91d8u;
    std::int32_t size = 0;
    if (kind == 0) {
        sprite = u32(source + 36), size = s32(source + 28);
    } else {
        std::int32_t life = s32(source);
        if (!(life > 0)) life = std::int32_t(0u - std::uint32_t(life));
        size = add(0x20000, -life);
    }
    Ctx c = object_ctx(hw::on_slave() ? kSlave : kMaster);
    c.m = t;
    c.path = Path::sprite, c.size = size, c.scale_y = true, c.particle = true;
    g_out = &g_building;
    const std::size_t before = g_out->size();
    emit(c, sprite, true);
    g_stats.particles_drawn += g_out->size() > before ? 1 : 0;
    g_hook_ms += ms_since(t0);
}

namespace {
// (STRATOS_CAR_CHECK) The game's captured polygons of the car models against the host's copies of the same cars:
// the same model, corners within 1/256 unit and the same command words (gouraud included).
void check_cars(const Frame& frame) {
    if (!car_check_on()) return;
    static std::uint64_t captured = 0, matched = 0, corners_only = 0, printed = 0;
    for (const Polygon& p : frame.polygons) {
        if (p.offset_model || !p.has_view || p.billboard || !g_car_models.count(p.model_addr)) continue;
        if (!p.queued || p.near_group) continue;
        ++captured;
        const auto w = [&p](int off) { return std::uint16_t(p.setup[std::size_t(off)] << 8 | p.setup[std::size_t(off + 1)]); };
        bool corner_eq = false, word_eq = false;
        for (const HostPoly& h : g_car_scratch) {
            if (h.model != p.model_addr) continue;
            bool eq = true;
            for (int k = 0; k < 4 && eq; ++k)
                for (int cc = 0; cc < 3 && eq; ++cc)
                    eq = std::fabs(h.corner[k][cc] - p.view[p.corner[k]][cc] / 65536.0f) < 1.0f / 256.0f;
            if (!eq) continue;
            corner_eq = true;
            bool words = h.ctrl == w(0) && h.pmod == w(4) && h.colr == w(6);
            if ((h.ctrl & 0xf) == 2) words = words && h.srca == w(8) && h.size == w(10);
            if ((h.pmod & 7) == 4) {
                words = words && h.has_gouraud == p.has_gouraud;
                for (int i = 0; i < 4 && words && h.has_gouraud; ++i) words = h.gouraud[i] == p.gouraud[i];
            }
            if (words) {
                word_eq = true;
                break;
            }
        }
        if (word_eq) ++matched;
        else if (corner_eq) ++corners_only;
        if (!word_eq && printed < 8) {
            ++printed;
            std::fprintf(stderr, "car check: model %08x attr %04x ctrl %04x pmod %04x colr %04x: %s (scratch %zu)\n",
                         p.model_addr, unsigned(p.attr), unsigned(w(0)), unsigned(w(4)), unsigned(w(6)),
                         corner_eq ? "corners equal, words differ" : "no host polygon with its corners",
                         g_car_scratch.size());
            for (const HostPoly& h : g_car_scratch)
                if (h.model == p.model_addr) {
                    std::fprintf(stderr, "  host A %.3f %.3f %.3f, captured A %.3f %.3f %.3f\n", h.corner[0][0],
                                 h.corner[0][1], h.corner[0][2], p.view[p.corner[0]][0] / 65536.0f,
                                 p.view[p.corner[0]][1] / 65536.0f, p.view[p.corner[0]][2] / 65536.0f);
                    break;
                }
        }
    }
    if (g_stats.frames % 200 == 0)
        std::fprintf(stderr, "car check (cumulative): captured %llu, equal %llu, corners only %llu, missing %llu\n",
                     static_cast<unsigned long long>(captured), static_cast<unsigned long long>(matched),
                     static_cast<unsigned long long>(corners_only),
                     static_cast<unsigned long long>(captured - matched - corners_only));
}
}  // namespace

namespace far {

void reset() {
    g_building.clear();
    g_taken.clear();
    g_cur = {};
    g_view[0] = g_view[1] = {};
    g_sel_seen[0] = g_sel_seen[1] = {};
    g_fade[0] = g_fade[1] = {};
    g_model_slot.clear();
    g_models.clear();
    g_round.clear();
    g_slot_models.clear();
    g_signature.clear();
    g_seq = 0;
    g_hook_ms = 0;
    g_clocks.clear();
    g_anim_check.clear();
    g_replacing = false;
    g_anim_tag = 0;
}

bool solid_car_model(std::uint32_t model) { return g_car_solid.count(model) != 0; }
bool wheel_car_model(std::uint32_t model) { return g_car_wheel.count(model) != 0; }

void side(bool on) { g_side_run = on; }
bool replacing() { return g_replacing; }
std::uint32_t anim_tag() { return g_anim_tag; }

void taken(Polygon* p) {
    if (!g_cur.valid) return;
    auto& bits = g_taken[std::uint64_t(g_cur.view) << 32 | g_cur.model];
    if (bits.size() <= std::size_t(g_cur.index)) bits.resize(std::size_t(g_cur.index) + 1);
    bits[std::size_t(g_cur.index)] = 1;
    if (p) p->block_model = g_cur.model, p->block_index = g_cur.index, p->block_view = g_cur.view;
}

void seal(Frame& frame, bool two_views) {
    if (g_modern) {
        const auto t0 = std::chrono::steady_clock::now();
        bind();
        g_out = &g_building;
        g_frame = &frame;
        if (g_full && g_view[0].valid) {
            course_copy();
            // (debug) Texture residency: a hash of the VDP1 VRAM every course texture reads, every 300 frames.
            if (std::getenv("STRATOS_HOST_DEBUG") && g_stats.frames % 300 == 0) {
                const auto& vram = sat::machine().mem.vdp1_vram;
                std::uint64_t hash = 1469598103934665603ull, bytes = 0;
                for (const std::uint32_t model : g_slot_models) {
                    const HostModel& h = model_of(model, false);
                    for (const HPoly& p : h.polys) {
                        const std::uint32_t kind = 0x06018f4e + std::uint32_t(s16(0x06018f50 + ((p.attr >> 4) & 0x1e)));
                        if (kind != 0x06018fc8 && kind != 0x06018fe4 && kind != 0x06019004) continue;
                        const std::uint32_t t = h.tex + std::uint32_t(std::int32_t(std::int16_t(p.colour)));
                        const std::uint32_t srca = std::uint32_t(u16(t + 4)) * 8, size = u16(t + 6);
                        const std::uint32_t n = ((size >> 8) & 0x3f) * 8 * (size & 0xff);  // (4 bits a texel at least)
                        for (std::uint32_t i = 0; i < n / 2 && srca + i < vram.size(); ++i, ++bytes)
                            hash = (hash ^ vram[srca + i]) * 1099511628211ull;
                    }
                }
                std::fprintf(stderr, "host textures: frame %llu: %llu bytes, hash %016llx\n",
                             static_cast<unsigned long long>(g_stats.frames), static_cast<unsigned long long>(bytes),
                             static_cast<unsigned long long>(hash));
            }
            for (int vi = 0; vi < 2; ++vi) {
                if (!g_view[vi].valid) continue;
                ++g_stats.views;
                emit_course(vi);
                emit_scenery(vi, two_views);
            }
        }
        // The animation clocks: one game frame for each object processed in this one; those not seen for two
        // seconds are dropped (their lists were rebuilt, or the course changed).
        for (auto it = g_clocks.begin(); it != g_clocks.end();) {
            Clock& c = it->second;
            if (c.seen == g_stats.frames) step_clock(c, it->first);
            if (g_stats.frames - c.touched > (rate::halves() ? 240u : 120u)) it = g_clocks.erase(it);  // (D0007)
            else ++it;
        }
        frame.host.swap(g_building);
        frame.handled.swap(g_handled);
        g_handled.clear();
        if (g_stats.frames % 100 == 0) measure_penetration(frame.host);  // (STRATOS_PEN only)
        check_objects(frame);  // (STRATOS_OBJ_CHECK only)
        check_cars(frame);     // (STRATOS_CAR_CHECK only)
        ++g_stats.frames;
        const float ms = float(ms_since(t0) + g_hook_ms);
        if (g_stats.host_ms.size() < 1000000) g_stats.host_ms.push_back(ms);
        if (ms > g_stats.max_ms) g_stats.max_ms = ms, g_stats.max_field = sat::machine().field;
        if (g_full)
            for (const Polygon& p : frame.polygons) g_stats.refused_drawn += p.clipped && !p.queued && !p.offscreen && !p.side;
        if (g_check) check_frame(frame), check_anim(frame);  // (not timed)
        g_anim_check.clear();
        g_replacing = false, g_anim_tag = 0;
    }
    g_building.clear();
    g_car_scratch.clear();
    g_frame = nullptr;
    g_taken.clear();
    g_cur = {};
    g_view[0].valid = g_view[1].valid = false;
    g_seq = 0;
    g_hook_ms = 0;
}

bool side_run_off() { return g_full; }

void selection(int view, std::uint8_t sector, std::uint32_t base, std::uint8_t limit, std::int32_t size_cap) {
    g_sel_seen[view & 1] = {true, sector, limit, base, size_cap};
}

}  // namespace far

}  // namespace stratos::game::wide
