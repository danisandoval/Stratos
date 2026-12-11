// Ported functions at 0x0602D000-0x0602DFFF.
#include "game/functions.h"

namespace stratos::game {

// 0x0602d2b8: unpack the list at `list` (r8; a longword count, then per entry the source longword, biased by `bias`
// r11, the VDP2 VRAM destination in 16-byte units and a word for 0x06015870); returns the list's end (r8).
uint f_0602d2b8(uint list, uint bias) {
    for (std::uint32_t n = G<uint>(list), p = list + 4;; p += 8) {
        const std::uint32_t src = G<uint>(p) + bias;
        const std::uint32_t dst = 0x25e00000 + std::uint32_t(std::int32_t(G<short>(p + 4))) * 16;
        f_06015870(P<int>(src), dst, G<short>(p + 6));
        if (--n == 0) return p + 8;
    }
}

// 0x0602d330: copy the colour blocks of the list at `list` (r8; a longword count, then per entry the source
// longword, biased by `bias` r11, the offset into 0x060B8000 and the size word; 0x0601d694); returns the list's end.
uint f_0602d330(uint list, uint bias) {
    for (std::uint32_t n = G<uint>(list), p = list + 4;; p += 8) {
        const std::uint32_t src = G<uint>(p) + bias;
        const std::uint32_t dst = 0x060b8000 + std::uint32_t(std::int32_t(G<short>(p + 4)));
        f_0601d694(P<undefined4>(src), P<undefined4>(dst), G<short>(p + 6));
        if (--n == 0) return p + 8;
    }
}

// 0x0602d370: the VDP2 register list at `list` (r8; a longword count, then offset and value words); returns its end.
uint f_0602d370(uint list) {
    for (std::uint32_t n = G<uint>(list), p = list + 4;; p += 4) {
        G<short>(0x25f80000 + std::uint32_t(std::int32_t(G<short>(p)))) = G<short>(p + 2).get();
        if (--n == 0) return p + 4;
    }
}

namespace {
// 0x0602d392: the Records screen's graphics, with the disc file list `files`: from the disc (0x0600f550) when bit 4 of
// 0x060AA803 is set, else unpacked from the list at 0x0602D244 (0x0602d2b8, 0x0602d330); copies within VDP2 VRAM
// (0x25E08000 to 0x25E20000, 0x25E04000 to 0x25E10000) and of the colours 0x060B8860 to 0x060B8E00 (0x0601d694); the
// sign and list areas cleared; the choice signs (0x0602e754); the window registers 0x25F800A0 / A4; the 12 scroll
// pairs below 0x25E7FE44 (-124 lines) and 0x25E7FC64 (0x260); the list position 0x060AA878 = 500.
void records_setup(std::uint32_t files) {
    if ((G<byte>(0x060aa803) & 0x10) != 0) {
        f_0600f550(int(files));
    } else {
        f_0602d330(f_0602d2b8(0x0602d244, 0), 0);
    }
    f_0601d694(P<undefined4>(0x25e08000), P<undefined4>(0x25e20000), 0x1e10);
    f_0601d694(P<undefined4>(0x25e04000), P<undefined4>(0x25e10000), 0x0a80);
    f_0601d694(P<undefined4>(0x060b8860), P<undefined4>(0x060b8e00), 0x0018);
    f_0601d9a6(0, 0x25e32500, 0x002c0008);
    f_0601d9a6(0, 0x25e32f60, 0x00120006);
    f_0602e754();
    G<uint>(0x25f800a0) = 0x12f3ff00u;
    G<uint>(0x25f800a4) = 0x12f3fe00u;
    for (std::uint32_t i = 1; i <= 12; ++i) {
        G<uint>(0x25e7fe44 - 4 * i) = std::uint32_t(-124) << 16;
        G<uint>(0x25e7fc64 - 4 * i) = 0x260u << 16;
    }
    G<short>(0x060aa878) = 0x1f4;
}
}  // namespace

// 0x0602d388: the Records graphics with the file list at 0x0602D3D0.
void f_0602d388() { records_setup(0x0602d3d0); }

// 0x0602d38e: the same with the file list at 0x0602D3B4 (the menu's Records set-up, table at 0x06023078).
void f_0602d38e() { records_setup(0x0602d3b4); }

// 0x0602d504: reset the two menu entries at 0x060A8C00 and 0x060A8C08: +0 0xFFFF, +2 32, +4 9.
undefined4 f_0602d504() {
    for (std::uint32_t e : {0x060a8c00u, 0x060a8c08u}) {
        G<ushort>(e) = 0xffff;
        G<ushort>(e + 2) = 32;
        G<ushort>(e + 4) = 9;
    }
    return 0;
}

// 0x0602d4d4: default saved values at 0x06040040-0x0604004F (two cleared longwords, then two byte tables) and clear
// the three bytes at 0x06042A46.
undefined4 f_0602d4d4() {
    G<undefined4>(0x06040040) = 0;
    G<undefined4>(0x06040044) = 0;
    G<undefined4>(0x06040048) = 0x04040404;
    G<undefined4>(0x0604004c) = 0x04050504;
    G<undefined1>(0x06042a46) = 0;
    G<undefined1>(0x06042a47) = 0;
    G<undefined1>(0x06042a48) = 0;
    return 0;
}

// 0x0602d524: the menu pad of player `pad` (> 0: the second, entry 0x060A8C08 and 0x060AA996 / 0x060AA99A; else
// 0x060A8C00 and 0x060AA990 / 0x060AA994): the presses (low 12 bits) plus the held directions (high 4 bits) with
// auto-repeat: a direction pair (0xA000 or 0x5000) held as on the last frame counts once every +4 frames after a
// first delay of +2 (the counter at +6); +0 keeps the last held word.
int f_0602d524(int pad) {
    std::uint32_t entry = 0x060a8c00;
    int held = G<short>(0x060aa990);
    int pressed = G<short>(0x060aa994);
    if (pad > 0) {
        held = G<short>(0x060aa996);
        pressed = G<short>(0x060aa99a);
        entry += 8;
    }
    const auto repeating = [&](int mask) { return (held & mask) != 0 && (G<short>(entry) & mask) == (held & mask); };
    short count = 0;
    if (repeating(0xa000) || repeating(0x5000)) {
        G<short>(entry) = short(held);
        count = short(G<short>(entry + 6) - 1);
        if (count == 0) {
            count = G<short>(entry + 4);
        } else {
            held = 0;
        }
    } else {
        G<short>(entry) = short(held);
        count = G<short>(entry + 2);
    }
    G<short>(entry + 6) = count;
    return int(std::uint32_t(held) & 0xfffff000u) + (pressed & 0xfff);
}

// The Records screen's choices. On the SH-2 these handlers run with r14 (and GBR) = 0x06040040, r13 = 0x060A8C14 and
// r12 = the menu pad (0x0602d524); the pad is a parameter here. 0x06040040: +0 the screen state, +1..+7 the state of
// each choice (page 4: +1 laps, +2 course 1 lap, +5 its course; page 5: +3 course, +4 car, +6 gearbox, +7 its
// line), +8 the page, +9.. the values kept by +1..+7 (+9 the laps, +11 +12 +13 +14 +15). 0x060A8C14 set: redraw
// the lists; 0x060A8C15 set: the signs changed. Choice states: 0 and 10 go to 2 (idle), 1 back to the kept value,
// 4-7 the value picked (left 0x2000 / right 0x1000 move it), 8 and 9 a list scroll.
// The pad word is the SMPC layout (oracle run b3_rec1): the names "A (0x8000)", "C (0x4000)", "left 0x2000" and
// "right 0x1000" below are the directions Right, Left, Down and Up; 0x3000 is Down or Up.
namespace {
constexpr std::uint32_t kRec = 0x06040040;
constexpr std::uint32_t kRedraw = 0x060a8c14;
constexpr std::uint32_t kOptions = 0x06040062;
constexpr std::uint32_t kScrollX = 0x060a8c34;
constexpr std::uint32_t kScrollCount = 0x060a8c3a;

int rec(int i) { return G<std::int8_t>(kRec + std::uint32_t(i)); }
void set_rec(int i, int v) { G<std::int8_t>(kRec + std::uint32_t(i)) = std::int8_t(v); }
void redraw() { G<std::int8_t>(kRedraw) = 1; }
bool held(int pad, std::uint32_t mask) { return (std::uint32_t(pad) & mask) != 0; }

// The common states of choice `at` (kept value at `at` + 8): 0 and 10 idle, 1 restore; returns true when handled.
bool choice_common(int at) {
    switch (rec(at)) {
    case 0:
    case 10: set_rec(at, 2); return true;
    case 1: set_rec(at, rec(at + 8)); return true;
    case 2:
    case 3: return true;
    default: return false;
    }
}

// Choice `at` takes value `v`: kept too, and both redraw flags set.
void pick(int at, int v) {
    set_rec(at, v);
    set_rec(at + 8, v);
    redraw();
    G<std::int8_t>(kRedraw + 1) = 1;
}

// Left (0x2000) or right (0x1000) moves choice `at` to `left` / `right` (< 0: not allowed); true when it moved.
bool move(int at, int pad, int left, int right) {
    if (held(pad, 0x2000) && left >= 0) {
        pick(at, left);
        return true;
    }
    if (held(pad, 0x1000) && right >= 0) {
        pick(at, right);
        return true;
    }
    return false;
}

// A choice state the game has no code for (a zero jump-table entry).
[[noreturn]] void no_state(std::uint32_t table, int state) { unported(G<uint>(table + std::uint32_t(state) * 4)); }

// 0x0602da0c: page 4 (best laps), choice +2 (state of the course choice +5): 4 and 5 pick the laps value at +10
// (0x3000 toggles 4 / 5), A (0x8000) with bit 4 of 0x06040062 goes to the course choice, C (0x4000) to the laps
// scroll (+1 = 3, +2 = 9); 9 scrolls back (0x0602d75a) unless bit 4 is clear. Then the course choice (0x0602db1c).
void page4_laps(int pad) {
    const int s = rec(2);
    if (!choice_common(2)) {
        switch (s) {
        case 4:
        case 5:
            f_0602d7b0(pad);
            if (held(pad, 0x3000)) {
                set_rec(2, s == 4 ? 5 : 4);
                set_rec(10, s == 4 ? 5 : 4);
                redraw();
                G<std::int8_t>(kRedraw + 1) = 1;
            } else if (held(pad, 0xffff8000u) && (G<byte>(kOptions) & 0x10) != 0) {
                redraw();
                set_rec(5, 1);
                set_rec(2, 2);
            } else if (held(pad, 0x4000)) {
                redraw();
                set_rec(1, 3);
                set_rec(2, 9);
                G<std::int8_t>(kScrollCount) = 0;
            }
            break;
        case 9:
            if ((G<byte>(kOptions) & 0x10) == 0 || f_0602d75a() == 8) {
                set_rec(1, 1);
                set_rec(2, 2);
            }
            break;
        default: no_state(0x0602da2c, s);
        }
    }
    f_0602db1c(pad);
}

// 0x0602dbf8: page 5 (best times) first choice +3, the course (4-7; 7 only with bit 1 of 0x06040062); C (0x4000)
// goes back to the page choice (+1).
void page5_first(int pad) {
    const int s = rec(3);
    if (choice_common(3)) return;
    const bool seven = (G<byte>(kOptions) & 2) != 0;
    switch (s) {
    case 4: f_0602d7b0(pad); if (move(3, pad, 5, seven ? 7 : 6)) return; break;
    case 5: f_0602d7b0(pad); if (move(3, pad, 6, 4)) return; break;
    case 6: f_0602d7b0(pad); if (move(3, pad, seven ? 7 : 4, 5)) return; break;
    case 7: f_0602d7b0(pad); if (move(3, pad, 4, 6)) return; break;
    default: no_state(0x0602dc10, s);
    }
    if (held(pad, 0x4000)) {
        redraw();
        set_rec(1, 1);
        set_rec(3, 2);
    }
}
}  // namespace

// 0x0602d5a0: the Records screen state (+0 of 0x06040040): 0 and 1 take the page (+8); 4 / 5 the page sign (B or C,
// 0x3000, flips the page with its name cells, then slides out: 11), A (0x8000) into the page's choices (+1 or +3);
// 11 slides the lists out (0x060A8C34 down by 32 to -288, then 12 from -448) and 12 back in to 0, then the page
// state. Then the page's handler (0x0602d7d0 page 4, 0x0602dd10 page 5).
void f_0602d5a0(int pad) {
    const int s = rec(0);
    switch (s) {
    case 0:
    case 1: set_rec(0, rec(8)); break;
    case 2:
    case 3: break;
    case 10: set_rec(0, 2); break;
    case 4:
    case 5:
        f_0602d7b0(pad);
        if (held(pad, 0x3000)) {
            f_0602ef2e(s == 4 ? 0x5002 : 0x7002, P<short>(0x25e3c280), 12, 2);
            f_0602ef2e(s == 4 ? 0x7032 : 0x5032, P<short>(0x25e3c480), 12, 2);
            set_rec(8, s == 4 ? 5 : 4);
            G<int>(kScrollX) = 0x90;
            G<std::int8_t>(kRedraw + 1) = 1;
            set_rec(0, 11);
        } else if (held(pad, 0xffff8000u)) {
            redraw();
            set_rec(s == 4 ? 1 : 3, 1);
            set_rec(0, 2);
        }
        break;
    case 11: {
        const int x = G<int>(kScrollX) - 32;
        G<int>(kScrollX) = x;
        f_0602d6fa(-48, x, -124);
        if (x <= -288) {
            G<int>(kScrollX) = -496;
            redraw();
            set_rec(0, 12);
        }
        break;
    }
    case 12: {
        const int x = G<int>(kScrollX) + 32;
        G<int>(kScrollX) = x;
        f_0602d6fa(48, x, -124);
        if (x >= 0) set_rec(0, rec(8));
        break;
    }
    default: no_state(0x0602d5d0, s);
    }
    if (rec(8) == 4) {
        f_0602d7d0(pad);
    } else if (rec(8) == 5) {
        f_0602dd10(pad);
    } else {
        unported(G<uint>(0x0602d604 + std::uint32_t(rec(8) - 4) * 4));
    }
}

// 0x0602d6fa: four pairs of scroll longwords below 0x25E7FE34: `x` (r6, stepping by `step` r4 per pair) clamped to
// -256..0, plus `base` (r7), in the high half.
void f_0602d6fa(int step, int x, int base) {
    const int y = base;
    std::uint32_t at = 0x25e7fe34;
    for (int i = 0; i < 4; ++i, x += step) {
        const int v = x > 0 ? 0 : (x <= -256 ? -256 : x);
        const std::uint32_t pair = (std::uint32_t(v) << 16) + (std::uint32_t(y) << 16);
        at -= 4;
        G<uint>(at) = pair;
        at -= 4;
        G<uint>(at) = pair;
    }
}

namespace {
// 0x0602d72e: move the nine line-scroll longwords at 0x25E7FE10-0x25E7FE30 by `dy` lines (high half) and count
// the step in 0x060A8C3A; returns the count.
int scroll_lines(int dy) {
    const std::uint32_t v = G<uint>(0x25e7fe30) + (std::uint32_t(dy) << 16);
    for (std::uint32_t a = 0x25e7fe30; a >= 0x25e7fe10; a -= 4) G<uint>(a) = v;
    const int n = G<std::int8_t>(kScrollCount) + 1;
    G<std::int8_t>(kScrollCount) = std::int8_t(n);
    return n;
}
}  // namespace

// 0x0602d72c / 0x0602d74c: scroll the lists one step down / up (14 lines); returns the step count.
int f_0602d72c() { return scroll_lines(14); }
int f_0602d74c() { return scroll_lines(-14); }

// 0x0602d750 / 0x0602d75a: the same, also moving the list position 0x060AA878 by 14 / -14.
int f_0602d750() {
    G<short>(0x060aa878) = short(G<short>(0x060aa878) + 14);
    return f_0602d72c();
}
int f_0602d75a() {
    G<short>(0x060aa878) = short(G<short>(0x060aa878) - 14);
    return f_0602d74c();
}

// 0x0602d7b0: the cursor sound (0x48) when a direction is pressed (0xF000 of the pad).
void f_0602d7b0(int pad) {
    if (held(pad, 0xf000)) f_06016fbc(0x48);
}

// 0x0602d7d0: page 4's handler, choice +1, the laps (4 / 5, kept at +9): 0x3000 flips it with its name cells and
// slides the lists (11, 12 as in 0x0602d5a0, redrawing them at the end: 0x06032d84); A (0x8000) to the course choice
// scroll (+2 = 3, 8), C (0x4000) back to the screen state (+0 = 1). 8 scrolls (0x0602d750) unless bit 4 of
// 0x06040062 is clear. Then the laps page's handler (0x0602da0c for 4, 0x0602dbf8 for 5).
void f_0602d7d0(int pad) {
    const int s = rec(1);
    if (!choice_common(1)) {
        switch (s) {
        case 4:
        case 5:
            f_0602d7b0(pad);
            if (held(pad, 0x3000)) {
                f_0602ef2e(s == 4 ? 0x5062 : 0x7062, P<short>(0x25e3c29c), 12, 2);
                f_0602ef2e(s == 4 ? 0x7092 : 0x5092, P<short>(0x25e3c49c), 12, 2);
                f_0601d9a6(0, 0x25e32500, 0x000c0008);
                set_rec(9, s == 4 ? 5 : 4);
                G<int>(kScrollX) = 0x90;
                G<std::int8_t>(kRedraw + 1) = 1;
                set_rec(1, 11);
                break;
            }
            if (held(pad, 0xffff8000u)) {
                redraw();
                if (s == 4) {
                    set_rec(2, 3);
                    set_rec(1, 8);
                    G<std::int8_t>(kScrollCount) = 0;
                } else {
                    set_rec(3, 3);
                    set_rec(3, 1);
                    set_rec(1, 2);
                    break;
                }
            }
            if (held(pad, 0x4000)) {
                redraw();
                set_rec(0, 1);
                set_rec(1, 2);
            }
            break;
        case 8:
            if ((G<byte>(kOptions) & 0x10) == 0 || f_0602d750() == 8) {
                set_rec(2, 1);
                set_rec(1, 2);
            }
            break;
        case 11: {
            const int x = G<int>(kScrollX) - 32;
            G<int>(kScrollX) = x;
            f_0602d6fa(-48, x, -124);
            if (x <= -288) {
                G<int>(kScrollX) = -448;
                redraw();
                set_rec(1, 12);
            }
            break;
        }
        case 12: {
            f_0601d9a6(0, 0x25e32500, 0x000c0008);
            const int x = G<int>(kScrollX) + 32;
            G<int>(kScrollX) = x;
            f_0602d6fa(48, x, -124);
            if (x >= 0) {
                f_06032d84();
                f_0601d986(0, P<undefined2>(0x25e3c29c), 0x000c0008);
                set_rec(1, rec(9));
            }
            break;
        }
        default: no_state(0x0602d804, s);
        }
    }
    if (rec(9) == 4) {
        page4_laps(pad);
    } else if (rec(9) == 5) {
        page5_first(pad);
    } else {
        unported(G<uint>(0x0602d838 + std::uint32_t(rec(9) - 4) * 4));
    }
}

// 0x0602db1c: page 4's course choice +5 (4 -> 5 -> 6 with left, the other way with right; kept at +13); C (0x4000)
// back to the laps choice (+2).
void f_0602db1c(int pad) {
    const int s = rec(5);
    if (choice_common(5)) return;
    switch (s) {
    case 4: f_0602d7b0(pad); if (move(5, pad, 5, 6)) return; break;
    case 5: f_0602d7b0(pad); if (move(5, pad, 6, 4)) return; break;
    case 6: f_0602d7b0(pad); if (move(5, pad, 4, 5)) return; break;
    default: no_state(0x0602db34, s);
    }
    if (held(pad, 0x4000)) {
        redraw();
        set_rec(2, 1);
        set_rec(5, 2);
    }
}

// 0x0602dd10: page 5's handler, choice +3, the course (4-7, kept at +11; 7 with bit 1 of 0x06040062); A to the
// car choice's scroll (+4 = 3, 8), C back to the screen state; 8 scrolls (0x0602d750). Then 0x0602de6c.
void f_0602dd10(int pad) {
    const int s = rec(3);
    if (!choice_common(3)) {
        const bool seven = (G<byte>(kOptions) & 2) != 0;
        bool moved = false;
        switch (s) {
        case 4: f_0602d7b0(pad); moved = move(3, pad, 5, seven ? 7 : 6); break;
        case 5: f_0602d7b0(pad); moved = move(3, pad, 6, 4); break;
        case 6: f_0602d7b0(pad); moved = move(3, pad, seven ? 7 : 4, 5); break;
        case 7: f_0602d7b0(pad); moved = move(3, pad, 4, 6); break;
        case 8:
            if (f_0602d750() == 8) {
                set_rec(4, 1);
                set_rec(3, 2);
            }
            moved = true;
            break;
        default: no_state(0x0602dd30, s);
        }
        if (!moved) {
            if (held(pad, 0xffff8000u)) {
                redraw();
                set_rec(4, 3);
                set_rec(3, 8);
                G<std::int8_t>(kScrollCount) = 0;
            }
            if (held(pad, 0x4000)) {
                redraw();
                set_rec(0, 1);
                set_rec(3, 2);
            }
        }
    }
    f_0602de6c(pad);
}

// 0x0602de6c: page 5's car choice +4 (4-7, kept at +12; 7, with bit 2 of 0x06040062, also sets +14 to 5); A to the
// gearbox scroll (+6 = 3, 8: 0x0602d72c), C back to the course (+3 = 3, 9: 0x0602d75a). Then 0x0602dff0.
void f_0602de6c(int pad) {
    const int s = rec(4);
    if (!choice_common(4)) {
        const bool seven = (G<byte>(kOptions) & 4) != 0;
        bool moved = false;
        switch (s) {
        case 4:
            f_0602d7b0(pad);
            if (held(pad, 0x1000) && !held(pad, 0x2000) && seven) set_rec(14, 5);
            moved = move(4, pad, 5, seven ? 7 : 6);
            break;
        case 5: f_0602d7b0(pad); moved = move(4, pad, 6, 4); break;
        case 6:
            f_0602d7b0(pad);
            if (held(pad, 0x2000) && seven) set_rec(14, 5);
            moved = move(4, pad, seven ? 7 : 4, 5);
            break;
        case 7: f_0602d7b0(pad); moved = move(4, pad, 4, 6); break;
        case 8:
            if (f_0602d72c() == 8) {
                set_rec(6, 1);
                set_rec(4, 2);
            }
            moved = true;
            break;
        case 9:
            if (f_0602d75a() == 8) {
                set_rec(3, 1);
                set_rec(4, 2);
            }
            moved = true;
            break;
        default: no_state(0x0602de8c, s);
        }
        if (!moved) {
            if (held(pad, 0xffff8000u)) {
                redraw();
                set_rec(6, 3);
                set_rec(4, 8);
                G<std::int8_t>(kScrollCount) = 0;
            }
            if (held(pad, 0x4000)) {
                redraw();
                set_rec(3, 3);
                set_rec(4, 9);
                G<std::int8_t>(kScrollCount) = 0;
            }
        }
    }
    f_0602dff0(pad);
}

// 0x0602dff0: page 5's gearbox choice +6 (4-6, kept at +14; from 5 not when the car +12 is 7); A to the line choice
// (+7 = 1), C back to the car (+4 = 3, 9: 0x0602d74c). Then 0x0602e11c.
void f_0602dff0(int pad) {
    const int s = rec(6);
    if (!choice_common(6)) {
        bool moved = false;
        switch (s) {
        case 4: f_0602d7b0(pad); moved = move(6, pad, 5, 6); break;
        case 5: {
            f_0602d7b0(pad);
            const bool locked = rec(12) == 7;
            moved = move(6, pad, locked ? -1 : 6, locked ? -1 : 4);
            break;
        }
        case 6: f_0602d7b0(pad); moved = move(6, pad, 4, 5); break;
        case 9:
            if (f_0602d74c() == 8) {
                set_rec(4, 1);
                set_rec(6, 2);
            }
            moved = true;
            break;
        default: no_state(0x0602e010, s);
        }
        if (!moved) {
            if (held(pad, 0xffff8000u)) {
                redraw();
                set_rec(7, 1);
                set_rec(6, 2);
            } else if (held(pad, 0x4000)) {
                redraw();
                set_rec(4, 3);
                set_rec(6, 9);
                G<std::int8_t>(kScrollCount) = 0;
            }
        }
    }
    f_0602e11c(pad);
}

// 0x0602e11c: page 5's last choice +7 (4-6, kept at +15); C back to the gearbox (+6 = 1).
void f_0602e11c(int pad) {
    const int s = rec(7);
    if (choice_common(7)) return;
    switch (s) {
    case 4: f_0602d7b0(pad); if (move(7, pad, 5, 6)) return; break;
    case 5: f_0602d7b0(pad); if (move(7, pad, 6, 4)) return; break;
    case 6: f_0602d7b0(pad); if (move(7, pad, 4, 5)) return; break;
    default: no_state(0x0602e134, s);
    }
    if (held(pad, 0x4000)) {
        redraw();
        set_rec(6, 1);
        set_rec(7, 2);
    }
}

}  // namespace stratos::game
