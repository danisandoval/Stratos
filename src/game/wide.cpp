// Widescreen capture and the host-side 2D clipper (wide.h). Reads game memory only; writes host buffers only.
#include "game/wide.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <memory>
#include <string_view>

#include "game/clip.h"
#include "game/far.h"
#include "game/fixed.h"
#include "game/functions.h"
#include "game/hw.h"
#include "game/rate.h"
#include "sat/machine.h"

namespace stratos::game::wide {

namespace {

constexpr std::uint32_t kSlaveBlock = 0x060d1c00;
constexpr std::uint32_t kCommands = 0x060c0000;
constexpr std::size_t kKeep = 4;

bool g_on = false;
bool g_offset_model = false;
bool g_billboard = false;  // the current model is a sprite model (sprite_model())
bool g_particle = false;   // ... and a particle (particle_model())
Frame g_building;
std::vector<Frame> g_sealed;
std::uint64_t g_next_id = 1;
// The polygon between clipped_begin and clipped_end (the clipper may run the near-plane handlers' pieces in turn,
// but never nests).
Polygon g_open;
bool g_have_open = false;

// The host shadow of the vertex buffers' camera coordinates (vertex()): one entry per 16-byte vertex of work RAM
// high, others in a small overflow list (none seen).
struct ShadowVertex {
    float v[3];
};
std::vector<ShadowVertex> g_shadow;
std::vector<std::pair<std::uint32_t, ShadowVertex>> g_shadow_other;

ShadowVertex shadow_of(std::uint32_t at) {
    if ((at >> 20) == 0x060u && !g_shadow.empty()) return g_shadow[(at & 0xfffffu) >> 4];
    for (const auto& [a, s] : g_shadow_other)
        if (a == at) return s;
    return {};
}

std::uint32_t g_model = 0;       // models started (model_start)
std::uint32_t g_model_addr = 0;  // the address of the model started last (D0005 step 1, debug counts)

// The near-plane cut in progress (near_cut()).
std::uint32_t g_near_group = 0, g_next_near_group = 1;
float g_near_orig[4][3] = {};
std::uint8_t g_near_corner[4] = {0, 1, 2, 3};

// Corner A..D -> vertex r10..r13 by the point pattern of 0x06018d24 (the high byte of +128, table at 0x06018D78).
void pattern_corners(std::uint8_t attr_high, std::uint8_t (&corner)[4]) {
    const std::uint32_t target = 0x06018d30 + std::uint32_t(G<short>(0x06018d78 + (attr_high & 0xeu)).get());
    static const std::uint8_t kCases[5][4] = {{0, 1, 2, 3}, {0, 0, 1, 2}, {0, 1, 1, 2}, {0, 1, 2, 2}, {0, 1, 2, 0}};
    int c = 0;
    switch (target) {
    case 0x06018d40: c = 1; break;
    case 0x06018d4e: c = 2; break;
    case 0x06018d5c: c = 3; break;
    case 0x06018d6a: c = 4; break;
    default: c = 0; break;
    }
    std::memcpy(corner, kCases[c], 4);
}

// The polygon's vertices r10..r13 from the shadow, their screen points, its corners and the near-plane cut it is a
// piece of.
void view_of(Ptr<uint> r, Polygon& poly, bool by_pattern) {
    const std::uint32_t p = r[14];
    poly.has_view = true;
    poly.focal = G<short>(p + 140);
    poly.near_plane = G<int>(p);
    poly.model = g_model;
    poly.model_addr = g_model_addr;
    for (std::int32_t i = 0; i < 4; ++i) {
        const std::uint32_t v = r[10 + i];
        const ShadowVertex s = shadow_of(v);
        std::memcpy(poly.view[i], s.v, sizeof s.v);
        poly.vpts[i] = G<uint>(v);
    }
    if (by_pattern) pattern_corners(G<std::uint8_t>(p + 128), poly.corner);
    if (g_near_group) {
        poly.near_group = g_near_group;
        std::memcpy(poly.orig, g_near_orig, sizeof g_near_orig);
        std::memcpy(poly.orig_corner, g_near_corner, 4);
    }
}

bool g_side = false;  // the side run is drawing (seal())
void clear_selections();  // (the side run's, below)

void read_bytes(std::uint32_t at, std::uint8_t* out, std::size_t n) {
    for (std::size_t i = 0; i < n; ++i) out[i] = G<std::uint8_t>(at + std::uint32_t(i));
}

// A gouraud command's four colours (CMDGRDA, +28, in units of 8 bytes of the staging area the list is copied from).
void read_gouraud(Polygon& poly, const std::array<std::uint8_t, 96>& cmd) {
    if ((cmd[5] & 7) != 4) return;
    const std::uint32_t at = kCommands + ((std::uint32_t(cmd[28]) << 8 | cmd[29]) * 8u);
    if (at + 8 > 0x06100000u) return;
    poly.has_gouraud = true;
    for (std::uint32_t i = 0; i < 4; ++i) poly.gouraud[i] = G<ushort>(at + 2 * i);
}

Polygon start(Ptr<uint> r) {
    const std::uint32_t p = r[14];
    Polygon poly;
    poly.cpu = p == kSlaveBlock ? 1 : 0;
    poly.chain = std::uint8_t(G<uint>(p + 36).get() & 0xff);
    // An offset model is 2D only when its screen offset (+160 / +162, added by 0x06019590) is not zero: at (0, 0) it
    // projects as any 3D model (the Championship ending's figure, 0x0601ed24; the race HUD's car and the menus' cars
    // have offsets). As 2D the widened picture anchored the figure with the HUD, off the car (issue 1, 2026-12-14).
    poly.offset_model = g_offset_model && (G<short>(p + 160) != 0 || G<short>(p + 162) != 0);
    poly.billboard = g_billboard;
    poly.particle = g_particle;
    poly.attr = G<ushort>(p + 128);
    poly.unit = G<ushort>(p + 136);
    poly.half_y = G<short>(p + 26);
    return poly;
}

}  // namespace

void set_capture(bool on) {
    g_on = on;
    g_building = {};
    g_sealed.clear();
    g_have_open = false;
    clear_selections();
    g_shadow.assign(on ? 0x10000 : 0, ShadowVertex{});
    g_shadow_other.clear();
    g_near_group = 0;
    far::reset();
}

void vertex(std::uint32_t at, std::int32_t xc, std::int32_t yc, std::int32_t zc) {
    if (!g_on) return;
    const ShadowVertex s{{float(xc), float(yc), float(zc)}};
    if ((at >> 20) == 0x060u) {
        g_shadow[(at & 0xfffffu) >> 4] = s;
        return;
    }
    for (auto& [a, o] : g_shadow_other)
        if (a == at) {
            o = s;
            return;
        }
    if (g_shadow_other.size() < 256) g_shadow_other.emplace_back(at, s);
}

void near_cut(Ptr<uint> r, bool triangle) {
    if (!g_on) return;
    if (!g_side) far::taken(nullptr);
    g_near_group = g_next_near_group++;
    for (std::int32_t i = 0; i < 4; ++i) {
        const ShadowVertex s = shadow_of(r[10 + i]);
        std::memcpy(g_near_orig[i], s.v, sizeof s.v);
    }
    if (triangle) std::memcpy(g_near_orig[3], g_near_orig[2], sizeof g_near_orig[2]);  // (r13 = r12)
    // The clipper draws both by the pattern (the handlers change it for their pieces only after this).
    pattern_corners(G<std::uint8_t>(r[14].get() + 128), g_near_corner);
}

void near_cut_done() { g_near_group = 0; }
bool capturing() { return g_on; }

bool shadow_view(std::uint32_t at, float (&out)[3]) {
    if (!g_on) return false;
    const ShadowVertex s = shadow_of(at);
    std::memcpy(out, s.v, sizeof out);
    return true;
}

int current_class() { return g_offset_model ? 2 : g_billboard ? 1 : 0; }

void model_start(bool offset_model, std::uint32_t model) {
    g_offset_model = offset_model;
    g_billboard = false;
    g_particle = false;
    g_model_addr = model;
    ++g_model;
}

std::uint32_t current_model_addr() { return g_model_addr; }
std::uint32_t current_model_index() { return g_model; }

void sprite_model() { g_billboard = true; }
void particle_model() { g_particle = true; }
bool solid_car_model(std::uint32_t model) { return far::solid_car_model(model); }
bool wheel_car_model(std::uint32_t model) { return far::wheel_car_model(model); }

void clipped_begin(Ptr<uint> r, bool triangle) {
    if (!g_on) return;
    const std::uint32_t p = r[14];
    Polygon poly = start(r);
    poly.clipped = true;
    poly.triangle = triangle;
    poly.z = poly.order_z = G<int>(p + 156);
    poly.extents = G<uint>(p + 24);
    poly.guard_x = G<int>(p + 16);
    poly.guard_y = G<int>(p + 20);
    poly.units_before = G<std::uint8_t>(p + 155);
    for (std::int32_t i = 0; i < 4; ++i) {
        const std::uint32_t v = r[10 + i];
        poly.pts[i] = G<uint>(v);
        poly.vflags[i] = G<std::uint8_t>(v + 7);
    }
    view_of(r, poly, true);
    read_bytes(r[7], poly.setup.data(), 96);
    poly.replaced = far::replacing(), poly.anim_tag = far::anim_tag();
    if (!g_side) far::taken(&poly);
    g_open = poly;
    g_have_open = true;
}

void clipped_end(Ptr<uint> r, bool queued, bool offscreen) {
    if (!g_on || !g_have_open) return;
    g_have_open = false;
    const std::uint32_t p = r[14];
    Polygon& poly = g_open;
    poly.offscreen = offscreen;
    read_gouraud(poly, poly.setup);
    if (g_side) queued = false, poly.side = true;  // re-clipped by the host from its set-up
    poly.queued = queued;
    if (queued) {
        poly.units = G<std::uint8_t>(p + 155);
        read_bytes(kCommands + std::uint32_t(poly.unit) * 8, poly.out.data(), std::min<std::size_t>(96, poly.units * 8u));
    } else {
        poly.units = 0;
    }
    poly.seq = std::uint32_t(g_building.polygons.size());
    g_building.polygons.push_back(poly);
}

void plain_queued(Ptr<uint> r) {
    if (!g_on) return;
    const std::uint32_t p = r[14];
    Polygon poly = start(r);
    poly.queued = !g_side;  // a side one is drawn by the host as captured
    poly.side = g_side;
    poly.replaced = far::replacing(), poly.anim_tag = far::anim_tag();
    poly.units = 4;
    // Its depth key, as the caller queued it (0x06018dec a quad's, 0x06018e54 a triangle's; read-only): the modern
    // renderer orders a chain by it to anchor the polygons it draws itself (widescreen.cpp anchor_of). `z` stays 0
    // here: the saturn renderer's side commands are anchored by it as before.
    poly.order_z = (poly.attr & 1) ? f_06018e54(r, poly.attr) : f_06018dec(r, poly.attr);
    read_bytes(kCommands + std::uint32_t(poly.unit) * 8, poly.out.data(), 32);
    poly.setup = poly.out;
    read_gouraud(poly, poly.out);
    view_of(r, poly, (poly.attr & 1) != 0);  // a triangle's points by the pattern (0x06018d24), a quad's as given
    for (int i = 0; i < 4; ++i)
        poly.pts[i] = (std::uint32_t(poly.out[12 + 4 * i]) << 24) | (std::uint32_t(poly.out[13 + 4 * i]) << 16) |
                      (std::uint32_t(poly.out[14 + 4 * i]) << 8) | poly.out[15 + 4 * i];
    poly.seq = std::uint32_t(g_building.polygons.size());
    g_building.polygons.push_back(poly);
}

// ---- The side run (seal()) ---------------------------------------------------------------------------------------

namespace {

struct Selection {
    bool valid = false;
    std::uint8_t sector = 0, limit = 0;
    std::uint32_t base = 0;
    std::int32_t cap = 0;
    int age = 0;  // list builds since it was made
};
Selection g_sel[2];  // the list at 0x060AA104 (player 1, 1P), at 0x060AA198 (player 2)
SideStats g_stats;
bool g_side_check = false;  // (set_side_check) the other memories hashed around each side run
void clear_selections() { g_sel[0] = g_sel[1] = {}; }

// 0x060081b8's walk for `sector` (as 0x060082fc's, with the caller's base and cap): the 128-entry table's slots.
std::vector<std::uint8_t> walk_blocks(const Selection& s, std::uint32_t sector) {
    std::vector<std::uint8_t> slots;
    std::uint32_t at = G<std::uint32_t>(0x0600821c + (sector << 2));
    std::uint32_t limit = s.limit;
    if (G<std::int8_t>(at++) != 0) limit >>= 4;
    limit &= 0xf;
    std::uint32_t offset = std::uint32_t(std::int32_t(G<std::int8_t>(at++)));
    std::int32_t total = 0;
    for (int guard = 0; guard < 256; ++guard) {
        const std::uint32_t slot = (offset + s.base) & 0x1fc;
        const std::uint32_t entry = G<std::uint32_t>(0x06048000 + slot);
        total += std::int32_t(G<std::uint32_t>(entry) & 0xffff);
        if (total > s.cap) break;
        slots.push_back(std::uint8_t(slot >> 2));
        const std::int8_t next = G<std::int8_t>(at++);
        if (next == -1) break;
        offset = std::uint32_t(std::int32_t(next));
        if (--limit == 0) break;
    }
    return slots;
}

constexpr std::uint32_t kMasterBlock = 0x060d1400;

// One view's side run: the blocks of the neighbouring sectors that the game's list (`ids`, `count`) lacks; their
// models (0x06018a10, as 0x06018750 / 0x060187c0 draw them, without the polygon budget) and their scenery objects.
// The blocks of the neighbouring sectors that the game's list lacks (read only).
std::vector<std::uint8_t> extra_blocks(int view) {
    std::vector<std::uint8_t> extra;
    const Selection& s = g_sel[view];
    // A selection made within the last few list builds (the game skips it in some frames; one from another scene is
    // stale).
    if (!s.valid || s.age > (rate::halves() ? 4 : 2)) return extra;  // (a list build a step at tick 60; D0007)
    const std::uint32_t ids = view ? 0x060aa1d4 : 0x060aa140;
    const int count = G<short>(view ? 0x060aa022 : 0x060aa002);
    bool have[128] = {};
    for (int i = 0; i < count && i < 128; ++i) have[G<std::uint8_t>(ids + std::uint32_t(i)) & 0x7f] = true;
    for (const std::uint32_t d : {15u, 1u})
        for (const std::uint8_t slot : walk_blocks(s, (s.sector + d) & 0xf))
            if (!have[slot & 0x7f]) have[slot & 0x7f] = true, extra.push_back(slot);
    return extra;
}

void side_view(int view, bool two_views, const std::vector<std::uint8_t>& extra) {
    if (extra.empty()) return;
    g_stats.blocks += extra.size();
    std::unique_ptr<hw::AsSlave> slave;
    if (view == 1) slave = std::make_unique<hw::AsSlave>();
    const std::uint32_t p = f_06018660();
    const std::uint32_t m = view ? 0x060d1800 : 0x060d1000;
    const std::uint16_t first_unit = p == kMasterBlock ? 0x200 : 0xc00;
    const auto fresh = [&] {  // room for the next model's commands (each polygon is captured as it is set up)
        G<ushort>(p + 136) = first_unit;
        G<ushort>(p + 170) = 0;
        G<ushort>(kMasterBlock + 136) = 0x200;
        G<ushort>(0x060d1c00 + 136) = 0xc00;
        G<ushort>(kMasterBlock + 144) = 0x1600;  // the gouraud entries too (each read as its polygon is captured)
        G<ushort>(0x060d1c00 + 144) = 0x1800;
    };
    G<uint>(p + 148) = 0x06018ae8u;
    f_060186a6(p, two_views ? 0x16000 : 0x14000);
    for (const std::uint8_t slot : extra) {
        fresh();
        f_06018a10(P<int>(m), G<std::uint32_t>(0x06048000 + std::uint32_t(slot) * 4));
        ++g_stats.models;
    }
    G<uint>(p + 148) = 0x06018ab8u;
    f_060186a6(p, G<int>(0x06018440));
    // The scenery of those blocks (0x0601bcb8's lists; the 2P race's per view), every object on this view's matrix.
    const std::uint32_t index = two_views && view ? 0x060d0e00 : 0x060d0c00;
    const std::uint32_t objects = two_views && view ? 0x060ea000 : 0x060e4000;
    for (const std::uint8_t slot : extra) {
        const std::uint32_t entry = index + std::uint32_t(slot & 0x7f) * 4;
        std::uint32_t n = G<ushort>(entry + 2);
        for (std::uint32_t object = objects + std::uint32_t(G<ushort>(entry)); n != 0; --n, object += 64) {
            const std::uint32_t handler = G<uint>(object);
            if (handler == 0) continue;
            fresh();
            call(handler, m, object);
            ++g_stats.objects;
        }
    }
}

void side_run(bool two_views) {
    std::vector<std::uint8_t> extra[2];
    {
        const bool throws = sat::fatal_throws;
        const std::size_t faults = sat::machine().mem.faults.size();
        sat::fatal_throws = true;
        try {
            extra[0] = extra_blocks(0);
            if (two_views) extra[1] = extra_blocks(1);
        } catch (const sat::FatalError&) {
            extra[0].clear(), extra[1].clear();
        }
        sat::fatal_throws = throws;
        sat::machine().mem.faults.resize(faults);
    }
    if (extra[0].empty() && extra[1].empty()) return;  // (most frames: nothing to draw, nothing saved)
    auto& mm = sat::machine();
    auto& mem = mm.mem;
    // Saved: work RAM, the device registers, the port stack pointer; checked: sound RAM and the VDP memories.
    static std::vector<std::uint8_t> wram_h, wram_l;
    static std::vector<std::vector<std::uint8_t>> regs;
    wram_h = mem.wram_h, wram_l = mem.wram_l;
    regs.resize(mem.devices().size());
    for (std::size_t i = 0; i < regs.size(); ++i) regs[i] = mem.devices()[i]->regs();
    const std::uint32_t sp = mm.port_sp;
    const std::size_t faults = mem.faults.size();
    const auto others = [&] {
        const auto h = [](const std::vector<std::uint8_t>& v) {
            return std::hash<std::string_view>{}(std::string_view(reinterpret_cast<const char*>(v.data()), v.size()));
        };
        return h(mem.sound_ram) ^ (h(mem.vdp1_vram) * 3) ^ (h(mem.vdp2_vram) * 7) ^ (h(mem.vdp2_cram) * 11);
    };
    const std::uint64_t others_before = g_side_check ? others() : 0;
    const std::uint32_t seed = G<uint>(0x060d0050);
    const std::size_t before = g_building.polygons.size();
    const bool throws = sat::fatal_throws;
    sat::fatal_throws = true;
    g_side = true;
    far::side(true);
    try {
        side_view(0, two_views, extra[0]);
        side_view(1, two_views, extra[1]);
    } catch (const sat::FatalError&) {
        // (a model the game never draws from here: its polygons so far are kept)
    }
    g_side = false;
    far::side(false);
    g_have_open = false;
    sat::fatal_throws = throws;
    if (G<uint>(0x060d0050) != seed) ++g_stats.seed_moved;
    if (g_side_check && others() != others_before) ++g_stats.other_touched;
    mem.wram_h = wram_h;
    mem.wram_l = wram_l;
    for (std::size_t i = 0; i < regs.size(); ++i) mem.devices()[i]->regs() = regs[i];
    mm.port_sp = sp;
    mem.faults.resize(faults);
    ++g_stats.runs;
    g_stats.polygons += g_building.polygons.size() - before;
}

}  // namespace

void selection(std::uint32_t out, std::uint8_t sector, std::uint32_t base, std::uint8_t limit, std::int32_t size_cap) {
    if (!g_on || g_side) return;
    Selection& s = g_sel[out == 0x060aa198u ? 1 : 0];
    s = {true, sector, limit, base, size_cap};
    ++g_stats.selections;
    far::selection(out == 0x060aa198u ? 1 : 0, sector, base, limit, size_cap);
}

const SideStats& side_stats() { return g_stats; }
void set_side_check(bool on) { g_side_check = on; }

void seal(bool two_views) {
    if (!g_on) return;
    ++g_stats.seals;
    if (g_sel[0].valid || g_sel[1].valid) ++g_stats.seals_selected;
    // (the last selection's inputs: the game's list it built stays until the next one). With the full draw distance
    // the host draws every course block from its own copy (far.cpp): no run of the game's code is needed.
    if (!far::side_run_off()) side_run(two_views);
    ++g_sel[0].age, ++g_sel[1].age;
    far::seal(g_building, two_views);
    g_building.id = g_next_id++;
    // The oldest frame dropped gives its vectors' storage to the next one (no regrowth from empty every field).
    Frame spare;
    if (g_sealed.size() == kKeep) spare = std::move(g_sealed.back()), g_sealed.pop_back();
    g_sealed.insert(g_sealed.begin(), std::move(g_building));
    // A fresh frame that keeps only the dropped one's vector storage (any other member starts at its default).
    g_building = Frame{};
    spare.polygons.clear(), spare.host.clear(), spare.handled.clear();
    g_building.polygons = std::move(spare.polygons);
    g_building.host = std::move(spare.host);
    g_building.handled = std::move(spare.handled);
}

const std::vector<Frame>& sealed() { return g_sealed; }

// ---- The host clipper ------------------------------------------------------------------------------------------

namespace {

struct Entry {
    std::uint32_t pt = 0;
    std::uint8_t code = 0;
};

struct Clipper {
    // The vertices r10..r13 as indices into the polygon's four (a near-plane handler's triangle may name one twice).
    int v[4] = {0, 1, 2, 3};
    std::uint32_t vpt[4] = {};
    std::uint8_t vflag[4] = {};
    std::array<std::uint8_t, 96>* buf = nullptr;
    int cmd = 0;  // the command being written (r7): 0, 32 or 64
    int hx = 0, hy = 0, gx = 0, gy = 0;
    std::uint8_t pattern = 0;  // the high byte of +128
    int units = 0;             // +155
    std::uint32_t codes = 0;   // r9
    std::uint32_t kept_codes = 0;  // +164
    Entry l0[8], l1[16], l2[24];
    int n0 = 0, n1 = 0, n2 = 0;
    bool faithful = true;

