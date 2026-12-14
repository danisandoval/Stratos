// Widescreen capture (D0004 decision 2, D0005): a read-only record of the polygons the renderer's front half queues
// (code_06018.cpp, code_06019.cpp), for the enhanced mode's wider picture. Hooks in the ported projection path read
// game memory through G<> and write only the host-side buffers here: no game RAM, no SatStack. Off by default; only
// the enhanced widescreen (play with a resolution other than original, run --aspect) turns it on.
//
// Two kinds of polygon:
// - clipped (the 2D clipper's path, 0x06018cac / 0x06018ce8): the command as set up before the clipper, the screen
//   points and flags of its vertices, the extents, and what the clipper wrote. The game drops these when they are
//   off its 4:3 screen and cuts some at its edges; the host clips them again against wider extents (clip()).
// - plain (0x06018b16, 0x06018b66, 0x060197f8, 0x06019836): queued with their whole screen points (the VDP1 clips
//   them); recorded so the list's 3D commands can be told from its 2D ones.
// A polygon of a model drawn at a screen offset (0x06018960, 0x060189b8: HUD models such as needles) is 2D.
#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "game/port.h"

namespace stratos::game::wide {

struct Polygon {
    std::uint32_t seq = 0;          // order captured in its frame
    std::uint8_t cpu = 0;           // 0 master block, 1 slave block
    std::uint8_t chain = 0;         // the block's bucket counts address (+36), low byte: its chain in the list
    bool clipped = false;           // the 2D clipper's path
    bool triangle = false;          // 0x06018ce8 (else a quad)
    bool offset_model = false;      // drawn at a screen offset (2D)
    bool billboard = false;         // a sprite model's polygon (sprite_model(): dust, puffs), flat at one depth
    bool particle = false;          // of those, a particle (particle_model(): dust, puffs; not spectators)
    bool queued = false;            // the game queued it (its command is in the list)
    bool side = false;              // from the side run (seal(): course blocks the game left out), never queued
    bool has_gouraud = false;       // gouraud (colour calculation 4): its four colours, read when captured
    std::uint16_t gouraud[4] = {};
    std::uint8_t units_before = 0;  // +155 before the clipper (a cut to under 3 points keeps it)
    std::uint8_t units = 4;         // command units the game used (4 a command)
    std::uint16_t unit = 0;         // the command's unit (VDP1 VRAM address / 8)
    std::uint16_t attr = 0;         // +128
    std::int32_t z = 0;             // the depth bucket key (the clip path's; 0 on the plain path)
    std::int32_t order_z = 0;       // the depth key it was queued by, either path (the modern renderer's anchors)
    std::int16_t half_y = 0;        // its block's +26: the view's half height (the modern renderer clips its rows)
    std::uint32_t extents = 0;      // +24: half extents, X high, Y low
    std::int32_t guard_x = 0, guard_y = 0;  // +16, +20
    std::uint32_t pts[4] = {};      // screen points of r10..r13 (X high, Y low)
    std::uint8_t vflags[4] = {};    // their flag bytes (+7)
    std::array<std::uint8_t, 96> setup{};  // the three command slots before the clipper (clipped), or the command
    std::array<std::uint8_t, 96> out{};    // what the game wrote (units / 4 commands)

