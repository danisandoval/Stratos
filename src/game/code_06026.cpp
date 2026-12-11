// Ported functions at 0x06026000-0x06026FFF.
#include "game/functions.h"
#include "game/hw.h"
#include "game/menu_slide.h"

namespace stratos::game {

// 0x0602608c: clear the Time Attack's course record panel (0x25E38AE8, 9 x 4 cells).
void f_0602608c() { f_0601d986(0, P<undefined2>(0x25e38ae8), 0x00090004); }

// 0x060260b4: with no Car Settings record (0x06024ba0), clear the Tuned CAR's name row (0x25E3893E with the Stratos
// unlocked, else 0x25E3883E; 13 x 3 cells).
void f_060260b4() {
    if (f_06024ba0()) return;
    f_0601d986(0, P<undefined2>(f_06024b7c() ? 0x25e3893eu : 0x25e3883eu), 0x000d0003);
}

// 0x060260f6: clear the name rows past the Car Settings records in use (4 - 0x0604002A rows, from the list at
// 0x06026134; 13 x 3 cells each).
void f_060260f6() {
    f_06024ba0();
    std::uint32_t list = 0x06026134;
    for (int n = 4 - G<std::int8_t>(0x0604002a); n != 0; --n, list += 4)
        f_0601d986(0, P<undefined2>(G<uint>(list)), 0x000d0003);
}

// 0x06026144: unless bit 1 of 0x06040062 is set (0x06024b8e), clear the row at 0x25E3893E (13 x 3 cells).
void f_06026144() {
    if (f_06024b8e()) return;
    f_0601d986(0, P<undefined2>(0x25e3893e), 0x000d0003);
}

// 0x06026162: the Time Attack menu's course pictures: 0x060233ec, the scroll words 0x060AA864 / 0x060AA868 cleared;
// with bit 4 of 0x060AA803 clear, three entries of the list at 0x06026204 (0x060227c8, bias 0); then the list at
// 0x06026234: 0x06022816, 0x06022832, 0x06022816 with the bias 0xFDA44000 (bit 4 set; else 0), then 0x060227e4 and
// 0x06022832 with the bias 0xFDA38200 (else 0).
void f_06026162() {
    f_060233ec();
    G<short>(0x060aa864) = 0;
    G<short>(0x060aa868) = 0;
    std::uint32_t bias = 0, bias2 = 0;
    if ((G<byte>(0x060aa803) & 0x10) != 0) {
        bias = 0xfda44000u;
        bias2 = 0xfda38200u;
    } else {
        std::uint32_t list = 0x06026204;
        for (int i = 0; i < 3; ++i) list = f_060227c8(list, bias);
    }
    std::uint32_t list = 0x06026234;
    list = f_06022816(list, bias);
    list = f_06022832(list, bias);
    list = f_06022816(list, bias);
    list = f_060227e4(list, bias2);
    f_06022832(list, bias2);
}

// 0x060262a4: back into the Time Attack menu (scene, after its result 0x06032514; the next scene is the menus
// 0x0602425c). With 0x060A88EA clear (not from the result screen) first 0x06005310, 0x06004600, 0x06015e40,
// 0x060233ec and the press word cleared. Then 0x0601d6c8, 0x0601aba2, the menu set (0x0601add8), 0x060183d4, the
// preview car (0x060E5180: 0x06026510, 0x0602672c), VDP2 registers (BGON 0x1F, the priorities, the colour RAM
// offsets 0x404, 0x25F80050 from 0x06026500), the scroll words cleared, sound set 3 with request 71, 0x06017580,
// the menu screen (0x0602358c unless from the result screen, then 0x0602552c), 0x060A88EA = 0, the preview offsets
// 0x060A882C / 0x060A8858, a fade in (0x0602253c from 0xFF to 0 by -18), then once a frame 0x06018634, 0x060225dc,
// 0x06017580, the light (0x0601a750), the car (0x060266fc, turning by 0x80) and 0x06023cc0 until bit 1 of
// 0x060AA803 (set at once unless bit 5 is); then 0x060A88DE = 0.
void f_060262a4() {
    f_06005560();
    if (G<short>(0x060a88ea) == 0) {
        f_06005310();
        f_06004600();
        f_06015e40();
        f_060233ec();
        G<ushort>(0x060aa994) = 0;
    }
    f_0601d6c8();
    f_0601aba2();
    f_0601add8();
    f_060183d4();
    f_06026510();
    f_0602672c(0x060e5180);
    G<short>(0x25f80020) = 0x1f;
    G<short>(0x060aa8e6) = 0x1f;
    G<short>(0x25f800f8) = 0x406;
    G<short>(0x25f800fa) = 0x604;
    G<short>(0x25f800fc) = 2;
    G<short>(0x25f80038) = 0;
    for (std::uint32_t i = 0; i < 4; ++i) G<short>(0x25f800f0 + i * 2) = 0x404;
    for (std::uint32_t i = 0; i < 8; ++i) G<ushort>(0x25f80050 + i * 2) = G<ushort>(0x06026500 + i * 2).get();
    G<short>(0x060b9048) = 0xe0;
    for (const std::uint32_t a : {0x060aa864u, 0x060aa868u, 0x060aa870u, 0x060aa86cu, 0x060aa876u, 0x060aa874u,
                                  0x060aa87au, 0x060aa878u})
        G<short>(a) = 0;
    f_060173ac(3, 71);
    f_06017580();
    if (G<short>(0x060a88ea) == 0) f_0602358c();
    f_0602552c();
    G<short>(0x060a88ea) = 0;
    G<uint>(0x060a882c) = 0xffc40016u;
    G<uint>(0x060a8858) = 0xff80003cu;
    f_0602253c(0xff, 0, -18);
    f_0600553c();
    do {
        f_06018634();
        f_060225dc();
        f_06017580();
        if ((G<byte>(0x060aa803) & 0x20) == 0) G<byte>(0x060aa803) = byte(G<byte>(0x060aa803) | 2);
        f_0601a750(0xa000, 0, 0);
        f_060266fc(0x060e5180, 0x80, 0x060a882c);
        f_06023cc0();
        f_0601b284();
        f_0600521c(0x2e);
    } while ((G<byte>(0x060aa803) & 2) == 0);
    G<byte>(0x060aa803) = byte(G<byte>(0x060aa803) & 0xfd);
    G<short>(0x060a88de) = 0;
    G<uint>(0x060a001c) = 0x0602425cu;
}

// 0x06026510: reset the two menu cursor blocks at 0x060E5180 and 0x060E5580: +92 (byte) 0, +24 / +28 0, +32
// 0x78000, +12 0xF00 / 0xE00, +16 0 / 0x8000, +20 0.
undefined4 f_06026510() {
    const std::uint32_t blocks[2] = {0x060e5180, 0x060e5580};
    const std::uint32_t at12[2] = {0xf00, 0xe00}, at16[2] = {0, 0x8000};
    for (int i = 0; i < 2; ++i) {
        const std::uint32_t b = blocks[i];
        G<byte>(b + 92) = byte(0);
        G<uint>(b + 24) = 0;
        G<uint>(b + 28) = 0;
        G<uint>(b + 32) = 0x78000;
        G<uint>(b + 12) = at12[i];
        G<uint>(b + 16) = at16[i];
        G<uint>(b + 20) = 0;
    }
    return 0;
}

namespace {
// One preview car of the menu: turned by `turn` (+16), its screen offset at `pos` sliding with the menu's sprites
// (0x060A88CC while 0x060A88E8 is 1), drawn with the master's matrix (0x060104f4, kind 0).
void draw_menu_preview(std::uint32_t obj, int turn, std::uint32_t pos) {
    G<int>(obj + 16) = G<int>(obj + 16) + turn;
    if (G<short>(0x060a88e8) == 1) G<int>(pos) = G<int>(pos) - G<short>(0x060a88cc);
    f_060186e4(G<uint>(pos));
    f_060104f4(P<int>(0x060d1000), 0, obj);
}
}  // namespace

// 0x06026574: the menu's preview cars: player 1's (0x060E5180, turning by 0x80, offset 0x060A882C) here, then the
// slave's job 0x060265ba.
void f_06026574() {
    draw_menu_preview(0x060e5180, 0x80, 0x060a882c);
    f_06017b90(0x060265ba);
}

// 0x060265ba (slave job): purge the cache; player 2's preview car (0x060E5580, turning by -0x80, offset 0x060A883C),
// drawn only for choice 2.
void f_060265ba() {
    G<undefined1>(0xfffffe92) = 0x11;
    const std::uint32_t obj = 0x060e5580;
    G<int>(obj + 16) = G<int>(obj + 16) - 0x80;
    if (G<short>(0x060a88e8) == 1) G<int>(0x060a883c) = G<int>(0x060a883c) - G<short>(0x060a88cc);
    f_060186e4(G<uint>(0x060a883c));
    if (G<short>(0x060a88a4) == 2) f_060104f4(P<int>(0x060d1000), 0, obj);
}

// 0x060266fc: a preview car: `obj` (r14) turned by `turn` (r12) about Y (+16), the screen offset at `pos` (r13), drawn
// with this CPU's matrix (0x06018170; 0x060104f4, kind 0).
void f_060266fc(uint obj, int turn, uint pos) {
    G<int>(obj + 16) = G<int>(obj + 16) + turn;
    f_060186e4(G<uint>(pos));
    f_060104f4(P<int>(hw::on_slave() ? 0x060d1800u : 0x060d1000u), 0, obj);
}

// 0x0602672c: the preview object `obj` (r14) shows player 1's car: +92 = 0x060AA80A.
void f_0602672c(uint obj) { G<byte>(obj + 92) = G<byte>(0x060aa80a).get(); }

// 0x06026734: the preview object `obj` (r14) shows player 2's car: +92 = 0x060AA813.
void f_06026734(uint obj) { G<byte>(obj + 92) = G<byte>(0x060aa813).get(); }

// 0x0602674c: the 2P select's preview cars: player 1's (0x060E5180, turning by 0x80, offset 0x060A882C) here, then
// the slave's job 0x06026780.
void f_0602674c() {
    f_060266fc(0x060e5180, 0x80, 0x060a882c);
    f_06017b90(0x06026780);
}

// 0x06026780 (slave job): purge the cache; player 2's preview car (0x060E5580, turning by -0x80, offset 0x060A883C).
void f_06026780() {
    G<undefined1>(0xfffffe92) = 0x11;
    f_060266fc(0x060e5580, -0x80, 0x060a883c);
}

// 0x060267a8: the line scroll table at 0x25E7FE00: `count` (r6) entries from line `line` (r5) upwards get `value` (r7).
void f_060267a8(int line, int count, ushort value) {
    std::uint32_t p = 0x25e7fe00 + std::uint32_t(line) * 4;
    do {
        G<ushort>(p) = value;
        p -= 4;
    } while (--count != 0);
}

// 0x060267b4: as 0x060267a8 for the line scroll table at 0x25E7FC00.
void f_060267b4(int line, int count, ushort value) {
    std::uint32_t p = 0x25e7fc00 + std::uint32_t(line) * 4;
    do {
        G<ushort>(p) = value;
        p -= 4;
    } while (--count != 0);
}

namespace {
// The line scroll moves of 0x060267c6 / 0x06026808: `count` entries from line `line` upwards each move by `step`,
// stopped at `limit` (`up`: at or above it, else at or below it); whether the topmost one is at the limit.
bool move_lines(std::uint32_t table, int line, int count, int step, int limit, bool up) {
    std::uint32_t p = table + std::uint32_t(line) * 4;
    do {
        int v = G<short>(p) + step;
        if (up ? v >= limit : limit >= v) v = limit;
        G<short>(p) = short(v);
        p -= 4;
    } while (--count != 0);
    return G<short>(p + 4) == limit;
}
}  // namespace

// 0x060267c6: move the line scroll entries at 0x25E7FE00 up to `limit` (see move_lines).
bool f_060267c6(int line, int count, int step, int limit) {
    return move_lines(0x25e7fe00, line, count, step, limit, true);
}

// 0x06026808: move the line scroll entries at 0x25E7FE00 down to `limit` (see move_lines).
bool f_06026808(int line, int count, int step, int limit) {
    return move_lines(0x25e7fe00, line, count, step, limit, false);
}

// 0x060267d8: move the line scroll entries at 0x25E7FC00 up to `limit` (see move_lines).
bool f_060267d8(int line, int count, int step, int limit) {
    return move_lines(0x25e7fc00, line, count, step, limit, true);
}

// 0x06026818: move the line scroll entries at 0x25E7FC00 down to `limit` (see move_lines).
bool f_06026818(int line, int count, int step, int limit) {
    return move_lines(0x25e7fc00, line, count, step, limit, false);
}

// 0x06026848: move the sprite position at `pos` (r5; X in the high half) by `step` (r4); at or past `limit` (r3) it is
// set to the limit and the result is true.
bool f_06026848(int step, uint pos, int limit) {
    std::uint32_t v = G<uint>(pos) + (std::uint32_t(step) << 16);
    const bool done = std::int16_t(v >> 16) >= limit;
    if (done) v = std::uint32_t(std::int32_t(std::int16_t(v))) + (std::uint32_t(limit) << 16);
    G<uint>(pos) = v;
    return done;
}

// 0x0602686e: as 0x06026848 for a move down to `limit` (X at or below it).
bool f_0602686e(int step, uint pos, int limit) {
    std::uint32_t v = G<uint>(pos) + (std::uint32_t(step) << 16);
    const bool done = std::int16_t(v >> 16) <= limit;
    if (done) v = std::uint32_t(std::int32_t(std::int16_t(v))) + (std::uint32_t(limit) << 16);
    G<uint>(pos) = v;
    return done;
}

// 0x06026894: menu handler, the Car Settings start: next scene 0x0602425c (the scene's own exit replaces it),
// priorities, the light (0xA000 about X), the preview object (0x06023b48), the scroll 0x060B9048 = 0xE0, 0x25F8009A
// = 0x3200, 0x25F800A4 = 0x12F3FF00, line scroll lines 25-42 cleared; the scroll words and the screen's state
// cleared (row 0x060A88A4, page 0x060A88D8, ...; 0x060A88CC = -6, 0x060A88CE = 1, 0x060A88B6 = 14), the preview
// car's turn 0x060A8830 = 0x060A882C, 0x060A8850 = 0x460020; the pad repeat (0x0602d504), the palette block
// (0x0602806c) and the highlighted lines (0x060280e6). Next 0x06026b54.
void f_06026894() {
    G<uint>(0x060a001c) = 0x0602425cu;
    G<undefined2>(0x25f800f8) = 0x606;
    G<undefined2>(0x25f800fa) = 0x604;
    G<undefined2>(0x25f800fc) = 2;
    f_0601a750(0xa000, 0, 0);
    f_06023b48();
    G<undefined2>(0x060b9048) = 0xe0;
    G<undefined2>(0x25f8009a) = 0x3200;
    G<uint>(0x25f800a4) = 0x12f3ff00u;
    f_060267a8(25, 18, 0);
    for (std::uint32_t a : {0x060aa8b0u, 0x060aa8b2u, 0x060aa8b4u, 0x060aa8b6u, 0x060a88a4u, 0x060a88acu, 0x060a88a6u})
        G<undefined2>(a) = 0;
    G<undefined2>(0x060a88cc) = 0xfffa;
    G<undefined2>(0x060a88ce) = 1;
    G<undefined2>(0x060a88b6) = 14;
    for (std::uint32_t a : {0x060a88c0u, 0x060a88deu, 0x060a88d8u, 0x060a88eau}) G<undefined2>(a) = 0;
    G<byte>(0x060a88f1) = 0;
    G<byte>(0x060a88f2) = 0;
    G<byte>(0x0604002b) = 0;
    G<byte>(0x060aa80a) = 0;
    G<undefined2>(0x060a88e4) = 0;
    G<undefined2>(0x060a88aa) = 0;
    G<uint>(0x060a8830) = G<uint>(0x060a882c).get();
    G<uint>(0x060a8850) = 0x00460020u;
    f_0602d504();
    f_0602806c();
    f_060280e6();
    G<uint>(0x060a8800) = 0x06026b54u;
}

// 0x06026b54: menu handler, the Car Settings rows: the pad moves the row (0x06024a60, up / down); on a move
// (0x060A88C0) the old row to 0x060A88A6, the car choice (0x06022e7a over the records in use, 0x06024ba0) to
// 0x060A88F2 and the car 0x060AA80A (0x060A88F1, or the byte at 0x0604006A + 8 x (choice - 1)), shown (0x0602672c),
// the highlighted lines (0x060280e6) and sound 0x48. A confirm (0x060A88DE = 1) on row 0 opens page 1 (0x060A88D8 =
// 1, row 0x060A88F1 capped at 1, 0x06028460, sound 0x49, next 0x06026c8a); on another row sound 0x49 and next
// 0x06026f8e; a cancel sound 0x4D and next 0x06026f74.
void f_06026b54() {
    G<undefined2>(0x060a88de) = 0;
    f_06024a60(0);
    if (G<short>(0x060a88c0) != 0) {
        G<undefined2>(0x060a88a6) = G<undefined2>(0x060a88a4).get();
        f_06024ba0();
        const std::int32_t choice = f_06022e7a(0, std::int32_t(G<std::int8_t>(0x0604002a)), 0);
        G<byte>(0x060a88f2) = byte(choice);
        G<byte>(0x060aa80a) = choice == 0 ? G<byte>(0x060a88f1).get()
                                          : G<byte>(0x0604006a + std::uint32_t(choice - 1) * 8).get();
        f_0602672c(0x060e5180);
        f_060280e6();
        f_06016fbc(0x48);
    }
    const std::int32_t act = G<short>(0x060a88de);
    if (act == 0) return;
    if (act != 1) {
        f_06016fbc(0x4d);
        G<uint>(0x060a8800) = 0x06026f74u;
        return;
    }
    if (G<short>(0x060a88a4) != 0) {
        f_06016fbc(0x49);
        G<uint>(0x060a8800) = 0x06026f8eu;
        return;
    }
    G<undefined2>(0x060a88bc) = 0;
    G<undefined2>(0x060a88d8) = 1;
    G<undefined2>(0x060a88a6) = 0;
    const std::int32_t row = G<std::int8_t>(0x060a88f1);
    G<undefined2>(0x060a88a4) = undefined2(row > 1 ? 1 : row);
    f_06028460();
    f_06016fbc(0x49);
    G<uint>(0x060a8800) = 0x06026c8au;
}

// 0x06026a30: the Car Settings screen (menu choice 3, set up by 0x060276e0; scene). Each frame: the master's
// projection block, the handler (0x060A8800, first 0x06026894), the palette (0x0602808e), the sprite handler
// (0x060A8808) while 0x060A88E4 is set, 0x06017580; 0x060A88EA ends the loop; on pages 0-1 (0x060A88D8) the preview
// car turning (0x060266fc at 0x060A882C); on the course row (0x060A88A4 = 6) only when the course changed
// (0x060A88AC against 0x0604002A: 0x0602765c, then the car at 0x060A8830); else the row's model (0x06023c14); the
// VDP1 list and the frame wait (state 0x2E). Then back to the menus (0x06022894). (The SH-2 code first sets SR = 0.)
void f_06026a30() {
    G<uint>(0x060a8800) = 0x06026894u;
    do {
        f_06018634();
        call(G<uint>(0x060a8800));
        f_0602808e();
        if (G<short>(0x060a88e4) != 0) call(G<uint>(0x060a8808));
        f_06017580();
        if (G<short>(0x060a88ea) != 0) G<byte>(0x060aa803) = byte(G<byte>(0x060aa803) | 2);
        G<undefined2>(0x060aa994) = 0;
        if (G<short>(0x060a88d8) < 2) {
            f_060266fc(0x060e5180, 0x80, 0x060a882c);
        } else if (G<short>(0x060a88a4) == 6) {
            if (G<short>(0x060a88ac) != std::int32_t(G<std::int8_t>(0x0604002a))) {
                f_0602765c();
                f_060266fc(0x060e5180, 0x80, 0x060a8830);
            }
        } else {
            f_06023c14();
        }
        f_0601b284();
        f_0600521c(0x2e);
    } while ((G<byte>(0x060aa803) & 2) == 0);
    G<byte>(0x060aa803) = byte(G<byte>(0x060aa803) & 0xfd);
    G<uint>(0x060a001c) = 0x06022894u;
}

// 0x06026c8a: menu handler, the car page's start: the highlighted lines (0x060280e6), next 0x06026c9e.
void f_06026c8a() {
    f_060280e6();
    G<uint>(0x060a8800) = 0x06026c9eu;
}

// 0x06026c9e: menu handler, the car page: left / right (0x06024a60 mode 1) move the car 0x060A88A4 between 0 and 1
// (0x06022e7a, wrapping; the old one to 0x060A88A6), kept in 0x060AA80A and 0x060A88F1, shown (0x0602672c), the
// highlighted lines and sound 0x48. A confirm: sound 0x49, next 0x06026f8e; a cancel: back to page 0 (0x060A88D8 and
// the row 0), its names (0x060284a8), the highlighted lines, sound 0x4D, next 0x06026b54.
void f_06026c9e() {
    G<undefined2>(0x060a88de) = 0;
    f_06024a60(1);
    const short step = G<short>(0x060a88c4);
    if (step != 0) {
        G<short>(0x060a88c0) = step;
        G<undefined2>(0x060a88a6) = G<undefined2>(0x060a88a4).get();
        const std::int32_t car = f_06022e7a(0, 1, 0);
        G<byte>(0x060aa80a) = byte(car);
        G<byte>(0x060a88f1) = byte(car);
        f_0602672c(0x060e5180);
        f_060280e6();
        f_06016fbc(0x48);
    }
    const std::int32_t act = G<short>(0x060a88de);
    if (act == 0) return;
    if (act == 1) {
        f_06016fbc(0x49);
        G<uint>(0x060a8800) = 0x06026f8eu;
        return;
    }
    G<undefined2>(0x060a88d8) = 0;
    G<undefined2>(0x060a88a4) = 0;
    f_060284a8();
    f_060280e6();
    f_06016fbc(0x4d);
    G<uint>(0x060a8800) = 0x06026b54u;
}

// 0x06026d6e: menu handler, the settings page: the pad (0x06024a60 mode 2). Up / down move the row 0x060A88A4 over
// 0-7 (0x06022e7a; the old one to 0x060A88A6), the highlighted lines, sound 0x48 and the row description slide (sprite
// handler 0x06026fd2, 0x060A88E4 = 1). While it runs nothing else; left / right step the row's value 0x060A88AC (old
// one to 0x060A88B0) over 0 to the row's top (16-bit table at 0x06026EDC for rows 0-5; the records in use,
// 0x0604002A, capped at 3 for row 6), store it (0x06027574), show it (0x060284ca), sound 0x48. A confirm on row 6
// saves (0x060275b0), blinks (0x06026ee8), sound 0x49; on row 7 sound 0x4E and next 0x06026f54. A cancel: the
// description slides out (0x060A88B2 = 1, 0x060A88CC = -25), sound 0x4D, next 0x060271ce.
void f_06026d6e() {
    G<undefined2>(0x060a88de) = 0;
    f_06024a60(2);
    if (G<short>(0x060a88c0) != 0) {
        G<undefined2>(0x060a88a6) = G<undefined2>(0x060a88a4).get();
        f_06022e7a(0, 7, 0);
        f_060280e6();
        f_06016fbc(0x48);
        G<uint>(0x060a8808) = 0x06026fd2u;
        G<undefined2>(0x060a88e4) = 1;
        return;
    }
    if (G<short>(0x060a88e4) != 0) return;
    const short step = G<short>(0x060a88c4);
    if (step != 0) {
        G<short>(0x060a88c0) = step;
        G<undefined2>(0x060a88b0) = G<undefined2>(0x060a88ac).get();
        const std::int32_t row = G<short>(0x060a88a4);
        if (row <= 6) {
            std::int32_t top;
            if (row < 6) {
                top = G<short>(0x06026edc + std::uint32_t(row) * 2);
            } else {
                top = G<std::int8_t>(0x0604002a);
                if (top == 4) top = 3;
            }
            f_06022e7a(1, top, 0);
            f_06027574();
            f_060284ca();
            f_06016fbc(0x48);
        }
    }
    const std::int32_t act = G<short>(0x060a88de);
    if (act == 0) return;
    if (act == 1) {
        const std::int32_t row = G<short>(0x060a88a4);
        if (row == 6) {
            f_060275b0();
            f_06026ee8();
            f_06016fbc(0x49);
        } else if (row == 7) {
            f_06016fbc(0x4e);
            G<uint>(0x060a8800) = 0x06026f54u;
        }
        return;
    }
    G<undefined2>(0x060a88b2) = 1;
    G<undefined2>(0x060a88cc) = 0xffe7;
    f_06016fbc(0x4d);
    G<uint>(0x060a8800) = 0x060271ceu;
}

// 0x06026ee8: menu handler set-up, the save row's blink: 0x060A8902 = 1, 20 steps of 0x80 bytes into 0x060B8E00
// between 0x0281B668 and 0x0281C268, then 0x06026f22; next 0x0601fea4.
void f_06026ee8() {
    G<byte>(0x060a8902) = 1;
    G<undefined2>(0x060a88bc) = 20;
    G<uint>(0x060a8860) = 0x060b8e00u;
    G<uint>(0x060a8864) = 0x80u;
    G<uint>(0x060a8868) = 0x0281b668u;
    G<uint>(0x060a886c) = 0x0281c268u;
    G<uint>(0x060a8874) = 0x06026f22u;
    G<undefined2>(0x060a8878) = 0;
    G<uint>(0x060a8800) = 0x0601fea4u;
}

// 0x06026f22: menu handler, after the save's blink: row 7 (EXIT; old row 6), the highlighted lines, the description
// slide (0x06026fd2, 0x060A88E4 = 1), 0x060A8902 = 0, next 0x06026d6e.
void f_06026f22() {
    G<undefined2>(0x060a88a4) = 7;
    G<undefined2>(0x060a88a6) = 6;
    f_060280e6();
    G<uint>(0x060a8808) = 0x06026fd2u;
    G<undefined2>(0x060a88e4) = 1;
    G<byte>(0x060a8902) = 0;
    G<uint>(0x060a8800) = 0x06026d6eu;
}

// 0x06026f54: menu handler, EXIT: save the backup record if pending (0x0602fc40), fade out (0x0602253c from 0 to 0xFF
// by 17), next 0x0602767e.
void f_06026f54() {
    f_0602fc40(0, 0, 0, 0);
    f_0602253c(0, 0xff, 17);
    G<uint>(0x060a8800) = 0x0602767eu;
}

// 0x06026f74: menu handler, leaving Car Settings: fade out (0x0602253c from 0 to 0xFF by 17), next 0x0602767e.
void f_06026f74() {
    f_0602253c(0, 0xff, 17);
    G<uint>(0x060a8800) = 0x0602767eu;
}

// 0x06026f8e: menu handler, into the settings pages: 0x060A88B2 = 1, 0x060A88CC = 25, next 0x06026ff2.
void f_06026f8e() {
    G<undefined2>(0x060a88b2) = 1;
    G<undefined2>(0x060a88cc) = 25;
    G<uint>(0x060a8800) = 0x06026ff2u;
}

// 0x06026fa4: menu handler, back from the settings pages: the description stops (0x060A88E4 = 0), the page's panels
// (0x06027b68), the preview car's offset 0x060A882C = 0x060A8830, the slide out (0x060A88B2 = 1, 0x060A88CC = 25),
// next 0x060272e4.
void f_06026fa4() {
    G<undefined2>(0x060a88e4) = 0;
    f_06027b68();
    G<uint>(0x060a882c) = G<uint>(0x060a8830).get();
    G<undefined2>(0x060a88b2) = 1;
    G<undefined2>(0x060a88cc) = 25;
    G<uint>(0x060a8800) = 0x060272e4u;
}

// 0x06026fd2: sprite handler, the row description slides out: the row's value (0x06027554), 0x060A88B2 = 1,
// 0x060A88CC = -35, next 0x060271ce.
void f_06026fd2() {
    f_06027554();
    G<undefined2>(0x060a88b2) = 1;
    G<undefined2>(0x060a88cc) = 0xffdd;
    G<uint>(0x060a8808) = 0x060271ceu;
}

// The Car Settings slides: 0x060A88B2 pairs of line scroll entries from `line` (+2 a pair) moved by `step` (changed by
// `delta` a pair) to `limit` (`up`: 0x060267c6, else 0x06026808). `done`: the last pair reached it; `reached`: any
// did (the SH-2 code sets r11 to 1 then and tests it after; see menu_slide_rows for why it is not 1 on entry).
MenuSlide menu_slide_pairs(bool up, int line, int step, int delta, int limit) {
    const auto move = up ? f_060267c6 : f_06026808;
    MenuSlide s;
    for (int rows = G<short>(0x060a88b2); rows != 0; --rows, line += 2, step += delta) {
        s.done = move(line, 2, step, limit);
        if (s.done) s.reached = true;
    }
    return s;
}

// 0x06026ff2: menu handler, the settings pages slide in: lines 10-8 up by the step 0x060A88CC to 0xA0, lines 15-11
// down by minus it to -0xB4, the preview car's offset 0x060A882C right by it to 0xFA, the pairs from line 17 up to
// 0xA0 (the step +2 a pair). Done: the offset X - 6, the pages' names (0x06027980) and panels (0x06027b68), page 2
// (0x060A88D8), row 0, the step -(step - 1), 0x060A88B2 = 9, next 0x0602714c. Else 0x060A88B2 grows by one; past 6 it
// goes back to 5 and the step shrinks by 2 unless a pair reached its limit.
void f_06026ff2() {
    const int step = G<short>(0x060a88cc);
    f_060267c6(10, 3, step, 0xa0);
    f_06026808(15, 5, -step, -0xb4);
    f_06026848(G<short>(0x060a88cc), 0x060a882c, 0xfa);
    const MenuSlide s = menu_slide_pairs(true, 17, G<short>(0x060a88cc), 2, 0xa0);
    if (s.done) {
        G<uint>(0x060a882c) = G<uint>(0x060a882c) - 6;
        f_06027980();
        f_06027b68();
        G<uint>(0x060a8800) = 0x0602714cu;
        G<undefined2>(0x060a88d8) = 2;
        G<undefined2>(0x060a88a4) = 0;
        G<short>(0x060a88cc) = short(-(G<short>(0x060a88cc) - 1));
        G<undefined2>(0x060a88b2) = 9;
        return;
    }
    int rows = G<short>(0x060a88b2) + 1;
    if (rows >= 7) {
        if (!s.reached) G<short>(0x060a88cc) = short(G<short>(0x060a88cc) - 2);
        rows = 5;
    }
    G<short>(0x060a88b2) = short(rows);
}

}  // namespace stratos::game