    std::uint32_t pt(int i) const { return vpt[v[i]]; }
    bool flagged(int i) const { return (vflag[v[i]] & 4) != 0; }
    std::uint8_t& b(int off) { return (*buf)[std::size_t(cmd + off)]; }
    std::uint32_t word32(int off) {
        return (std::uint32_t(b(off)) << 24) | (std::uint32_t(b(off + 1)) << 16) | (std::uint32_t(b(off + 2)) << 8) | b(off + 3);
    }
    void put32(int off, std::uint32_t x) {
        b(off) = std::uint8_t(x >> 24), b(off + 1) = std::uint8_t(x >> 16), b(off + 2) = std::uint8_t(x >> 8);
        b(off + 3) = std::uint8_t(x);
    }
    void put_pts(std::uint32_t a, std::uint32_t bb, std::uint32_t c, std::uint32_t d) {
        put32(12, a), put32(16, bb), put32(20, c), put32(24, d);
    }
    void inside_mode() { b(4) = std::uint8_t((b(4) & 0xf9) | 0x08); }

    // clip::put_points on the host command.
    void put_points(int first, const std::uint32_t (&p)[4]) {
        static constexpr int order[4][4] = {{0, 1, 2, 3}, {1, 0, 3, 2}, {2, 3, 0, 1}, {3, 2, 1, 0}};
        static constexpr std::uint8_t flip[4] = {0, 0x10, 0x30, 0x20};
        for (int i = 0; i < 4; ++i) put32(12 + 4 * i, p[order[first][i]]);
        if (first != 0) b(1) = std::uint8_t(b(1) ^ flip[first]);
    }

