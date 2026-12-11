// Ported functions at 0x06022000-0x06022FFF.
#include "game/fade.h"
#include "game/functions.h"
#include "game/rate.h"

namespace stratos::game {

namespace {
// The colour offset fade at 0x060AA88A: frame counter (+0) and its reload (+2), current red / green / blue (+4, +6,
// +8), targets (+10, +12, +14) and steps (+16, +18, +20).
constexpr std::uint32_t kFade = 0x060aa88a;

// Move one component a step towards its target and write it to the VDP2 colour offset A register; true when it
// moved.
bool fade_component(std::uint32_t index, std::uint32_t reg) {
    const std::int32_t target = G<short>(kFade + 10 + 2 * index);
    std::int32_t v = G<short>(kFade + 4 + 2 * index);
    if (v == target) return false;
    const std::int32_t step = rate::half(G<short>(kFade + 16 + 2 * index));  // (D0007: half a step at tick 60)
    v += step;
    if (step > 0 ? v >= target : target >= v) v = target;
    G<short>(kFade + 4 + 2 * index) = short(v);
    G<short>(reg) = short(v);
    return true;
}
}  // namespace

// 0x06022564 (r4-r13, game/fade.h): start a colour offset fade on all screens (CLOFEN = 0x7F, offset A): every
// `frames` frames, from the start colour towards the target by the steps; the start colour is written at once.
void start_fade(short frames, const short (&start)[3], const short (&target)[3], const short (&step)[3]) {
    G<undefined2>(0x25f80110) = 0x7f;
    G<undefined2>(0x25f80112) = 0;
    G<byte>(0x060aa803) = byte(G<byte>(0x060aa803) | 0x20);
    G<short>(kFade + 0) = frames;
    G<short>(kFade + 2) = frames;
    for (std::uint32_t i = 0; i < 3; ++i) {
        G<short>(kFade + 4 + 2 * i) = start[i];
        G<short>(0x25f80114 + 2 * i) = start[i];
        G<short>(kFade + 10 + 2 * i) = target[i];
        G<short>(kFade + 16 + 2 * i) = step[i];
    }
}

namespace {
// The car select's preview slots (car objects, code_06010.cpp).
constexpr std::uint32_t kPreview[4] = {0x060e4000, 0x060e4400, 0x060e4800, 0x060e4c00};

// One preview slot set up: model set `model` (+92), position (0, -4.0, 16.0), angles 0 / `yaw` / 0.
void reset_preview(std::uint32_t slot, int model, int yaw) {
    G<byte>(slot + 92) = byte(model);
    G<int>(slot + 24) = 0;
    G<int>(slot + 28) = int(0xfffc0000u);
    G<int>(slot + 32) = 0x00100000;
    G<int>(slot + 12) = 0;
    G<int>(slot + 20) = 0;
    G<int>(slot + 16) = yaw;
}

// One frame of a preview slot: lit (+94) when `lit`, turned by `turn` (+16), drawn at the screen offset `offset`
// (0x060186e4) with the CPU's view matrix `m` (0x060104fc).
void draw_preview(std::uint32_t slot, bool lit, int turn, std::uint32_t offset, std::uint32_t m) {
    G<byte>(slot + 94) = byte(lit ? 0 : 1);
    G<int>(slot + 16) = G<int>(slot + 16) + rate::half(turn);  // (D0007: half a turn a step at tick 60)
    f_060186e4(offset);
    f_060104fc(P<int>(m), 0, slot);
}
}  // namespace

// 0x06022198: set up the four car previews (0x060E4000.. by 0x400): model sets 0, 0, 1, 1 (10 for the car -1 in
// the first and the car 4 in the last), the second and the fourth turned by 0x8000.
void f_06022198() {
    const short car = G<short>(0x06040012);
    reset_preview(kPreview[0], car == -1 ? 10 : 0, 0);
    reset_preview(kPreview[1], 0, 0x8000);
    reset_preview(kPreview[2], 1, 0);
    reset_preview(kPreview[3], car == 4 ? 10 : 1, 0x8000);
}

// 0x06022250: the first preview (cars -1 and 0) on the master: lit when chosen, turning by -0xB6 a frame.
void f_06022250() {
    draw_preview(kPreview[0], G<short>(0x06040012) < 1, -0xb6, 0xffa1ffe7u, 0x060d1000);
}

// 0x060222b0: the second preview (car 1) on the master, turning by 0xB6 a frame.
void f_060222b0() {
    draw_preview(kPreview[1], G<short>(0x06040012) == 1, 0xb6, 0xffc9ffa1u, 0x060d1000);
}

// 0x06022310 (also a slave job): the third preview (car 2) with the slave's matrix, turning by -0xB6 a frame.
void f_06022310() {
    draw_preview(kPreview[2], G<short>(0x06040012) == 2, -0xb6, 0x0038ffa1u, 0x060d1800);
}

// 0x06022370 (also a slave job): the fourth preview (cars 3 and 4) with the slave's matrix, turning by 0xB6.
void f_06022370() {
    draw_preview(kPreview[3], G<short>(0x06040012) >= 3, 0xb6, 0x0057ffe7u, 0x060d1800);
}

// 0x0602253c: fade the three components together from `start` to `target` by `step` every frame.
undefined4 f_0602253c(short start, short target, short step) {
    start_fade(1, {start, start, start}, {target, target, target}, {step, step, step});
    return 0;
}

// 0x060225dc: while bit 5 of 0x060AA803 is set, every `reload` frames move the colour offset A (COAR / COAG / COAB)
// towards its target; clear the bit once all three components are there.
// At tick 60 (D0007) it runs every step: the count is in steps and each move is half the step (rate::half), so the
// fade takes as long as at 30 and changes every field.
uint f_060225dc() {
    if ((G<byte>(0x060aa803) & 0x20) == 0) return 0;
    const short count = short(G<short>(kFade) - 1);
    G<short>(kFade) = count;
    if (count != 0) return 0;
    G<short>(kFade) = G<short>(kFade + 2);
    int moved = 0;
    moved += fade_component(0, 0x25f80114) ? 1 : 0;
    moved += fade_component(1, 0x25f80116) ? 1 : 0;
    moved += fade_component(2, 0x25f80118) ? 1 : 0;
    if (moved == 0) G<byte>(0x060aa803) = byte(G<byte>(0x060aa803) & 0xdf);
    return uint(moved);
}

// 0x060226f6: as 0x0601d964 (32-bit names plus `add`, rows 0x100 bytes apart) but only the block's frame: all of the
// first and the last row, the first and the last name of the rows between (the others are read and skipped).
void f_060226f6(uint src, uint dst, uint add) {
    const int width = G<short>(src), height = G<short>(src + 2);
    src += 4;
    for (int row = height; row != 0; --row, dst += 0x100) {
        const bool full = row == height || row == 1;
        std::uint32_t p = dst;
        for (int col = width; col != 0; --col, src += 4, p += 4) {
            const std::uint32_t v = G<uint>(src) + add;
            if (full || col == width || col == 1) G<uint>(p) = v;
        }
    }
}

// 0x06022740: fill the frame of a block of 16-bit names at `dst` (rows 0x80 bytes apart) with `value`: `size` is the
// width (high half) and the height (low half); all of the first and the last row, the first and the last name of
// the rows between.
void f_06022740(undefined2 value, Ptr<undefined2> dst, undefined4 size) {
    const int width = short(std::uint32_t(size) >> 16), height = short(std::uint32_t(size) & 0xffff);
    std::uint32_t row_at = dst.addr;
    for (int row = height; row != 0; --row, row_at += 0x80) {
        const bool full = row == height || row == 1;
        std::uint32_t p = row_at;
        for (int col = width; col != 0; --col, p += 2)
            if (full || col == width || col == 1) G<undefined2>(p) = value;
    }
}

// 0x06022784: fill the frame of a block of longwords at `dst` (rows 0x100 bytes apart) with `value`: `size` is the
// width (high half) and the height (low half); all of the first and the last row, the first and the last longword
// of the rows between.
void f_06022784(uint value, uint dst, uint size) {
    const int width = short(size >> 16), height = short(size & 0xffff);
    for (int row = height; row != 0; --row, dst += 0x100) {
        const bool full = row == height || row == 1;
        std::uint32_t p = dst;
        for (int col = width; col != 0; --col, p += 4)
            if (full || col == width || col == 1) G<uint>(p) = value;
    }
}

// 0x06022894: set up the menus (scene; the next one is 0x06022b5c). With interrupts masked on the SH-2: bytes
// 0x060A0001 / 0x060A0013 = 2, frame wait, display off, VDP2 VRAM 0x25E28000.. cleared, pads, display and VDP2
// set-up (0x06004600, 0x06015e40), name tables cleared, 0x060059b0, sound 0x060173ac(3, 70), the object and menu
// sets (0x0601aba2, 0x0601add8), the projection blocks, the cursor blocks (0x06026510); VDP2 BGON 0x11, priority
// and colour-calculation registers, the line-colour words at 0x25F80050 from 0x06022B4C; the menu state cleared
// (0x060A88xx), its two scroll positions from 0x06022B44, the selection 0x060A88A4 from 0x060A887A; the menu
// screens (0x0602d504, 0x060236f4, 0x0602358c, 0x06023716), one palette-cycle step on 0x060E5980; unless 0x060A88EA
// is 2, fade in from 255 to 0 by -18; display on.
void f_06022894() {
    G<byte>(0x060a0001) = byte(2);
    G<byte>(0x060a0013) = byte(2);
    f_060051fc();
    f_06005560();
    f_06005474(0);
    f_06005310();
    f_06004600();
    f_06015e40();
    f_060233ec();
    f_060059b0();
    f_060173ac(3, 70);
    G<uint>(0x060a001c) = 0x06022b5cu;  // next scene
    f_0601d6c8();
    f_0601aba2();
    f_0601add8();
    f_060183d4();
    f_06026510();
    G<undefined2>(0x25f80020) = 0x11;
    G<undefined2>(0x060aa8e6) = 0x11;
    G<undefined2>(0x25f800f8) = 0x406;
    G<undefined2>(0x25f800fa) = 0x604;
    G<undefined2>(0x25f800fc) = 2;
    G<undefined2>(0x25f80038) = 0;
    for (std::uint32_t i = 0; i < 8; i += 2) G<undefined2>(0x25f800f0 + i) = 0x404;
    for (std::uint32_t i = 0; i < 16; i += 2) G<undefined2>(0x25f80050 + i) = G<undefined2>(0x06022b4c + i).get();
    for (std::uint32_t a : {0x060b9048u, 0x060a8892u, 0x060aa868u, 0x060a8882u, 0x060aa8b0u, 0x060aa8b2u, 0x060aa8b4u,
                            0x060aa8b6u, 0x060a88a6u, 0x060a88d4u, 0x060a88e2u, 0x060a88c0u, 0x060a88e4u, 0x060a88ccu,
                            0x060a88beu})
        G<undefined2>(a) = 0;
    G<undefined2>(0x060a88b6) = 1000;
    G<byte>(0x060aa811) = byte(0);
    G<undefined2>(0x060a88d0) = 0;
    G<undefined2>(0x060a88de) = 0;
    G<uint>(0x060a882c) = G<uint>(0x06022b44).get();
    G<uint>(0x060a883c) = G<uint>(0x06022b48).get();
    G<uint>(0x060a8838) = 0xff7f00c6u;
    G<uint>(0x060a8840) = 0x002700c6u;
    G<uint>(0x060a8858) = 0xff80011cu;
    G<uint>(0x060a885c) = 0x000a011cu;
    G<undefined2>(0x060a88a4) = G<undefined2>(0x060a887a).get();
    f_0602d504();
    f_060236f4();
    f_0602358c();
    f_06023716();
    f_0602ef68(0x060e5980);
    if (G<short>(0x060a88ea) != 2) {
        f_0602253c(0xff, 0, -18);
        G<undefined2>(0x060a88bc) = 0;
    }
    f_0600553c();
}

// 0x06022b5c: the menu loop (scene). Each frame: the master's projection block reset (0x06018634; the slave's as a
// job), the palette cycle unless the 3D preview runs (0x060A88E4), the current handler (pointer at 0x060A8800),
// 0x06017580, the code sequence check (0x06022d16); a handler that sets 0x060A88EA to 1 ends the loop. With the
// preview (selections below 4): its light (0x06023c70, on both CPUs) and model (0x06026574); the per-choice
// animations (0x06023cc0 / 0x06023fc4); the VDP1 list (0x0601b284), the soft-reset check (0x06022d00) and the frame
// wait with state 0x2E. Then the scene of the selection 0x060A88A4: 1 0x0602425c, 2 0x06028a10, 3 0x06026a30,
// 4 0x0602cc74, 5 0x06032f60, else (the arcade game) 0x0601f978 with 0x060AA80D = 1.
void f_06022b5c() {
    G<uint>(0x060a8800) = 0x06022d8au;
    G<undefined2>(0x060a88ea) = 0;
    do {
        f_06018634();
        f_06017b90(0x0601d5c0);
        f_06017b90(0x0601864a);
        if (G<short>(0x060a88e4) == 0) f_0602ef68(0x060e5980);
        call(G<uint>(0x060a8800));
        f_06017580();
        f_06022d16();
        if (G<short>(0x060a88ea) == 1) G<byte>(0x060aa803) = byte(G<byte>(0x060aa803) | 2);
        G<undefined2>(0x060aa994) = 0;
        if (G<short>(0x060a88e4) != 0 && G<short>(0x060a88a4) < 4) {
            f_06023c70();
            f_06017b90(0x06023c70);
            f_06026574();
        }
        if (G<short>(0x060a88a4) == 1) {
            f_06023cc0();
        } else if (G<short>(0x060a88a4) == 2) {
            f_06023fc4();
        }
        f_06017bac();
        f_0601b284();
        f_06022d00();
        f_0600521c(0x2e);
    } while ((G<byte>(0x060aa803) & 2) == 0);
    G<byte>(0x060aa803) = byte(G<byte>(0x060aa803) & 0xfd);
    G<undefined2>(0x060a88de) = 0;
    std::uint32_t next = 0x0601f978;
    switch (G<short>(0x060a88a4)) {
    case 1: next = 0x0602425c; break;
    case 2: next = 0x06028a10; break;
    case 3: next = 0x06026a30; break;
    case 4: next = 0x0602cc74; break;
    case 5: next = 0x06032f60; break;
    default: G<byte>(0x060aa80d) = byte(1); break;
    }
    G<uint>(0x060a001c) = next;
}

// 0x06022d00: the soft reset: with A, B, C and Start held (0x060AA990 == 0x60 in the game's order), set bit 1 of
// 0x06040062.
void f_06022d00() {
    if (G<short>(0x060aa990) == 0x60) G<byte>(0x06040062) = byte(G<byte>(0x06040062) | 2);
}

// 0x06022d16: a five-press code on the menu: each press (0x060AA994) must match the next entry of the table at
// 0x06022D80 (index 0x060A88BE); a wrong press starts over; all five set bit 2 of 0x06040062.
void f_06022d16() {
    const short pressed = G<short>(0x060aa994);
    if (pressed == 0) return;
    if (pressed == G<short>(0x06022d80 + std::uint32_t(G<short>(0x060a88be)) * 2)) {
        const short next = short(G<short>(0x060a88be) + 1);
        G<short>(0x060a88be) = next;
        if (next != 5) return;
        G<byte>(0x06040062) = byte(G<byte>(0x06040062) | 4);
    }
    G<undefined2>(0x060a88be) = 0;
}

// 0x06022d8a: menu handler, the fade-in: once it ends, go to the selection (0x06022dd8) and fade the colour offset
// from 0 to 255 by 51.
void f_06022d8a() {
    f_060225dc();
    if ((G<byte>(0x060aa803) & 0x20) == 0) {
        G<uint>(0x060a8800) = 0x06022dd8u;
        f_0602253c(0, 0xff, 51);
    }
}

// 0x06022db4: menu handler, the arcade game chosen: fade out (0 to 255 by 8), sound command 6 (0, 0, 0x30), then
// wait for the fade (0x0602767e).
void f_06022db4() {
    f_0602253c(0, 0xff, 8);
    f_06016f3c(0, 0, 0x30);
    G<uint>(0x060a8800) = 0x0602767eu;
}

namespace {
// 0x06022e7a / 0x06022e92 (r8 picks the variable, r1 the step): move a selection by `step` within [lo, hi],
// wrapping at both ends; returns the new value (r4).
int step_selection(std::uint32_t var, int step, int hi, int lo) {
    int v = G<short>(var) + step;
    if (lo - 1 >= v) {
        v = hi;
    } else if (v >= hi + 1) {
        v = lo;
    }
    G<short>(var) = short(v);
    return v;
}
}  // namespace

// 0x06022e7a: move the selection 0x060A88A4 (`which` 0; else 0x060A88AC) by the vertical step 0x060A88C0 within
// [lo, hi], wrapping; returns it.
int f_06022e7a(int which, int hi, int lo) {
    return step_selection(which == 0 ? 0x060a88a4u : 0x060a88acu, G<short>(0x060a88c0), hi, lo);
}

// 0x06022e92: move the selection 0x060A88A8 (`which` 0; else 0x060A88AE) by the step 0x060A88C2 within [lo, hi].
int f_06022e92(int which, int hi, int lo) {
    return step_selection(which == 0 ? 0x060a88a8u : 0x060a88aeu, G<short>(0x060a88c2), hi, lo);
}

// 0x06022dd8: menu handler, the main selection (0x060A88A4, 0 to 5; the previous one to 0x060A88A6). The pad
// (0x0602d524 with repeat) moves it up (0x1000) or down (0x2000); choice 2 (two players) is skipped when pad 2 is
// missing (0x060AA9A6 == 0xF0) or not ready (0x060AA9A9). A, C or Start (0xE00) confirms: the arcade game (0) goes to
// 0x06022db4 with sound 0x4A, the others to 0x06022f38. A move plays sound 0x48. The name blocks follow
// (0x06023716).
void f_06022dd8() {
    G<undefined2>(0x060a88a6) = G<undefined2>(0x060a88a4).get();
    const int pad = f_0602d524(0);
    G<int>(0x060a8810) = pad;
    int step = 0;
    G<short>(0x060a88c0) = 0;
    if (pad & 0x1000) G<short>(0x060a88c0) = short(--step);
    if (pad & 0x2000) G<short>(0x060a88c0) = short(++step);
    int choice = step_selection(0x060a88a4, G<short>(0x060a88c0), 5, 0);
    if (choice == 2 && (G<char>(0x060aa9a6) == -16 || G<char>(0x060aa9a9) == 0)) {
        choice += G<short>(0x060a88c0);
        G<short>(0x060a88a4) = short(choice);
    }
    G<short>(0x060a887a) = short(choice);
    if (G<int>(0x060a8810) & 0xe00) {
        G<undefined2>(0x060a88de) = 1;
        if (choice == 0) {
            f_06016fbc(0x4a);
            G<uint>(0x060a8800) = 0x06022db4u;
        } else {
            G<uint>(0x060a8800) = 0x06022f38u;
        }
    }
    if (G<short>(0x060a88c0) != 0) f_06016fbc(0x48);
    f_06023716();
}

// 0x06022f38: menu handler, another choice confirmed: sounds 0x4A and 0x47; the five other choices' name rows
// (destinations at 0x06022FA0) cleared, and unless the choice is 5 the block at 0x25E2951C; choice 1 moves the
// preview car object 0x060E5180 (+28) by -0x2000. Next 0x06022fb8.
void f_06022f38() {
    f_06016fbc(0x4a);
    f_06016fbc(0x47);
    const int choice = G<short>(0x060a88a4);
    for (int i = 0; i != 6; ++i)
        if (i != choice) f_0601d9a6(0, G<uint>(0x06022fa0 + std::uint32_t(i) * 4), 0x00210002);
    if (G<short>(0x060a88a4) != 5) f_0601d9a6(0, 0x25e2951c, 0x00210002);
    if (G<short>(0x060a88a4) == 1) G<int>(0x060e519c) = G<int>(0x060e519c) - 0x2000;
    G<uint>(0x060a8800) = 0x06022fb8u;
}

// 0x06022fb8: menu handler: the 3D preview on (0x060A88E4), the scroll words 0x060AA870 / 0x060A8886 / 0x060AA876 /
// 0x060A888A / 0x060AA87A / 0x060A888E = -0xE0, the sprite positions 0x060A882C / 0x060A8858 from the tables at
// 0x06023010 / 0x06023020 by the choice, 0x060A885C = 0x0008011C. Next 0x0602302c.
void f_06022fb8() {
    G<undefined2>(0x060a88e4) = 1;
    for (std::uint32_t a : {0x060aa870u, 0x060a8886u, 0x060aa876u, 0x060a888au, 0x060aa87au, 0x060a888eu})
        G<undefined2>(a) = 0xff20;
    G<uint>(0x060a8800) = 0x0602302cu;
    const std::uint32_t choice = std::uint32_t(std::int32_t(G<short>(0x060a88a4))) * 4;
    G<uint>(0x060a882c) = G<uint>(0x06023010 + choice).get();
    G<uint>(0x060a8858) = G<uint>(0x06023020 + choice).get();
    G<uint>(0x060a885c) = 0x0008011cu;
}

namespace {
// The VDP2 list runners take a list (r14) and a bias added to each source (r13), and return the list advanced past
// what they used. Counted ones: a count, then that many {source, destination, value} triples; the others one
// triple.
template <typename Fn>
uint run_counted(uint list, uint bias, Fn fn) {
    std::uint32_t n = G<uint>(list);
    list += 4;
    do {
        fn(G<uint>(list) + bias, G<uint>(list + 4), G<uint>(list + 8));
        list += 12;
    } while (--n != 0);
    return list;
}
template <typename Fn>
uint run_one(uint list, uint bias, Fn fn) {
    fn(G<uint>(list) + bias, G<uint>(list + 4), G<uint>(list + 8));
    return list + 12;
}
}  // namespace

// 0x060227c8: counted list of packed-name blocks unpacked by 0x06015870 (source, destination, add).
uint f_060227c8(uint list, uint bias) {
    return run_counted(list, bias, [](uint s, uint d, uint a) { f_06015870(P<int>(s), d, int(a)); });
}

// 0x060227e4: counted list of 16-bit name blocks (0x0601d938).
uint f_060227e4(uint list, uint bias) { return run_counted(list, bias, f_0601d938); }

// 0x06022800: one 16-bit name block (0x0601d938).
uint f_06022800(uint list, uint bias) { return run_one(list, bias, f_0601d938); }

// 0x06022816: counted list of 32-bit name blocks (0x0601d964).
uint f_06022816(uint list, uint bias) { return run_counted(list, bias, f_0601d964); }

// 0x06022832: counted list of longword copies (0x0601d694: source, destination, count).
uint f_06022832(uint list, uint bias) {
    return run_counted(list, bias, [](uint s, uint d, uint n) { f_0601d694(P<undefined4>(s), P<undefined4>(d), int(n)); });
}

// 0x0602284e: one 16-bit name block (0x0601d938; same as 0x06022800).
uint f_0602284e(uint list, uint bias) { return run_one(list, bias, f_0601d938); }

// 0x06022864: one framed 32-bit name block (0x060226f6).
uint f_06022864(uint list, uint bias) { return run_one(list, bias, f_060226f6); }

}  // namespace stratos::game
