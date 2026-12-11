// Ported functions at 0x0602A000-0x0602AFFF: the 2P select's slides, sprite handlers and panels.
#include "game/battle_menu.h"
#include "game/functions.h"

namespace stratos::game {

namespace {
// The name-block bias of the 2P select's lists: 0xFD9D5C20 when they came from the disc (bit 4 of 0x060AA803).
std::uint32_t battle_bias() { return (G<byte>(0x060aa803) & 0x10) != 0 ? 0xfd9d5c20u : 0u; }
}  // namespace

// 0x0602a258: 2P handler, the players' panels slide back in (the reverse of 0x06029f9e): going on the course sprites
// (0x060A8834 right to -0x80, 0x060A8830 left to 0), going back the car sprites (0x060A8858 / 0x060A8838 right,
// 0x060A885C / 0x060A8840 left); the preview offsets; line 9 up to 0; the rows of 0x25E7FC00 from line 14 down by
// minus the step (+2 a row) to 0 and of 0x25E7FE00 from line 12 up (-1 a row) to 0. Done: the course (0x06029414)
// going on, else player 1's cars (0x06028bb0, or 0x06028e84 for the extra car) and after B player 2's (0x06028d18 /
// 0x06028ffa). The rows grow (to 5).
void f_0602a258() {
    const int step = G<short>(0x060a88cc);
    if (G<short>(0x060a88de) > 0) {
        f_06026848(step, 0x060a8834, -0x80);
        f_0602686e(-step, 0x060a8830, 0);
    } else {
        f_06026848(step, 0x060a8858, -0xa0);
        f_06026848(step, 0x060a8838, -0x81);
        f_0602686e(-step, 0x060a885c, 8);
        f_0602686e(-step, 0x060a8840, 0x27);
    }
    f_06026848(step, 0x060a882c, -0x4b);
    f_0602686e(-step, 0x060a883c, 0x50);
    battle_slide_pair(f_060267c6, 9, step, 0);
    const int rows = G<short>(0x060a88b2);
    battle_slide_rows(f_06026818, 14, -step, 2, 0, rows);
    const MenuSlide s = battle_slide_rows(f_060267c6, 12, step, -1, 0, rows);
    if (s.done) {
        const short act = G<short>(0x060a88de);
        if (act == 1) G<uint>(0x060a8800) = 0x06029414u;
        else G<uint>(0x060a8800) = G<std::int8_t>(0x0604002d) == 0 ? 0x06028bb0u : 0x06028e84u;
        if (act == -1) G<uint>(0x060a8804) = G<std::int8_t>(0x0604002e) == 0 ? 0x06028d18u : 0x06028ffau;
    }
    battle_slide_grow(s, true, 5, 5, 0x060a88b2, 0x060a88cc);
}

// 0x0602a39c: 2P handler, the course panel slides out: line 9 down by the step to -0xF0, the rows from line 12 down
// (+2 a row) to -0xA0. Done: the handicap (step 5, from 0x0604003A) going on, else the course (step 4, 0x06040039),
// its panel (0x0602b1cc, 0x0602ab9c), the step negated, one row, then the slide in (0x0602a4ea). Else the rows grow
// (from 5 back to 4).
void f_0602a39c() {
    const int step = G<short>(0x060a88cc);
    battle_slide_pair(f_06026808, 9, step, -0xf0);
    const MenuSlide s = battle_slide_rows(f_06026808, 12, step, 2, -0xa0, G<short>(0x060a88b2));
    if (!s.done) {
        battle_slide_grow(s, false, 5, 4, 0x060a88b2, 0x060a88cc);
        return;
    }
    if (G<short>(0x060a88de) == 1) {
        G<undefined2>(0x060a88da) = 5;
        G<short>(0x060a88a4) = G<std::int8_t>(0x0604003a).get();
    } else {
        G<undefined2>(0x060a88da) = 4;
        G<short>(0x060a88a4) = G<std::int8_t>(0x06040039).get();
        G<short>(0x060aa87e) = G<short>(0x060a88a4).get();
    }
    G<undefined2>(0x060a88a6) = 0;
    f_0602b1cc();
    f_0602ab9c();
    G<uint>(0x060a8800) = 0x0602a4eau;
    G<short>(0x060a88cc) = short(-G<short>(0x060a88cc));
    G<undefined2>(0x060a88b2) = 1;
}

// 0x0602a4ea: 2P handler, the course panel slides in: line 9 up by the step to 0, the rows from line 12 up (-1 a row)
// to 0. Done: the handicap (0x060294a8) going on, else the course (0x06029414); the action cleared. The rows grow.
void f_0602a4ea() {
    const int step = G<short>(0x060a88cc);
    battle_slide_pair(f_060267c6, 9, step, 0);
    const MenuSlide s = battle_slide_rows(f_060267c6, 12, step, -1, 0, G<short>(0x060a88b2));
    if (s.done) {
        G<uint>(0x060a8800) = G<short>(0x060a88de) == 1 ? 0x060294a8u : 0x06029414u;
        G<undefined2>(0x060a88de) = 0;
    }
    battle_slide_grow(s, true, 5, 4, 0x060a88b2, 0x060a88cc);
}

namespace {
// The later panels' slides: 0x060A88B2 rows of `width` line scroll entries from line 12 (+`width` a row), moved by
// `step` (changed by `delta` a row) to `limit`, once each; `done` / `reached` as battle_slide_rows.
MenuSlide wide_rows(LineMove move, int width, int step, int delta, int limit) {
    MenuSlide s;
    int line = 12;
    for (int rows = G<short>(0x060a88b2); rows != 0; --rows, line += width, step += delta) {
        s.done = move(line, width, step, limit);
        if (s.done) s.reached = true;
    }
    return s;
}

// The end of a slide out: the next handler, the step negated, one row.
void slide_out_done(std::uint32_t next) {
    G<uint>(0x060a8800) = next;
    G<short>(0x060a88cc) = short(-G<short>(0x060a88cc));
    G<undefined2>(0x060a88b2) = 1;
}
}  // namespace

// 0x0602a566: 2P handler, the handicap panel slides out: line 9 down by the step to -0xF0 (once), rows of 2 entries
// going on (else 3) from line 12 down (+2 a row) to -0xA0. Done: going on the head start (step 6, row 0; lines 10 and
// 24-20 of the line scroll set to -0xA0), else the handicap (step 5, 0x0604003A); the panel (0x0602b240; after B also
// 0x0602ab9c); then the slide in (0x0602a668). Else the rows grow (to 5).
void f_0602a566() {
    f_06026808(9, 2, G<short>(0x060a88cc), -0xf0);
    const int width = G<short>(0x060a88de) == 1 ? 2 : 3;
    const MenuSlide s = wide_rows(f_06026808, width, G<short>(0x060a88cc), 2, -0xa0);
    if (!s.done) {
        battle_slide_grow(s, false, 5, 5, 0x060a88b2, 0x060a88cc);
        return;
    }
    if (G<short>(0x060a88de) == 1) {
        f_060267a8(10, 1, 0xff60);
        f_060267a8(24, 5, 0xff60);
        G<undefined2>(0x060a88da) = 6;
        G<undefined2>(0x060a88a4) = 0;
    } else {
        G<undefined2>(0x060a88da) = 5;
        G<short>(0x060a88a4) = G<std::int8_t>(0x0604003a).get();
    }
    G<undefined2>(0x060a88a6) = 0;
    f_0602b240();
    if (G<short>(0x060a88de) == -1) f_0602ab9c();
    slide_out_done(0x0602a668);
}

// 0x0602a668: 2P handler, the panel slides in: line 9 up by the step to 0 (once), rows of 3 entries going on (else 2)
// from line 12 up (-1 a row) to 0. Done: the head start (0x06029600) going on, else the handicap (0x060294a8); the
// action cleared. The rows grow (to 5).
void f_0602a668() {
    f_060267c6(9, 2, G<short>(0x060a88cc), 0);
    const int width = G<short>(0x060a88de) == 1 ? 3 : 2;
    const MenuSlide s = wide_rows(f_060267c6, width, G<short>(0x060a88cc), -1, 0);
    if (s.done) {
        G<uint>(0x060a8800) = G<short>(0x060a88de) == 1 ? 0x06029600u : 0x060294a8u;
        G<undefined2>(0x060a88de) = 0;
    }
    battle_slide_grow(s, true, 5, 5, 0x060a88b2, 0x060a88cc);
}

// 0x0602a6e0: 2P handler, the head start panel slides out (as 0x0602a566, rows of 3 going on, else 2). Done: going
// on the last choice (step 7, from 0x0604003C), else the head start (step 6, row 0); the panel (0x0602b2ca; going on
// also 0x0602ab9c); then the slide in (0x0602a794).
void f_0602a6e0() {
    f_06026808(9, 2, G<short>(0x060a88cc), -0xf0);
    const int width = G<short>(0x060a88de) == 1 ? 3 : 2;
    const MenuSlide s = wide_rows(f_06026808, width, G<short>(0x060a88cc), 2, -0xa0);
    if (!s.done) {
        battle_slide_grow(s, false, 5, 5, 0x060a88b2, 0x060a88cc);
        return;
    }
    if (G<short>(0x060a88de) == 1) {
        G<undefined2>(0x060a88da) = 7;
        G<short>(0x060a88a4) = G<std::int8_t>(0x0604003c).get();
    } else {
        G<undefined2>(0x060a88da) = 6;
        G<undefined2>(0x060a88a4) = 0;
    }
    G<undefined2>(0x060a88a6) = 0;
    f_0602b2ca();
    if (G<short>(0x060a88de) == 1) f_0602ab9c();
    slide_out_done(0x0602a794);
}

// 0x0602a794: 2P handler, the panel slides in (as 0x0602a668, rows of 2 going on, else 3). Done: the last choice
// (0x060296b6) going on, else the head start (0x06029600); the action cleared.
void f_0602a794() {
    f_060267c6(9, 2, G<short>(0x060a88cc), 0);
    const int width = G<short>(0x060a88de) == 1 ? 2 : 3;
    const MenuSlide s = wide_rows(f_060267c6, width, G<short>(0x060a88cc), -1, 0);
    if (s.done) {
        G<uint>(0x060a8800) = G<short>(0x060a88de) == 1 ? 0x060296b6u : 0x06029600u;
        G<undefined2>(0x060a88de) = 0;
    }
    battle_slide_grow(s, true, 5, 5, 0x060a88b2, 0x060a88cc);
}

// 0x0602a862: sprite handler, the course sprite (0x060A8834) slides left by 0x19 to X -0xA0; then it jumps to X
// -0x148 and comes back (0x0602a886).
void f_0602a862() {
    if (!f_0602686e(-0x19, 0x060a8834, -0xa0)) return;
    G<uint>(0x060a8808) = 0x0602a886u;
    G<uint>(0x060a8834) = 0xfeb80049u;
}

// 0x0602a886: sprite handler, the course sprite slides right by 0x19 to X -0x80; then one slide fewer pending.
void f_0602a886() {
    if (!f_06026848(0x19, 0x060a8834, -0x80)) return;
    const short n = short(G<short>(0x060a88e4) - 1);
    G<short>(0x060a88e4) = n;
    if (n != 0) G<uint>(0x060a8808) = 0x0602a886u;
}

// 0x0602a8b0: sprite handler, the handicap sprite (0x060A8844) slides left by 0x19 to X -0xA0; then it jumps to X
// -0x148 and comes back (0x0602a8d4).
void f_0602a8b0() {
    if (!f_0602686e(-0x19, 0x060a8844, -0xa0)) return;
    G<uint>(0x060a8808) = 0x0602a8d4u;
    G<uint>(0x060a8844) = 0xfeb80059u;
}

// 0x0602a8d4: sprite handler, the handicap sprite slides right by 0x19 to X -0x80; then one slide fewer pending (with
// more pending the course sprite's handler 0x0602a886 follows, as the SH-2 code has it).
void f_0602a8d4() {
    if (!f_06026848(0x19, 0x060a8844, -0x80)) return;
    const short n = short(G<short>(0x060a88e4) - 1);
    G<short>(0x060a88e4) = n;
    if (n != 0) G<uint>(0x060a8808) = 0x0602a886u;
}

// 0x0602a8fe: player 1's extra car settings: 0x060AA811 = 1; the car, gearbox and set-up bytes (0x060AA80A, 0x060AA809,
// 0x060AA817..0x060AA81B) from the extra car's record (0x06040064 + 8 x 0x06040030).
void f_0602a8fe() {
    G<byte>(0x060aa811) = 1;
    const std::uint32_t e = 0x06040064 + std::uint32_t(std::int32_t(G<std::int8_t>(0x06040030))) * 8;
    G<byte>(0x060aa80a) = G<byte>(e + 6).get();
    G<byte>(0x060aa809) = G<byte>(e + 5).get();
    G<byte>(0x060aa817) = G<byte>(e + 1).get();
    G<byte>(0x060aa818) = G<byte>(e + 2).get();
    G<byte>(0x060aa819) = G<byte>(e + 3).get();
    G<byte>(0x060aa81a) = G<byte>(e + 4).get();
    G<byte>(0x060aa81b) = G<byte>(e + 7).get();
}

// 0x0602a9a0: player 2's extra car settings: 0x060AA816 = 1; 0x060AA813, 0x060AA812, 0x060AA81C..0x060AA820 from the
// record of 0x06040032.
void f_0602a9a0() {
    G<byte>(0x060aa816) = 1;
    const std::uint32_t e = 0x06040064 + std::uint32_t(std::int32_t(G<std::int8_t>(0x06040032))) * 8;
    G<byte>(0x060aa813) = G<byte>(e + 6).get();
    G<byte>(0x060aa812) = G<byte>(e + 5).get();
    G<byte>(0x060aa81c) = G<byte>(e + 1).get();
    G<byte>(0x060aa81d) = G<byte>(e + 2).get();
    G<byte>(0x060aa81e) = G<byte>(e + 3).get();
    G<byte>(0x060aa81f) = G<byte>(e + 4).get();
    G<byte>(0x060aa820) = G<byte>(e + 7).get();
}

// 0x0602aa08: 2P handler that does nothing (player 2 once both are ready).
void f_0602aa08() {}

// 0x0602aa0c: the 2P select's screens (main menu choice 2): from the disc BT_2P.DAT (sources biased by 0xFD9D5C20,
// the copies by 0xFDA35000), else the four packed lists at 0x0602BAC8; the name blocks at 0x0602BB08; with the extra
// car (0x06024b7c) those at 0x0602BBB0; with an extra course (0x06024ba0) those at 0x0602BB78 (0x0602BB94 with the
// extra car too); the longword copies at 0x0602BBCC; the name blocks and copies at 0x0602BC18.
void f_0602aa0c() {
    std::uint32_t names = 0, copies = 0;
    if ((G<byte>(0x060aa803) & 0x10) != 0) {
        f_0600f354(P<char>(0x0602aafc));
        names = 0xfd9d5c20u;
        copies = 0xfda35000u;
    } else {
        std::uint32_t list = 0x0602bac8;
        for (int i = 0; i < 4; ++i) list = f_060227c8(list, 0);
    }
    f_060227e4(0x0602bb08, names);
    const bool car = f_06024b7c();
    if (car) f_060227e4(0x0602bbb0, names);
    if (f_06024ba0()) f_060227e4(car ? 0x0602bb94u : 0x0602bb78u, names);
    f_06022832(0x0602bbcc, copies);
    f_06022832(f_060227e4(0x0602bc18, names), names);
}

// 0x0602ab06: the 2P select's car names: the panel cleared (0x25E38686, 19 x 15), the 32-bit name blocks at 0x0602BC38;
// with the extra car those at 0x0602BC74; with an extra course those at 0x0602BC54 (0x0602BC64 with the extra car).
void f_0602ab06() {
    const std::uint32_t bias = battle_bias();
    f_0601d986(0, P<undefined2>(0x25e38686), 0x0013000f);
    f_06022816(0x0602bc38, bias);
    const bool car = f_06024b7c();
    if (car) f_06022816(0x0602bc74, bias);
    if (f_06024ba0()) f_06022816(car ? 0x0602bc64u : 0x0602bc54u, bias);
}

// 0x0602ab9c: player 1's highlighted lines for the step 0x060A88DA (the car list counts as 2 with the extra car; steps
// above 3 one less): the lists (tables at 0x0602ACCC and 0x0602ACB0 by step), each moved on by the offset (16-bit,
// table at 0x0602ACF0 for step 1, else 0x0602ACE8) of the old row 0x060A88A6 and the row 0x060A88A4; 32-bit names
// (0x06022816) up to step 3, 16-bit (0x060227e4) after.
void f_0602ab9c() {
    int step = G<short>(0x060a88da);
    if (step == 0 && G<std::int8_t>(0x060a88fc) == 1) step = 2;
    if (step > 3) --step;
    const std::uint32_t first = G<uint>(0x0602acb0 + std::uint32_t(step) * 4);
    const std::uint32_t second = G<uint>(0x0602accc + std::uint32_t(step) * 4);
    const std::uint32_t offsets = G<short>(0x060a88da) == 1 ? 0x0602acf0u : 0x0602ace8u;
    const std::int32_t row = G<short>(offsets + std::uint32_t(std::int32_t(G<short>(0x060a88a4))) * 2);
    const std::int32_t old = G<short>(offsets + std::uint32_t(std::int32_t(G<short>(0x060a88a6))) * 2);
    const auto show = [](std::uint32_t list) {
        if (G<short>(0x060a88da) > 3) f_060227e4(list, battle_bias());
        else f_06022816(list, battle_bias());
    };
    show(second + std::uint32_t(old));
    show(first + std::uint32_t(row));
}

// 0x0602acf8: player 2's highlighted lines for the step 0x060A88DC (none once ready, step 3; the car list counts as 2
// with the extra car): the lists (tables at 0x0602ADA0 and 0x0602AD94), the offsets (0x0602ADB4 for step 1, else
// 0x0602ADAC) of the old row 0x060A88AA and the row 0x060A88A8, 16-bit names (0x060227e4).
void f_0602acf8() {
    const std::uint32_t bias = battle_bias();
    int step = G<short>(0x060a88dc);
    if (step == 3) return;
    if (step == 0 && G<std::int8_t>(0x060a88fc) == 1) step = 2;
    const std::uint32_t first = G<uint>(0x0602ad94 + std::uint32_t(step) * 4);
    const std::uint32_t second = G<uint>(0x0602ada0 + std::uint32_t(step) * 4);
    const std::uint32_t offsets = G<short>(0x060a88dc) == 1 ? 0x0602adb4u : 0x0602adacu;
    const std::int32_t row = G<short>(offsets + std::uint32_t(std::int32_t(G<short>(0x060a88a8))) * 2);
    const std::int32_t old = G<short>(offsets + std::uint32_t(std::int32_t(G<short>(0x060a88aa))) * 2);
    f_060227e4(second + std::uint32_t(old), bias);
    f_060227e4(first + std::uint32_t(row), bias);
}

namespace {
// A player's gearbox name block: the list `base` moved on by the gearbox offset (table at 0x0602AE34 by the gearbox
// `gear`) and the car offset (table at 0x0602AE2C by the car `car`), one 16-bit name block (0x06022800; biased by
// 0xFDA35000 from the disc).
void gearbox_names(std::uint32_t gear, std::uint32_t car, std::uint32_t base) {
    const std::int32_t g = G<short>(0x0602ae34 + std::uint32_t(std::int32_t(G<short>(gear))) * 2);
    const std::int32_t c = G<short>(0x0602ae2c + std::uint32_t(std::int32_t(G<short>(car))) * 2);
    const std::uint32_t bias = (G<byte>(0x060aa803) & 0x10) != 0 ? 0xfda35000u : 0u;
    f_06022800(base + std::uint32_t(c + g), bias);
}
}  // namespace

// 0x0602adbc: player 1's gearbox panel (0x060A88AC by the car 0x060A88A4, at 0x0602BE44).
void f_0602adbc() { gearbox_names(0x060a88ac, 0x060a88a4, 0x0602be44); }

// 0x0602add4: player 2's gearbox panel (0x060A88AE by the car 0x060A88A8, at 0x0602BE8C).
void f_0602add4() { gearbox_names(0x060a88ae, 0x060a88a8, 0x0602be8c); }

// 0x0602ae38: player 1's panel for the extra cars: cleared (0x25E2ED18, 12 x 8, 0x0601d9a6); the 32-bit name blocks
// at 0x0602BED4 going on (0x060A88DE = 1, then the list 0x0602b60a), else the car list (0x0602BF38, 0x0602BF60 with
// the extra car; then 0x0602b506).
void f_0602ae38() {
    f_0601d9a6(0, 0x25e2ed18, 0x000c0008);
    const std::uint32_t bias = battle_bias();
    const bool on = G<short>(0x060a88de) == 1;
    f_06022816(on ? 0x0602bed4u : f_06024b7c() ? 0x0602bf60u : 0x0602bf38u, bias);
    if (G<short>(0x060a88de) == 1) f_0602b60a();
    else f_0602b506();
}

// 0x0602aecc: player 2's panel for the extra cars: cleared (0x25E386B6, 12 x 8, 0x0601d986); the 16-bit name blocks
// at 0x0602BF94 going on (0x060A88E0 = 1, then 0x0602b65c), else the car list (0x0602BFF8, 0x0602C020 with the extra
// car; then 0x0602b5be).
void f_0602aecc() {
    f_0601d986(0, P<undefined2>(0x25e386b6), 0x000c0008);
    const std::uint32_t bias = battle_bias();
    const bool on = G<short>(0x060a88e0) == 1;
    f_060227e4(on ? 0x0602bf94u : f_06024b7c() ? 0x0602c020u : 0x0602bff8u, bias);
    if (G<short>(0x060a88e0) == 1) f_0602b65c();
    else f_0602b5be();
}

// 0x0602af64: clear player 1's car panel (0x25E2ED18, 15 x 8, 0x0601d9a6).
void f_0602af64() { f_0601d9a6(0, 0x25e2ed18, 0x000f0008); }

// 0x0602af78: clear player 2's car panel (0x25E386B6, 15 x 8, 0x0601d986).
void f_0602af78() { f_0601d986(0, P<undefined2>(0x25e386b6), 0x000f0008); }

// 0x0602af8c: player 1's car list again (32-bit name blocks): the cars (0x0602BF38, 0x0602BF60 with the extra car)
// at step 0, else the extra cars (0x0602BED4).
void f_0602af8c() {
    const std::uint32_t list = G<short>(0x060a88da) != 0         ? 0x0602bed4u
                               : G<std::int8_t>(0x060a88fc) == 0 ? 0x0602bf38u
                                                                 : 0x0602bf60u;
    f_06022816(list, battle_bias());
}

// 0x0602aff6: player 2's car list again (16-bit name blocks): the cars (0x0602BFF8, 0x0602C020 with the extra car)
// at step 0, else the extra cars (0x0602BF94).
void f_0602aff6() {
    const std::uint32_t list = G<short>(0x060a88dc) != 0         ? 0x0602bf94u
                               : G<std::int8_t>(0x060a88fc) == 0 ? 0x0602bff8u
                                                                 : 0x0602c020u;
    f_060227e4(list, battle_bias());
}

}  // namespace stratos::game