    // 0x06018d24: the points by the pattern (table 0x06018D78).
    void pattern_points() {
        const std::uint32_t a = pt(0), bb = pt(1), c = pt(2), d = pt(3);
        switch (0x06018d30 + std::uint32_t(G<short>(0x06018d78 + (pattern & 0xe)).get())) {
        case 0x06018d40: put_pts(a, a, bb, c); break;
        case 0x06018d4e: put_pts(a, bb, bb, c); break;
        case 0x06018d5c: put_pts(a, bb, c, c); break;
        case 0x06018d6a: put_pts(a, bb, c, a); break;
        default: put_pts(a, bb, c, d); break;
        }
    }

    // 0x0601a5c4: the triangle's points by the pattern (table 0x0601A5F8).
    void pattern_regs(std::uint32_t (&o)[4]) {
        const std::uint32_t a = pt(0);
        std::uint32_t bb, c, d;
        switch (0x0601a5d0 + std::uint32_t(std::int32_t(G<short>(0x0601a5f8 + (pattern & 0xe)).get()))) {
        case 0x0601a5d8: bb = a; c = pt(1); d = pt(2); break;
        case 0x0601a5e0: bb = pt(1); c = bb; d = pt(2); break;
        case 0x0601a5e8: bb = pt(1); c = pt(2); d = c; break;
        case 0x0601a5f0: bb = pt(1); c = pt(2); d = a; break;
        default: bb = pt(1); c = pt(2); d = pt(3); break;
        }
        o[0] = a, o[1] = bb, o[2] = c, o[3] = d;
    }