    // The 3D data (the modern renderer, D0005 decision 8), from the host shadow of the vertex producers (vertex()):
    // camera X, Y and depth of r10..r13 in the game's 16.16 units, the screen points the game computed from them
    // (`vpts`, X high, Y low; for the check), and which of them is each command corner A..D (the triangle pattern of
    // 0x06018d24; a quad's are 0..3).
    bool has_view = false;
    float view[4][3] = {};
    std::uint32_t vpts[4] = {};
    std::uint8_t corner[4] = {0, 1, 2, 3};
    std::int16_t focal = 0;          // the block's +140
    std::int32_t near_plane = 0;     // the block's +0 (16.16)
    std::uint32_t model = 0;         // the model it belongs to, counted in its frame (model_start)
    std::uint32_t model_addr = 0;    // the model's address (D0005 step 2, the object check)
    bool offscreen = false;          // the 2D clipper found nothing on its screen (clipped_end without a command)
    // A piece of a polygon the game cut at its near plane (0x06018c5c / 0x06018c88): the pieces of one polygon share a
    // group number (0 = none) and carry the whole polygon's vertices in `orig` (corners by `orig_corner`), so the
    // host draws it once, whole, and lets the GPU clip it at the near plane.
    std::uint32_t near_group = 0;
    float orig[4][3] = {};
    std::uint8_t orig_corner[4] = {0, 1, 2, 3};
    // A course block's polygon (0x06018a10 with a course view's matrix): its model and index (the host's check).
    std::uint32_t block_model = 0;
    std::int32_t block_index = -1;
    std::uint8_t block_view = 0;
    // An animated scenery object the game drew (anim_begin() .. anim_end(); far.cpp's animation clocks): `replaced`
    // when the modern renderer draws it at the host's frame instead (the host's polygons are in Frame::host);
    // `anim_tag` (the check, run) names the object whose host polygons it is compared with.
    bool replaced = false;
    std::uint32_t anim_tag = 0;
};

// A polygon the host made itself (far.cpp: the full draw distance and the scenery objects the game culled at its 4:3
// edges or its depth limit), for the modern renderer only: its command words, camera-space corners A..D (units,
// 16.16 / 65536) and the game's chain and bucket key it is anchored by.
struct HostPoly {
    std::uint16_t ctrl = 0, pmod = 0, colr = 0, srca = 0, size = 0;
    bool has_gouraud = false;
    bool billboard = false;  // a sprite model's card
    bool particle = false;   // (worker BF) of those, a dust or puff card (Polygon::particle)
    std::uint16_t gouraud[4] = {};
    float corner[4][3] = {};
    std::int16_t focal = 0;
    std::int32_t near_plane = 0;  // 16.16
    std::int32_t z = 0;           // the bucket key's depth (as the game's methods)
    std::uint32_t seq = 0;        // after every captured polygon of its frame
    std::uint8_t cpu = 0, chain = 0;
    std::uint32_t model = 0;      // (D0005 step 2) the model's address it was made from
    std::uint32_t entry = 0;      // (float geometry) the model entry it was made for (Polygon::model), 0 none
    std::int16_t half_y = 0;      // its block's +26: the view's half height (the modern renderer clips its rows)
    // (D0005 step 3) a scenery object's polygon (not a course block, a car or its shadow): the modern depth test is
    // plain for it (widescreen.cpp), the game's order only within the tolerance for the others.
    bool scenery = false;
    // (worker AP) The share of its pixels left out (0 drawn whole, 1 none), by an ordered dither: a far course piece
    // the game's painted backdrop would cover fades out (far.cpp, "The backdrop rule").
    float fade = 0;
    // (worker BG) Made for an offset entry (0x06018960 / 0x060189b8: a menu's car, drawn at a screen offset): placed
    // by app::menu_models in place of the entry's captured polygons; never drawn in a race's 3D scene.
    bool offset = false;
    // (round_wheel) A car wheel's side square cut to an exact circle: its radius in half the square (texture space),
    // 0 none (gfx::Vdp1Poly3D::disc).
    float disc = 0;
};

struct Frame {
    std::uint64_t id = 0;  // counts sealed frames
    std::vector<Polygon> polygons;
    std::vector<HostPoly> host;  // (far.cpp) drawn by the modern renderer only
    // (D0005 step 2) The model entries (Polygon::model) whose polygons the host made from the model data this frame
    // (float geometry): their captured polygons are not drawn.
    std::vector<std::uint32_t> handled;
};

void set_capture(bool on);
bool capturing();

// The host-drawn geometry of the modern renderer (far.cpp; D0005 decision 8, worker AE). Read-only: game memory is
// read, never written, and no game code runs. `modern`: the scenery objects the game culls only at its 4:3 edges
// (and with `full`, past its depth limit) are drawn by the host; `full` (`[video] draw_distance = full`): every course
// block and its scenery, whatever the game's selection, and worker Z's side run off. `aspect`: the picture's (the
// widened test's extents).
void set_host_draw(bool modern, bool full, double aspect);
// With `full`: 0 draws the whole course (draw_distance = full); N > 0 only the course blocks within N slots along the
// course of the game's list, faded in at the edge (draw_distance = extended, kExtendedReach; owner, 2026-12-13).
void set_reach(int slots);
constexpr int kExtendedReach = 12;  // (owner, 2026-12-13: "a little bit more"; 16 starts the forest's hanging road)
// The reach a draw_distance setting takes (0 game, 1 full, 2 extended).
inline int reach_of(int draw_distance) { return draw_distance == 2 ? kExtendedReach : 0; }
bool full_distance();
// (D0005 step 2) [video] geometry = float: with the full draw distance the course blocks are drawn by the host from
// their model data, every polygon, the facing test and the near clip in float (the game's own copies, captured, are
// not drawn). float_geometry() is true when that is in effect.
void set_float_geometry(bool on);
bool float_geometry();
// Hooks (no effect unless the host draw is on).
// The course blocks of a view are drawn (0x060187c0, 0x06018750) with the matrix at `m`, the list at `list` and the
// near plane `near_plane`.
void course_view(std::uint32_t m, std::uint32_t list, std::int32_t near_plane);
// 0x06018a10 is about to draw polygon `index` of `model` with the matrix at `m` (its clipper or near-plane path marks
// it drawn); `index` < 0: the model is done.
void model_polygon(std::uint32_t m, std::uint32_t model, std::int32_t index);
// (D0005 step 2) A model entry (plain or clip, not offset) has its projection block `p` and draws `model`: with float
// geometry the host makes its polygons (see far.cpp).
void object_entry(std::uint32_t p, std::uint32_t model);
// (worker BG) The same for an offset entry (0x06018960, 0x060189b8: the menus' cars): with float geometry the host
// makes the model's polygons, every one, its facing test in float (HostPoly::offset; app::menu_models places them).
void offset_entry(std::uint32_t p, std::uint32_t model);
// (D0005 step 2, debug) the race car's part descriptor `desc` (its models by role) is drawn for car `object`.
void car_desc(std::uint32_t desc, std::uint32_t object);
// A scenery handler (`handler`, the object `object`) found the object off its screen (0x0601d8d4 false) with its
// matrix at `local` and the sphere `radius`; drawn by the host when it is on the widened screen.
void culled(std::uint32_t local, std::uint32_t object, std::uint32_t handler, std::int32_t radius);
// (worker BF) The race car draw (0x060101e8) found a part off its screen (0x0601d8d4 false): `part` -1 the whole car
// (matrix at `local` moved to its position, not yet turned; `desc` 0), 0..3 a near-detail wheel (moved to its mount,
// not yet steered or spun), 4 the near-detail shadow (built). Drawn by the host, read-only, as the game would draw
// it, when it is on the widened screen.
void car_culled(std::uint32_t local, std::uint32_t object, int part, std::uint32_t desc);
// (worker BF, owner 2026-12-07: cars at their best level of detail) 0x060101e8's test passed for the car `object`
// (matrix at `local`, at its position, turned) and the game is about to draw it at middle or far detail, or not at all
// past its last distance: the host draws it at near detail instead (the game's polygons until car_lod_end() are
// replaced). STRATOS_CAR_LOD=game keeps the game's detail (a debug switch).
void car_lod(std::uint32_t local, std::uint32_t object);
void car_lod_end();
// (worker BF) The course event helicopter (0x0601dce8, event `event`) failed a 4:3 sphere test with its matrix at
// `local`: `part` 0 its shadow (moved to the ground), 1 its body (moved to its position, not yet turned). Drawn by the
// host, read-only, as the game would draw it, when it is on the widened screen.
void chopper_culled(std::uint32_t local, std::uint32_t event, int part);
// (worker BF, the check STRATOS_CAR_CHECK) 0x060101e8's test passed for the car `object` (matrix at `local`, at its
// position, turned): the host makes the same car, every part, and compares it with the game's at the seal.
void car_drawn(std::uint32_t local, std::uint32_t object);
// (worker BF) A race object out of sight (0x06006990: its course point is not in the view's drawn block list, so the
// game does not draw it at all) with the view matrix at `m`: drawn by the host as 0x06006988 would, when it is on the
// widened screen.
void car_unseen(std::uint32_t m, std::uint32_t object);
// (worker BF) A dust entry (`kind` 0: the pool entry `source`, 0x0601d4fc) or a course event puff (1: the puff
// `source`, 0x0601e1bc) failed its 4:3 sphere test with its matrix at `local`: drawn by the host on the widened screen.
void particle_culled(std::uint32_t local, std::uint32_t source, int kind);
// An animated scenery handler (`handler`, the object `object`) passed its sphere test (matrix at `local`) and is about
// to draw and step its animation; anim_end() when it is done. The object's host animation clock (far.cpp) is
// advanced every game frame whether the game draws the object or not; when its frame is not the game's, the
// polygons the game draws between the two calls are replaced (Polygon::replaced) by the host's at the clock's frame.
void anim_begin(std::uint32_t local, std::uint32_t object, std::uint32_t handler);
void anim_end();
// Counts for reports.
struct HostStats {
    std::uint64_t frames = 0, views = 0, copies = 0, slots = 0, models = 0;  // course copies made, their sizes
    std::uint64_t course_polys = 0, course_skipped_drawn = 0, course_blocks_culled = 0;
    std::uint64_t objects = 0, object_polys = 0, culled_x = 0, culled_depth = 0, unknown = 0, uninitialised = 0;
    // (worker BF) Race cars the game culled at its 4:3 sphere test and the host drew (whole cars; wheels and shadows of
    // game-drawn cars), and their polygons; culled ones off the widened screen too.
    std::uint64_t cars_drawn = 0, car_parts_drawn = 0, car_polys = 0, cars_off_wide = 0;
    std::uint64_t particles_drawn = 0;  // dust and puff cards culled at 4:3, drawn in the strips
    std::uint64_t cars_unseen_drawn = 0;  // race objects out of the game's sight (0x06006990) drawn by the host
    // (worker BF) Game-drawn cars the host drew at near detail in place of the game's middle or far detail (or past its
    // last distance), their polygons; helicopter parts drawn in the strips and their polygons.
    std::uint64_t cars_best = 0, cars_best_past = 0, car_best_polys = 0, chopper_parts = 0, chopper_polys = 0;
    std::uint64_t lit = 0, vertex_gouraud_stale = 0;
    std::vector<float> host_ms;  // per sealed frame, the host emitter's time
    float max_ms = 0;
    std::uint64_t max_field = 0;      // the field of the slowest
    std::uint64_t refused_drawn = 0;  // (widescreen) polygons the game's full buckets refused, drawn with full distance
    // Animation clocks (far.cpp): made, steps by the game's (locked: equal to the node) and by the host's own rules,
    // game-drawn objects drawn at the host's frame instead (and their polygons), the most clocks at once.
    std::uint64_t clocks = 0, clock_game_steps = 0, clock_host_steps = 0, substituted = 0, substituted_polys = 0;
    std::uint64_t clocks_max = 0;
    std::uint64_t clock_resyncs = 0;  // clocks that took the game's state while nobody drew the object
    // Plain-path polygons (objects, course blocks) with some vertex behind the near plane and not all: dropped as the
    // game's 0x06018b16 drops them (never cut). Counted, not drawn; the clip path is cut by the GPU instead.
    std::uint64_t near_dropped = 0;
    // (worker AP) The backdrop rule (far.cpp): course blocks on the widened screen left out whole, drawn fading; scenery
    // objects of host-drawn blocks left out whole, drawn fading.
    std::uint64_t backdrop_hidden = 0, backdrop_fading = 0, backdrop_objects_hidden = 0, backdrop_objects_fading = 0;
    // D0005 step 1 (AJ, debug counts; read-only, no effect on the picture). Back-face tests 0x06018d84 on the game's
    // 16-bit screen points, and the same test in float on the captured camera-space vertices (sx = focal * X / z,
    // sy = -focal * Y / z, the game's cross product), for polygons with all three vertices in front of the camera.
    // Per class: 0 course block (drawn with a course view's matrix), 1 sprite card (billboard), 2 2D (offset model),
    // 3 other 3D (objects, cars, scenery models the course view does not draw).
    static constexpr int kBfClasses = 4;
    std::uint64_t bf_tests[kBfClasses] = {}, bf_game_culled[kBfClasses] = {}, bf_float_keeps[kBfClasses] = {},
                  bf_float_culls[kBfClasses] = {};
    std::uint64_t bf_game_flat[kBfClasses] = {};  // game cross product 0 (the game culls it as facing away)
    std::uint64_t bf_behind[kBfClasses] = {};     // a vertex behind the camera: not counted above
    // The float keeps (the game culls, float keeps) by the area they cover at the 4K output (|cross| / 2 times
    // (2160 / 224)^2 px, an approximation): <1 px, 1-10, 10-100, >= 100. Rows: course, other 3D.
    std::uint64_t bf_keep_area[2][4] = {};
    // Plain polygons the game's 0x06018b16 / 0x06018b66 drop for a vertex behind the near plane (flags & 2), by how
    // many of their vertices are behind: all of them, or some (the rest in front: a cut would keep part of it).
    std::uint64_t np_drop_all[kBfClasses] = {}, np_drop_partial[kBfClasses] = {};
};
const HostStats& host_stats();
// The models (their addresses) with the most float keeps among the other 3D polygons, most first (at most n).
std::vector<std::pair<std::uint32_t, std::uint64_t>> keep_models_top(int n);
// D0005 step 1 (debug counts). Called by the game's back-face test with its result, and by the plain paths' near-plane
// drop before it returns. Count only; nothing here changes the game's behaviour or the picture.
void backface_test(Ptr<uint> r, bool culled);
void near_plane_drop(Ptr<uint> r);
// The host shadow of the vertex at work RAM address `at` (camera X, Y, Z as the game's raw 16.16 values); false when
// none was captured.
bool shadow_view(std::uint32_t at, float (&out)[3]);
// The model being captured: 0 course block or scenery, 1 sprite card, 2 offset (2D).
int current_class();
// The check of the host emitter (run): the course blocks' polygons the game drew, made again by the host, against the
// captured ones (corners within 1/256 of a unit, the same command words).
struct HostCheck {
    std::uint64_t polygons = 0, corners_equal = 0, words_equal = 0, missing = 0;
    // Game-drawn polygons the host's own culling would drop: by the screen points' test, by the camera-space one
    // (a polygon crossing the near plane).
    std::uint64_t culled_screen = 0, culled_near = 0;
    // Animated objects the game drew, made again by the host at the game's frame (the node's): objects, those with
    // the same polygon count, their polygons, corners equal, words equal (gouraud included).
    std::uint64_t anim_objects = 0, anim_same_count = 0, anim_polygons = 0, anim_corners_equal = 0, anim_words_equal = 0;
};
const HostCheck& host_check();
void set_host_check(bool on);  // (run) the check above on every sealed frame

// Hooks (no effect unless capturing).
void model_start(bool offset_model, std::uint32_t model = 0);  // the model entries (`model`: its address, D0005 step 1)
// The address of the model being captured (model_start), for the debug counts.
std::uint32_t current_model_addr();
// The index of the model being captured (Polygon::model: counted by model_start).
std::uint32_t current_model_index();
// The model just started is a sprite model (0x06019870: trackside sprites such as spectators; 0x06019936: dust and
// puffs): one quad facing the camera at the depth of its origin (the modern renderer tests it as a ball, not as a
// flat card).
void sprite_model();
// The sprite model just started is a particle (0x06019936: the dust pools and the course events' puffs; D0005 "dust
// in the car"): the modern renderer depth-tests it as a sphere, by plain depth, and keeps it nearest when filtering.
void particle_model();
// A race car's solid part (body, extra, wheels; not its shadow) by model address (far.cpp, from the cars' part
// descriptors): the modern renderer hides dust behind it by depth (D0005 "dust in the car").
bool solid_car_model(std::uint32_t model);
// Of those, a wheel: against the car's other parts the modern renderer keeps the game's order (D0005 "The rear wheel
// cut by its arch"), as the low-poly arch's inside passes through the wheel the game draws over it.
bool wheel_car_model(std::uint32_t model);
void clipped_begin(Ptr<uint> r, bool triangle);      // after 0x06018f34, before the clipper
// After the clipper and the bucket (before +136 moves on); `offscreen`: the clipper found nothing on its screen.
void clipped_end(Ptr<uint> r, bool queued, bool offscreen = false);
void plain_queued(Ptr<uint> r);                      // a plain polygon queued (before +136 moves on)
// A vertex the transforms (0x060194fc, 0x06019590, 0x06019634, the sprite transforms) or the near-plane cut
// (0x0601947c) wrote at `at`: its camera X, Y and depth (16.16, the depth before its flag bits are masked in).
void vertex(std::uint32_t at, std::int32_t xc, std::int32_t yc, std::int32_t zc);
// A near-plane handler is about to cut the polygon r10..r13 (a triangle: r10..r12 by +128's pattern): its pieces'
// clipped polygons until near_cut_done() belong to it.
void near_cut(Ptr<uint> r, bool triangle);
void near_cut_done();
// The course block selection (0x060081b8, 0x060082fc) as it reads its inputs: the list it fills (`out`), the view
// sector (+199), the ground index (+240, sign-extended or not as the caller reads it), its limit byte (+241) and the
// size cap.
void selection(std::uint32_t out, std::uint8_t sector, std::uint32_t base, std::uint8_t limit, std::int32_t size_cap);
// The frame's list is being built (0x0601b284; 0x0601b370 for the two views of the 2P race). First the side run:
// the course blocks of the neighbouring view sectors ((sector +- 1) & 15, by the selection's own walk and caps) that
// the game's list lacks, drawn with the ported model and scenery code on the frame's matrices, their polygons
// captured as side polygons. The game has no host-side copy of its memory: the run works in the machine's memory,
// with work RAM (high and low), the device registers and the port stack saved before it and put back after it, so
// the game sees none of it (the random seed included).
void seal(bool two_views = false);

// The side runs' counts (for reports).
struct SideStats {
    std::uint64_t runs = 0, blocks = 0, models = 0, objects = 0, polygons = 0;
    std::uint64_t selections = 0, seals = 0, seals_selected = 0;  // selection calls, list builds, of them with one
    std::uint64_t seed_moved = 0;     // runs in which the random seed 0x060D0050 moved before the restore
    std::uint64_t other_touched = 0;  // runs that changed sound RAM or the VDP memories (should stay 0; checked only
                                      // with set_side_check)
};
const SideStats& side_stats();
// (run) hashes sound RAM and the VDP memories before and after each side run for `other_touched`: about 3 MB a field,
// a developer's check (play leaves it off).
void set_side_check(bool on);

// The sealed frames, newest first (a few kept), to pair with the list the VDP1 shows.
const std::vector<Frame>& sealed();

// The 2D clipper of 0x06019a08 / 0x06019a9c and its back half (0x0601a050-0x0601a604), on host buffers: `p`'s
// command clipped against half extents (hx, hy) and guard band (gx, gy). `out` gets the commands (32 bytes each);
// returns the units used (0: nothing on screen). With `faithful`, split commands keep the stale slots' gouraud word
// as the game's do (for the check against the game's own output); else they take the first command's.
int clip(const Polygon& p, int hx, int hy, int gx, int gy, std::array<std::uint8_t, 96>& out, bool faithful);

// The check of clip() against the game: clipped polygons the game queued, clipped again at the game's own extents;
// equal = the same bytes as the game wrote (link words aside).
struct CheckCounts {
    std::uint64_t checked = 0, equal = 0;
};
CheckCounts check(const Frame& f);

// The check of the 3D data: each captured vertex in front of the near plane projected again on the host (focal * X /
// depth, the game's floor) against the screen point the game computed; equal = within one dot on both axes.
struct ViewCounts {
    std::uint64_t vertices = 0, equal = 0, polygons = 0, without_view = 0, near_groups = 0;
};
ViewCounts check_view(const Frame& f);

}  // namespace stratos::game::wide
