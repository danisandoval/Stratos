// Ported functions at 0x06033000-0x06033FFF: the Options screen.
//
// Its steps run from the loop of 0x06032f60 with r12 = 0x060A8CC0 (the screen's state: +0 the step, +1 the selected
// row, +2 a counter, +3 the sub-screen (0 the options, 1 sound, 2 key config), +4 the line scroll layout, +5, +6 / +7
// the pads' kinds, +8 the source bias r11, +12), r13 = 0x06042A38 (the saved options, one byte a row) and r14 the pad
// (0x0602d524 with repeat). Each step returns to the loop (0x06033030).
#include "game/functions.h"

namespace stratos::game {

namespace {
constexpr std::uint32_t kState = 0x060a8cc0;    // r12
constexpr std::uint32_t kOptions = 0x06042a38;  // r13
std::uint32_t bias() { return G<uint>(kState + 8); }  // r11
std::int8_t state(std::uint32_t at) { return G<std::int8_t>(kState + at); }
void set_state(std::uint32_t at, int v) { G<byte>(kState + at) = byte(v); }
}  // namespace

// 0x06033110: Options step 0: the panel starts off screen (0x060A8C34 = -0x280), sub-screen 0, +5 = 1; the option
// names (0x06033ecc); then the slide in (step 5).
void f_06033110() {
    G<int>(0x060a8c34) = -0x280;
    set_state(3, 0);
    set_state(5, 1);
    f_06033ecc();
    set_state(0, 5);
}

// 0x0603312c: Options step 1, the options: left / right (0x4000 / 0x8000) step the selected row's saved value
// through its count (table at 0x060332C4; rows with none stay); up / down (0x1000 / 0x2000) move the row (0 to 8,
// wrapping); the row highlights (0x06033e7c). A or C (0x600) on row 6 opens the sound test (sound 0x49, its panel
// cleared, sound off: 0x06004c90, 0x06016f3c; +12 = -10), on row 7 the key config (sound 0x49), both by the slide
// out (step 4, +2 / +3 the sub-screen, 0x060A8C34 = 0x160); on row 8 or with B / Start (0x900) leave (sound 0x4D,
// fade from 0, step 3). Then the option names (0x06033ecc) and +2 counts the frame.
void f_0603312c(uint pad) {
    f_060332ce(pad);
    int delta = (pad & 0x8000) != 0 ? 1 : 0;
    if ((pad & 0x4000) != 0) delta = -1;
    {
        const int row = state(1);
        const int count = G<std::int8_t>(0x060332c4 + std::uint32_t(row));
        int v = G<std::int8_t>(kOptions + std::uint32_t(row));
        if (count > 0) {
            v += delta;
            if (v < 0)
                v = count - 1;
            else if (v == count)
                v = 0;
        }
        G<byte>(kOptions + std::uint32_t(row)) = byte(v);
    }
    int row = state(1);
    if ((pad & 0x1000) != 0 && --row == -1) row = 8;
    if ((pad & 0x2000) != 0 && ++row == 9) row = 0;
    set_state(1, row);
    f_06033e7c();
    bool leave = false;
    if ((pad & 0x600) != 0) {
        row = state(1);
        if (row == 6) {
            f_06016fbc(0x49);
            f_0601d986(0, P<undefined2>(0x25e3c284), 0x000a000c);
            f_0601d986(0, P<undefined2>(0x25e3cb84), 0x000a0005);
            G<int>(0x060a8c34) = 0x160;
            set_state(3, 1);
            set_state(2, 1);
            f_06004c90();
            f_06016f3c(0, 0, 32);
            set_state(12, -10);
            set_state(0, 4);
        } else if (row == 7) {
            f_06016fbc(0x49);
            f_06005310();
            f_0601d986(0, P<undefined2>(0x25e3c284), 0x000a0011);
            f_0601d986(0, P<undefined2>(0x25e3cc84), 0x00090003);
            G<int>(0x060a8c34) = 0x160;
            set_state(3, 2);
            set_state(2, 2);
            set_state(0, 4);
        } else if (row == 8) {
            leave = true;
        }
    }
    if (leave || (pad & 0x900) != 0) {
        f_06016fbc(0x4d);
        G<undefined2>(0x25f800ec) = 0;
        G<uint>(0x060a8c28) = 0;
        set_state(0, 3);
    }
    f_06033ecc();
    set_state(2, state(2) + 1);
}

// 0x060332ce: the move sound (0x48) when the pad has a direction (0xF000).
void f_060332ce(uint pad) {
    if ((pad & 0xf000) != 0) f_06016fbc(0x48);
}

// 0x060332ec: Options step 2, the sound test: left / right step the selected row's value (0x06042A40 + row) through
// its count (table at 0x060334A0); on row 0 bit 5 of 0x06040062 and bit 7 of 0x25A00483 follow its value (engine
// sounds off); up / down move the row (0 to 9, wrapping; row 5 skipped while course 3 is locked, bit 1 of
// 0x06040062). A or C (0x600) on row 6 plays the music (0x06033a60), on row 7 the sound (0x06033b52), on row 8 the
// voice (0x06033c5e); on row 9 or with B / Start (0x900) back to the options (the slide out, step 4, sub-screen 0,
// 0x060A8C34 = 0x160, 13 frames; the stream and sound stopped, the menu's sound set, sound 0x4D). Then the names
// (0x06033f4c) and +2 counts the frame.
void f_060332ec(uint pad) {
    int delta = (pad & 0x8000) != 0 ? 1 : 0;
    if ((pad & 0x4000) != 0) delta = -1;
    {
        const int row = state(1);
        const int count = G<std::int8_t>(0x060334a0 + std::uint32_t(row));
        int v = G<std::int8_t>(kOptions + 8 + std::uint32_t(row));
        if (count > 0) {
            v += delta;
            if (v < 0)
                v = count - 1;
            else if (v == count)
                v = 0;
        }
        G<byte>(kOptions + 8 + std::uint32_t(row)) = byte(v);
    }
    if (state(1) == 0) {
        G<byte>(0x06040062) = byte(G<byte>(0x06040062) & 0xdf);
        G<byte>(0x25a00483) = byte(G<byte>(0x25a00483) & 0x7f);
        if (G<std::int8_t>(kOptions + 8) != 0) {
            G<byte>(0x06040062) = byte(G<byte>(0x06040062) | 0x20);
            G<byte>(0x25a00483) = byte(G<byte>(0x25a00483) | 0x80);
        }
    }
    int row = state(1);
    if ((pad & 0x1000) != 0) {
        --row;
        if ((G<byte>(0x06040062) & 2) == 0 && row == 5) row = 4;
        if (row == -1) row = 9;
    }
    if ((pad & 0x2000) != 0) {
        ++row;
        if ((G<byte>(0x06040062) & 2) == 0 && row == 5) row = 6;
        if (row == 10) row = 0;
    }
    set_state(1, row);
    bool leave = (pad & 0x900) != 0;
    if (!leave && (pad & 0x600) != 0) {
        if (row == 6)
            f_06033a60();
        else if (row == 7)
            f_06033b52();
        else if (row == 8)
            f_06033c5e();
        else if (row == 9)
            leave = true;
    }
    if (leave) {
        G<int>(0x060a8c34) = 0x160;
        G<uint>(0x060a8c30) = 13;
        set_state(3, 0);
        set_state(2, 17);
        set_state(1, 9);
        set_state(0, 4);
        f_06017080();
        f_06016f10(1);
        f_060175a4();
        G<byte>(0x060aaa24) = 0;
        G<byte>(0x060aaa14) = 0;
        G<byte>(0x060aa80d) = 1;
        f_060173ac(3, 0x47);
        f_06016fbc(0x4d);
    }
    f_06033f4c();
    set_state(2, state(2) + 1);
}

// 0x060334aa: Options step 3, leaving: the colour offset fades by 20 a frame; at 255 or on A, C or Start (0xE00)
// the display goes off (0x06005560), the options are saved (0x0602fc40) and the loop ends (bit 1 of 0x060AA803).
void f_060334aa(uint pad) {
    int v = 0;
    if ((pad & 0xe00) == 0) v = G<int>(0x060a8c28) + 20;
    if ((pad & 0xe00) != 0 || v >= 0xff) {
        f_06005560();
        f_0602fc40(0, 0, 0, 0);
        G<byte>(0x060aa803) = byte(G<byte>(0x060aa803) | 2);
        v = 0;
    }
    G<undefined2>(0x25f80114) = undefined2(v);
    G<undefined2>(0x25f80116) = undefined2(v);
    G<undefined2>(0x25f80118) = undefined2(v);
    G<int>(0x060a8c28) = v;
}

// 0x060334f8: Options step 4, the panel slides out (0x060A8C34 by -32 a frame, 0x06033614; while 0x060A8C30 counts
// down 0x060AA87A moves by -10). Past -0x120: the panel at -0x2C0, its area cleared (0x25E30500, 44 x 23 cells), then
// the next layout slides in (step 5, +4 = the sub-screen): the sound test (row 0, its names 0x06033f4c, 13 frames);
// the options (the sound test's panel cleared, 0x25E38420 28 x 20; the names; row 6); or the key config (step 7,
// 0x060A8C34 = -0x100, 15 frames; each pad's kind (0x060AA9A4 / 0x060AA9A6: 0xF0 none, 0 one icon, else the other)
// to +6 / +7 and its icon at 0x25E30854 / 0x25E31254).
void f_060334f8(uint) {
    std::uint32_t n = G<uint>(0x060a8c30) - 1;
    if (n != 0) {
        G<uint>(0x060a8c30) = n;
        G<short>(0x060aa87a) = short(G<short>(0x060aa87a) - 10);
    }
    const int pos = G<int>(0x060a8c34) - 32;
    G<int>(0x060a8c34) = pos;
    f_06033614(-32, pos);
    if (!(-0x120 >= pos)) return;
    G<int>(0x060a8c34) = -0x2c0;
    f_0601d9a6(0, 0x25e30500, 0x002c0017);
    const int sub = state(3);
    if (sub == 2) {
        G<int>(0x060a8c34) = -0x100;
        G<uint>(0x060a8c30) = 15;
        set_state(0, 7);
        const std::uint32_t kinds[2] = {0x060aa9a4, 0x060aa9a6}, at[2] = {0x25e30854, 0x25e31254};
        for (int i = 0; i < 2; ++i) {
            int kind = 0;
            const std::int8_t k = G<std::int8_t>(kinds[i]);
            if (k != -16) {
                kind = k == 0 ? 1 : 2;
                f_0601d964((k == 0 ? 0x028486f0u : 0x0284846cu) + bias(), at[i], 0x00500000);
            }
            set_state(6 + std::uint32_t(i), kind);
        }
        return;
    }
    if (sub == 1) {
        set_state(1, 0);
        f_06033f4c();
        G<uint>(0x060a8c30) = 13;
    } else {
        f_0601d986(0, P<undefined2>(0x25e38420), 0x001c0014);
        f_06033ecc();
        set_state(1, 6);
    }
    set_state(4, state(3));
    set_state(0, 5);
}

// 0x060335da: Options step 5, the panel slides in (0x060A8C34 by +32 a frame, 0x06033614; while 0x060A8C30 counts
// down 0x060AA87A moves by +10); at 0: +5 = 0 and the sub-screen's step (+3 + 1).
void f_060335da() {
    std::uint32_t n = G<uint>(0x060a8c30) - 1;
    if (n != 0) {
        G<uint>(0x060a8c30) = n;
        G<short>(0x060aa87a) = short(G<short>(0x060aa87a) + 10);
    }
    const int pos = G<int>(0x060a8c34) + 32;
    G<int>(0x060a8c34) = pos;
    f_06033614(32, pos);
    if (pos >= 0) {
        set_state(5, 0);
        set_state(0, state(3) + 1);
    }
}

// 0x06033614: the panel's rows on the line scroll (longwords down from 0x25E7FE64, 0x25E7FE6C for layout 1 = +4):
// 12 - layout rows, row k at `pos` + k * `step` (r6, r4), clamped to -0x118..0 (+32 for layout 1), as X integer
// parts; rows marked in the table at 0x060336CC (+12 for a layout other than 0) take a second line.
void f_06033614(int step, int pos) {
    const int layout = state(4);
    std::uint32_t p = 0x25e7fe64 + (layout == 1 ? 8u : 0u);
    const std::uint32_t marks = 0x060336cb + (layout != 0 ? 12u : 0u);
    for (int r = 12 - layout; r != 0; --r, pos += step) {
        int x = pos;
        if (pos > 0)
            x = 0;
        else if (-0x118 >= pos)
            x = -0x118;
        if (layout == 1) x += 32;
        const std::uint32_t v = std::uint32_t(x) << 16;
        p -= 4;
        G<uint>(p) = v;
        if (G<byte>(marks + std::uint32_t(r)) == 1) {
            p -= 4;
            G<uint>(p) = v;
        }
    }
}

// 0x060336e4: Options step 6, the key config: the pads' layout pictures (0x060342f4); up / down on pad 1 step its
// layout (low nibble of 0x06042A3F, 0 to 3, wrapping), on pad 2 (0x0602d524(1), with the move sound) the high
// nibble; the layout names (0x06034280); A, B, C or Start (0xF00) leave (sound 0x49, step 10, 15 frames, sub-screen
// 0). +2 counts the frame.
void f_060336e4(uint pad) {
    f_060332ce(pad);
    f_060342f4();
    if (state(6) != -1) {
        int v = G<byte>(kOptions + 7) & 0xf;
        if ((pad & 0x1000) != 0 && --v == -1) v = 3;
        if ((pad & 0x2000) != 0 && ++v == 4) v = 0;
        G<byte>(kOptions + 7) = byte((G<byte>(kOptions + 7) & 0xf0) + v);
    }
    if (state(7) != -1) {
        const std::uint32_t pad2 = std::uint32_t(f_0602d524(1));
        if ((pad2 & 0xf000) != 0) f_06016fbc(0x48);
        int v = G<byte>(kOptions + 7) & 0xf0;
        if ((pad2 & 0x1000) != 0 && (v -= 0x10) == -0x10) v = 0x30;
        if ((pad2 & 0x2000) != 0 && (v += 0x10) == 0x40) v = 0;
        G<byte>(kOptions + 7) = byte((G<byte>(kOptions + 7) & 0xf) + v);
    }
    f_06034280();
    if ((pad & 0xf00) != 0) {
        f_06016fbc(0x49);
        G<uint>(0x060a8c30) = 15;
        set_state(3, 0);
        set_state(0, 10);
    }
    set_state(2, state(2) + 1);
}

// 0x0603379a: Options step 7, the key config slides in (0x060A8C34 by +16 a frame, 0x0603382a; while 0x060A8C30
// counts down 0x060AA87A moves by +10); at 0: row 7, the fade-in from 31 (0x060A8C28, 0x25F80108), step 9.
void f_0603379a(uint) {
    const std::uint32_t n = G<uint>(0x060a8c30) - 1;
    if (n != 0) {
        G<uint>(0x060a8c30) = n;
        G<short>(0x060aa87a) = short(G<short>(0x060aa87a) + 10);
    }
    const int pos = G<int>(0x060a8c34) + 16;
    G<int>(0x060a8c34) = pos;
    f_0603382a(pos);
    if (pos >= 0) {
        set_state(0, 9);
        set_state(1, 7);
        G<int>(0x060a8c28) = 31;
        G<undefined2>(0x25f80108) = 31;
    }
}

// 0x060337da: Options step 8, the key config slides out (0x060A8C34 by -16 a frame, 0x0603382a; while 0x060A8C30
// counts down 0x060AA87A moves by -10); past -0x100: the panel at -0x2C0, its area cleared (0x25E30600, 44 x 23
// cells), the option names, row 7, the options' layout slides in (step 5, +4 = the sub-screen).
void f_060337da(uint) {
    const std::uint32_t n = G<uint>(0x060a8c30) - 1;
    if (n != 0) {
        G<uint>(0x060a8c30) = n;
        G<short>(0x060aa87a) = short(G<short>(0x060aa87a) - 10);
    }
    const int pos = G<int>(0x060a8c34) - 16;
    G<int>(0x060a8c34) = pos;
    f_0603382a(pos);
    if (-0x100 >= pos) {
        G<int>(0x060a8c34) = -0x2c0;
        f_0601d9a6(0, 0x25e30600, 0x002c0017);
        f_06033ecc();
        set_state(1, 7);
        set_state(4, state(3));
        set_state(0, 5);
    }
}

// 0x0603382a: the key config's 21 line scroll rows (longwords down from 0x25E7FE70) at X integer part `pos` (r2).
void f_0603382a(int pos) {
    std::uint32_t p = 0x25e7fe70;
    for (int n = 21; n != 0; --n) {
        p -= 4;
        G<uint>(p) = std::uint32_t(pos) << 16;
    }
}

// 0x06033894: Options step 9, the key config fades in: the layout pictures (0x060342f4); 0x060A8C28 by -4 a frame
// (to 0x25F80108 << 8); below 0 it is 0 and the key config runs (step 6).
void f_06033894(uint) {
    f_060342f4();
    int v = G<int>(0x060a8c28) - 4;
    if (v < 0) {
        set_state(0, 6);
        v = 0;
    }
    G<int>(0x060a8c28) = v;
    G<undefined2>(0x25f80108) = undefined2(v << 8);
}

// 0x060338c4: Options step 10, the key config fades out: 0x060A8C28 by +4 a frame (to 0x25F80108 << 8); at 32 it
// is 0, the pictures' areas cleared (0x25E38420 27 x 20, 0x25E3CD04 14 x 18) and the panel slides out (step 8).
void f_060338c4(uint) {
    int v = G<int>(0x060a8c28) + 4;
    if (v == 32) {
        set_state(0, 8);
        f_0601d986(0, P<undefined2>(0x25e38420), 0x001b0014);
        f_0601d986(0, P<undefined2>(0x25e3cd04), 0x000e0012);
        v = 0;
    }
    G<int>(0x060a8c28) = v;
    G<undefined2>(0x25f80108) = undefined2(v << 8);
}

// 0x06033970: set up the Options screen (menu choice 5): the list at 0x06033908 (0x0602d2b8, 0x0602d330) from
// OPTION.DAT (sources biased by 0x038A3800, kept in 0x060A8CC8) when booted from the disc; the palette (0x060EE800,
// 0x18 longwords); the bitmap scroll registers; the panel cleared (0x25E30500 44 x 23, 0x25E30480 12 x 1); row 0
// and its highlights (0x06033e7c).
void f_06033970() {
    f_060183d4();
    std::uint32_t b = 0;
    if ((G<byte>(0x060aa803) & 0x10) != 0) {
        f_0600f550(0x060339a4);
        b = 0x038a3800u;
    }
    f_0602d330(f_0602d2b8(0x06033908, b), b);
    G<uint>(0x060a8cc8) = b;
    f_0601d694(P<undefined4>(0x02845230 + b), P<undefined4>(0x060ee800), 0x18);
    G<uint>(0x25f800a0) = 0x12f3ff00u;
    G<uint>(0x25f800a4) = 0x12f3ff00u;
    f_0601d9a6(0, 0x25e30500, 0x002c0017);
    f_0601d9a6(0, 0x25e30480, 0x000c0001);
    set_state(1, 0);
    f_06033e7c();
}

// 0x06033a60: the sound test's music (row 6): the stream and sound stopped and the queues sent; the entry of
// 0x06042A46 in the table at 0x06033B38 (two bytes: a sound set plus 1, a CD track): with a set, that set (kept in
// +12) is loaded with request 1 (0x060173ac); else the CD track plays (0x0600f756 mode 15, 0x06016fa4(-64)).
void f_06033a60() {
    f_06017080();
    f_06016f10(1);
    f_060175a4();
    G<byte>(0x060aaa24) = 0;
    G<byte>(0x060aaa14) = 0;
    const std::uint32_t entry = 0x06033b38 + std::uint32_t(G<std::int8_t>(kOptions + 14)) * 2;
    const int set = G<std::int8_t>(entry);
    if (set <= 0) {
        f_0600f756(G<std::int8_t>(entry + 1), 15);
        f_06016fa4(undefined1(-64));
        return;
    }
    set_state(12, set - 1);
    f_06017080();
    G<byte>(0x060aa80d) = 1;
    f_060173ac(set - 1, 1);
    G<byte>(0x060aa80d) = 1;
    G<undefined2>(0x060aaa24) = 0;
    f_060175a4();
}

// 0x06033b52: the sound test's sound (row 7): the stream and sound stopped; the entry of 0x06042A47 in the table at
// 0x06033C34 (two bytes: a sound set, a sound request): a set other than the loaded one (+12) is loaded (0x060173ac),
// a negative one is a course's race set (course = set + 2 to 0x060AA87E, 0x06017418); then the request.
void f_06033b52() {
    f_06017080();
    f_06016f10(1);
    const std::uint32_t entry = 0x06033c34 + std::uint32_t(G<std::int8_t>(kOptions + 15)) * 2;
    const int set = G<std::int8_t>(entry);
    if (set != state(12)) {
        set_state(12, set);
        if (set >= 0) {
            G<byte>(0x060aa80d) = 1;
            f_060173ac(set, 0);
            G<byte>(0x060aa80d) = 1;
            G<undefined2>(0x060aaa24) = 0;
            f_060175a4();
        } else {
            G<short>(0x060aa87e) = short(set + 2);
            G<byte>(0x060aa80a) = 0;
            G<byte>(0x060aa811) = 0;
            G<byte>(0x060aa810) = 0;
            f_06017418();
        }
    }
    f_06016fbc(G<undefined1>(entry + 1));
}

// 0x06033c5e: the sound test's stream (row 8): sound stopped; unless loaded (+12 = -9) sound set 1 (0x060173ac);
// +12 = -9; the stream of 0x06042A48 (table at 0x06033CF8) requested at 0x060AAA45, then one field (0x060051fc).
void f_06033c5e() {
    f_06016f10(1);
    f_06017080();
    if (state(12) != -9) {
        G<byte>(0x060aa80d) = 1;
        f_060173ac(1, 0);
        G<byte>(0x060aa80d) = 1;
        G<undefined2>(0x060aaa24) = 0;
    }
    set_state(12, -9);
    f_06016f10(1);
    G<byte>(0x060aaa45) = G<byte>(0x06033cf8 + std::uint32_t(G<std::int8_t>(kOptions + 16)));
    f_060051fc();
}

// 0x06033e7c: the six row highlights (list at 0x06033D04: source, destination; 0x0601d938): the selected row's
// (table at 0x06033EC0 by row) with 0x4000 (0x7000 for the last), the others 0x2000.
void f_06033e7c() {
    std::uint32_t p = 0x06033d04;
    const int mark = G<std::int8_t>(0x06033ec0 + std::uint32_t(state(1)));
    for (int n = 6; n != 0; --n, p += 8) {
        std::uint32_t add = 0x2000;
        if (mark == n) add = n > 1 ? 0x4000u : 0x7000u;
        f_0601d938(G<uint>(p) + bias(), G<uint>(p + 4), add);
    }
}

// 0x06033ecc: the option names (list at 0x06033D34): per row (0 to 7) its title (0x200000; the selected row's
// 0x400000, 0x700000 for rows 6 and 7), then its values (a count, then source and destination each): 0x300000, the
// saved one (0x06042A38 + row) 0x400000, 0x700000 on the selected row (0x0601d964).
void f_06033ecc() {
    std::uint32_t p = 0x06033d34;
    const int selected = state(1);
    for (int n = 8; n != 0; --n) {
        const int row = 8 - n;
        std::uint32_t add = 0x200000;
        if (row == selected) add = n > 2 ? 0x400000u : 0x700000u;
        f_0601d964(G<uint>(p) + bias(), G<uint>(p + 4), add);
        const int count = G<int>(p + 8);
        p += 12;
        if (count <= 0) continue;
        const int saved = G<std::int8_t>(kOptions + std::uint32_t(row));
        for (int k = count; k != 0; --k, p += 8) {
            std::uint32_t a = 0x300000;
            if (count - k == saved) a = row == selected ? 0x700000u : 0x400000u;
            f_0601d964(G<uint>(p) + bias(), G<uint>(p + 4), a);
        }
    }
}

// 0x06033f4c: the sound test's names (list at 0x06034094; values at 0x06042A40 + row). Rows 0 and 1 as the option
// names: the title (0x200000, 0x400000 selected), then each value (0x300000; the set one 0x400000, 0x700000 on the
// selected row; 0x0601d964). Rows 2 to 10 (the last a heading, lit while row 2 to 5 is selected): the title
// (0x200000; selected 0x400000, rows 9 and 10 0x700000), then one map position and a text per value, of which the
// set one is written (0x0603436c; 0x200000, 0x400000 when it equals row - 2 on rows 2 to 5, 0x700000 selected).
// While course 3 is locked (bit 1 of 0x06040062) row 5 is not written and rows 6 to 9 sit two lines (0x200) higher.
void f_06033f4c() {
    std::uint32_t p = 0x06034094;
    const int selected = state(1);
    for (int n = 2; n != 0; --n) {
        const int row = 2 - n;
        f_0601d964(G<uint>(p) + bias(), G<uint>(p + 4), row == selected ? 0x400000u : 0x200000u);
        const int count = G<int>(p + 8);
        p += 12;
        if (count <= 0) continue;
        const int set = G<std::int8_t>(kOptions + 8 + std::uint32_t(row));
        for (int k = count; k != 0; --k, p += 8) {
            std::uint32_t a = 0x300000;
            if (count - k == set) a = row == selected ? 0x700000u : 0x400000u;
            f_0601d964(G<uint>(p) + bias(), G<uint>(p + 4), a);
        }
    }
    for (int n = 9; n != 0; --n) {
        const int row = 11 - n;
        const bool locked = (G<byte>(0x06040062) & 2) == 0;
        const bool hidden = locked && n == 6;
        const std::uint32_t up = locked && n < 6 && n != 1 ? 0x200u : 0u;
        std::uint32_t a = 0x200000;
        if (n == 1 && std::uint32_t(selected - 2) <= 3)
            a = 0x400000;
        else if (selected == row)
            a = n > 2 ? 0x400000u : 0x700000u;
        if (!hidden) f_0601d964(G<uint>(p) + bias(), G<uint>(p + 4) - up, a);
        const int count = G<int>(p + 8);
        p += 12;
        if (count <= 0) continue;
        const std::uint32_t at = G<uint>(p);
        p += 4;
        for (int k = count; k != 0; --k, p += 4) {
            const int set = G<std::int8_t>(kOptions + 8 + std::uint32_t(row));
            if (count - k != set) continue;
            std::uint32_t c = 0x200000;
            if (set == row - 2 && n > 5) c = 0x400000;
            if (selected == row) c = 0x700000;
            if (!hidden) f_0603436c(at - up, G<uint>(p), c);
        }
    }
}

}  // namespace stratos::game