    void bbox(int count, int& x0, int& x1, int& y0, int& y1) const {
        x0 = INT_MAX, x1 = INT_MIN, y0 = INT_MAX, y1 = INT_MIN;
        for (int i = 0; i < count; ++i) {
            const int x = clip::x(pt(i)), y = clip::y(pt(i));
            x0 = std::min(x0, x), x1 = std::max(x1, x), y0 = std::min(y0, y), y1 = std::max(y1, y);
        }
    }
    static std::uint32_t outcode(std::uint32_t p, int lx, int ly) {
        const int x = clip::x(p), y = clip::y(p);
        std::uint32_t c = 0;
        if (x > lx) c += 8;
        if (x < -lx) c += 4;
        if (y > ly) c += 2;
        if (y < -ly) c += 1;
        return c;
    }
    std::uint32_t outcodes(int count, int lx, int ly) const {
        std::uint32_t c = 0;
        for (int i = 0; i < count; ++i) c = (c << 8) | outcode(pt(i), lx, ly);
        if (count == 3) c = (c << 8) | (c & 0xff);
        return c;
    }

    // 0x0601a604.
    void first_on_screen(const std::uint32_t (&p)[4]) {
        int first;
        if (!flagged(0)) first = 0;
        else if (!flagged(1)) first = 1;
        else if (!flagged(2)) first = 2;
        else if (!flagged(3)) first = 3;
        else {
            first = 0;
            int nearest = clip::x(p[0]) + std::abs(clip::y(p[0]));
            for (int i = 1; i < 3; ++i) {
                const int d = clip::distance(p[i]);
                if (!(d > nearest)) first = i, nearest = d;
            }
            if (!(nearest > clip::distance(p[3]))) first = 3;
        }
        put_points(first, p);
    }

    // 0x06019f38.
    void choose_first(int count) {
        if (!flagged(0)) return;
        int first;
        if (!flagged(1)) first = 1;
        else if (!flagged(2)) first = 2;
        else if (count != 3 && !flagged(3)) first = 3;
        else {
            first = 0;
            int nearest = clip::distance(pt(0));
            for (int i = 1; i < 4; ++i) {
                const int d = clip::distance(pt(i));
                if (!(d > nearest)) first = i, nearest = d;
            }
            if (first == 0) return;
        }
        static constexpr int order[4][4] = {{0, 1, 2, 3}, {1, 0, 3, 2}, {2, 3, 0, 1}, {3, 2, 1, 0}};
        static constexpr std::uint8_t flip[4] = {0, 0x10, 0x30, 0x20};
        int old[4];
        std::uint32_t mirrored = 0;
        for (int i = 0; i < 4; ++i) old[i] = v[i];
        for (int i = 0; i < 4; ++i) {
            const int from = order[first][i];
            v[i] = old[from];
            mirrored |= ((codes >> (24 - 8 * from)) & 0xff) << (24 - 8 * i);
        }
        codes = mirrored;
        b(1) = std::uint8_t(b(1) ^ flip[first]);
    }

    // 0x0601a050.
    void list_points() {
        n0 = 4;
        for (int i = 0; i < 4; ++i) l0[i] = {pt(i), std::uint8_t(codes >> (24 - 8 * i))};
        l0[4] = l0[0];
    }

    static std::uint32_t cut_y(std::uint32_t a, std::uint32_t bb, int limit) {  // 0x0601a1bc
        std::uint32_t lo = a, hi = bb;
        if (!(clip::y(hi) >= clip::y(lo))) std::swap(lo, hi);
        const int x1 = clip::x(lo), y1 = clip::y(lo);
        const int dx = x1 - clip::x(hi), dy = y1 - clip::y(hi);
        const std::int32_t product = std::int32_t(std::int16_t(std::int16_t(limit) - y1)) * std::int16_t(dx);
        const std::int32_t q = sh2::div64(product, dy);
        return (std::uint32_t(q + x1) << 16) | (std::uint32_t(limit) & 0xffff);
    }
    static std::uint32_t cut_x(std::uint32_t a, std::uint32_t bb, int limit) {  // 0x0601a2f8
        std::uint32_t lo = a, hi = bb;
        if (!(std::int32_t(hi) >= std::int32_t(lo))) std::swap(lo, hi);
        const int dy = clip::y(lo) - clip::y(hi);
        const int x1 = clip::x(lo);
        const int dx = x1 - clip::x(hi);
        const std::int32_t product = std::int32_t(std::int16_t(std::int16_t(limit) - x1)) * std::int16_t(dy);
        const std::int32_t q = sh2::div64(product, dx);
        return (std::uint32_t(limit) << 16) | (std::uint32_t(q + clip::y(lo)) & 0xffff);
    }

    // 0x0601a090: the Y planes at +-ly, X outcodes against lx.
    void cut_planes_y(int lx, int ly) {
        n1 = 0;
        const auto add_cut = [&](const Entry& a, const Entry& bb, int limit) {
            const std::uint32_t p = cut_y(a.pt, bb.pt, limit);
            const int x = clip::x(p);
            std::uint8_t c = 0;
            if (x > lx) c += 8;
            if (x < -lx) c += 4;
            l1[n1++] = {p, c};
        };
        for (int i = 0; i < n0; ++i) {
            const Entry &a = l0[i], &bb = l0[i + 1];
            const std::uint32_t index = ((a.code & 3u) << 2) | (bb.code & 3u);
            switch (0x0601a0b6 + std::uint32_t(std::int32_t(G<short>(0x0601a0d4 + 2 * index).get()))) {
            case 0x0601a0f4: l1[n1++] = a; break;
            case 0x0601a108: l1[n1++] = a; add_cut(a, bb, -ly); break;
            case 0x0601a124: l1[n1++] = a; add_cut(a, bb, ly); break;
            case 0x0601a140: add_cut(a, bb, -ly); break;
            case 0x0601a152: add_cut(a, bb, -ly); add_cut(a, bb, ly); break;
            case 0x0601a168: add_cut(a, bb, ly); break;
            case 0x0601a17a: add_cut(a, bb, ly); add_cut(a, bb, -ly); break;
            default: break;
            }
        }
        l1[n1] = l1[0];
    }

    // 0x0601a200: the X planes at +-lx.
    void cut_planes_x(int lx) {
        n2 = 0;
        const auto add_cut = [&](const Entry& a, const Entry& bb, int limit) {
            // The entry's outcode is left as it was (stale); a348 reads only points.
            l2[n2].pt = cut_x(a.pt, bb.pt, limit);
            ++n2;
        };
        for (int i = 0; i < n1; ++i) {
            const Entry &a = l1[i], &bb = l1[i + 1];
            const std::uint32_t index = (a.code & 0xcu) | ((bb.code & 0xcu) >> 2);
            switch (0x0601a226 + std::uint32_t(std::int32_t(G<short>(0x0601a238 + 2 * index).get()))) {
            case 0x0601a258: l2[n2++] = a; break;
            case 0x0601a26c: l2[n2++] = a; add_cut(a, bb, -lx); break;
            case 0x0601a288: l2[n2++] = a; add_cut(a, bb, lx); break;
            case 0x0601a2a4: add_cut(a, bb, -lx); break;
            case 0x0601a2b6: add_cut(a, bb, -lx); add_cut(a, bb, lx); break;
            case 0x0601a2cc: add_cut(a, bb, lx); break;
            case 0x0601a2de: add_cut(a, bb, lx); add_cut(a, bb, -lx); break;
            default: break;
            }
        }
    }

    // 0x06019dac: the command's first point one on screen.
    void first_point_on_screen() {
        std::uint32_t p[4];
        for (int i = 0; i < 4; ++i) p[i] = word32(12 + 4 * i);
        const auto off = [&](std::uint32_t q) {
            const int x = clip::x(q), y = clip::y(q);
            return x > hx || -hx > x || y > hy || -hy > y;
        };
        int first = -1;
        for (int i = 0; i < 4 && first < 0; ++i)
            if (!off(p[i])) first = i;
        if (first < 0) {
            first = 0;
            int nearest = clip::distance(p[0]);
            for (int i = 1; i < 4; ++i) {
                const int d = clip::distance(p[i]);
                if (!(d > nearest)) first = i, nearest = d;
            }
        }
        if (first == 0) return;
        put_points(first, p);
    }

    void split() {
        const int from = cmd, to = cmd + 32;
        for (int i = 0; i < 12; ++i) (*buf)[std::size_t(to + i)] = (*buf)[std::size_t(from + i)];
        if (!faithful) for (int i = 28; i < 32; ++i) (*buf)[std::size_t(to + i)] = (*buf)[std::size_t(from + i)];
        (*buf)[std::size_t(from)] = std::uint8_t((*buf)[std::size_t(from)] & 0x8f);
        cmd = to;
    }

    // 0x0601a348.
    void write_cut() {
        const auto P = [&](int i) { return l2[i].pt; };
        const auto put = [&](int a, int bb, int c, int d) { put_pts(P(a), P(bb), P(c), P(d)); };
        const bool second_inside = ((kept_codes >> 16) & 0xff) == 0;
        switch (0x0601a35a + std::uint32_t(std::int32_t(G<short>(0x0601a35c + 2 * n2).get()))) {
        case 0x0601a378: put(0, 1, 2, 2); units = 4; return;
        case 0x0601a390: put(0, 1, 2, 3); units = 4; return;
        case 0x0601a3a8:
            if (second_inside) put(0, 1, 2, 4);
            else put(0, 1, 3, 4);
            first_point_on_screen();
            split();
            if (second_inside) put(2, 3, 4, 4);
            else put(1, 2, 3, 3);
            first_point_on_screen();
            units = 8;
            return;
        case 0x0601a440:
            if (second_inside) put(0, 1, 2, 5);
            else put(0, 1, 4, 5);
            first_point_on_screen();
            split();
            if (second_inside) put(5, 2, 3, 4);
            else put(1, 2, 3, 4);
            first_point_on_screen();
            units = 8;
            return;
        case 0x0601a4dc:
        case 0x0601a550: {
            const bool seven = n2 == 7;
            put(0, 1, 4, 5);
            first_point_on_screen();
            split();
            put(1, 2, 3, 4);
            first_point_on_screen();
            split();
            if (seven) put(0, 5, 6, 6);
            else put(0, 5, 6, 7);
            first_point_on_screen();
            units = 12;
            return;
        }
        default: return;  // fewer than 3 points: nothing written, +155 as it was
        }
    }

    bool cut_and_write(int lx, int ly) {
        cut_planes_y(lx, ly);
        if (n1 == 0) return false;
        cut_planes_x(lx);
        if (n2 == 0) return false;
        write_cut();
        return true;
    }

    // 0x06019e8a / 0x06019ee0.
    bool cut_guard(int count) {
        choose_first(count);
        kept_codes = codes;
        list_points();
        return cut_and_write(gx, gy);
    }
    bool cut_screen() {
        kept_codes = codes;
        list_points();
        return cut_and_write(hx, hy);
    }

    bool run(bool triangle, std::uint16_t attr) {
        const int count = triangle ? 3 : 4;
        int x0, x1, y0, y1;
        bbox(count, x0, x1, y0, y1);
        const bool past = x1 > hx || -hx > x0 || y1 > hy || -hy > y0;
        const bool all_off = x0 > hx || -hx > x1 || y0 > hy || -hy > y1;
        if (!(attr & 0x40)) {
            if (!past) {
                inside_mode();
                units = 4;
                pattern_points();
                return true;
            }
            if (all_off) return false;
            codes = outcodes(count, hx, hy);
            if (triangle) v[3] = v[2];
            return cut_screen();
        }
        if (!past) {
            inside_mode();
            units = 4;
            if (triangle) pattern_points();
            else put_pts(pt(0), pt(1), pt(2), pt(3));
            return true;
        }
        if (all_off) return false;
        const bool guard = x1 >= gx || -gx >= x0 || y1 >= gy || -gy >= y0;
        if (!guard) {
            units = 4;
            std::uint32_t p[4];
            if (triangle) pattern_regs(p);
            else for (int i = 0; i < 4; ++i) p[i] = pt(i);
            first_on_screen(p);
            return true;
        }
        codes = outcodes(count, gx, gy);
        if (triangle) v[3] = v[2];
        return cut_guard(count);
    }
};

}  // namespace

int clip(const Polygon& p, int hx, int hy, int gx, int gy, std::array<std::uint8_t, 96>& out, bool faithful) {
    out = p.setup;
    Clipper c;
    c.buf = &out;
    c.hx = hx, c.hy = hy, c.gx = gx, c.gy = gy;
    c.pattern = std::uint8_t(p.attr >> 8);
    c.units = p.units_before;
    c.faithful = faithful;
    const bool own = hx == clip::x(p.extents) && hy == clip::y(p.extents);
    for (int i = 0; i < 4; ++i) {
        c.vpt[i] = p.pts[i];
        c.vflag[i] = p.vflags[i];
        if (!own) {  // the off-screen flag (bit 2) against these extents, as the transforms set it
            const int x = clip::x(p.pts[i]), y = clip::y(p.pts[i]);
            const bool off = x > hx || -hx > x || y > hy || -hy > y;
            c.vflag[i] = std::uint8_t((c.vflag[i] & ~4) | (off ? 4 : 0));
        }
    }
    if (!c.run(p.triangle, p.attr)) return 0;
    return c.units;
}

CheckCounts check(const Frame& f) {
    CheckCounts n;
    for (const Polygon& p : f.polygons) {
        if (!p.clipped || !p.queued) continue;
        std::array<std::uint8_t, 96> out{};
        const int units = clip(p, clip::x(p.extents), clip::y(p.extents), p.guard_x, p.guard_y, out, true);
        ++n.checked;
        bool same = units == p.units;
        for (int c = 0; same && c < units / 4; ++c)
            for (int i = 0; i < 32; ++i)
                if (i != 2 && i != 3 && out[std::size_t(c * 32 + i)] != p.out[std::size_t(c * 32 + i)]) same = false;
        if (same) ++n.equal;
    }
    return n;
}

ViewCounts check_view(const Frame& f) {
    ViewCounts n;
    std::uint32_t last_group = 0;
    for (const Polygon& p : f.polygons) {
        if (p.offset_model) continue;  // (drawn at a screen offset: 2D)
        ++n.polygons;
        if (!p.has_view) {
            ++n.without_view;
            continue;
        }
        if (p.near_group && p.near_group != last_group) ++n.near_groups, last_group = p.near_group;
        for (int i = 0; i < 4; ++i) {
            if (p.clipped && (p.vflags[i] & 3)) continue;  // behind the near plane or far outside: no screen point
            const double z = p.view[i][2];
            if (!(z > 0)) continue;
            // The game's sx = floor(floor(focal * 2^32 / z) * x / 2^32): the host's within a dot of it.
            const double sx = std::floor(double(p.focal) * p.view[i][0] / z);
            const double sy = std::floor(-double(p.focal) * p.view[i][1] / z);
            const int gx = clip::x(p.vpts[i]), gy = clip::y(p.vpts[i]);
            ++n.vertices;
            if (std::abs(sx - gx) <= 1 && std::abs(sy - gy) <= 1) ++n.equal;
        }
    }
    return n;
}

}  // namespace stratos::game::wide
