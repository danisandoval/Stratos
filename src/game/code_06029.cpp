// Ported functions at 0x06029000-0x06029FFF: the 2P select's handlers (player 1 at 0x060A8800, player 2 at
// 0x060A8804; steps 0x060A88DA / 0x060A88DC, actions 0x060A88DE / 0x060A88E0).
#include "game/battle_menu.h"
#include "game/functions.h"

namespace stratos::game {

// 0x060290ea: 2P handler, player 1's gearbox (0x060A88AC, 0 or 1; 0x06022e7a with `which` 1): kept in 0x06040033,
// 0x060AA809 and the car's slot (0x06040034 / 0x06040035), shown (0x0602adbc), sound 0x48. Confirm: the gearbox
// panel cleared (0x0602af64), step 3, sound 0x49, wait for player 2 (0x06029308). B: step 0, sound 0x4D, the car
// (0x06028bb0). Either clears the highlight (0x06029b5c).
void f_060290ea() {
    G<undefined2>(0x060a88de) = 0;
    f_06024a60(0);
    if (G<short>(0x060a88c0) != 0) {
        const int gearbox = f_06022e7a(1, 1, 0);
        const std::uint32_t slot = G<short>(0x060a88a4) == 0 ? 0x06040034u : 0x06040035u;
        G<byte>(0x06040033) = byte(gearbox);
        G<byte>(0x060aa809) = byte(gearbox);
        G<byte>(slot) = byte(gearbox);
        f_0602adbc();
        f_06016fbc(0x48);
    }
    const short act = G<short>(0x060a88de);
    if (act == 0) return;
    if (act == 1) {
        f_0602af64();
        G<byte>(0x060aa811) = 0;
        G<undefined2>(0x060a88da) = 3;
        f_06016fbc(0x49);
        G<uint>(0x060a8800) = 0x06029308u;
    } else {
        G<undefined2>(0x060a88da) = 0;
        f_06016fbc(0x4d);
        G<uint>(0x060a8800) = 0x06028bb0u;
    }
    f_06029b5c();
}

// 0x06029178: 2P handler, player 2's gearbox (0x060A88AE; 0x06022e92 with `which` 1): kept in 0x06040036, 0x060AA812
// and the car's slot (0x06040037 / 0x06040038), shown (0x0602add4), sound 0x48. Confirm: the panel cleared
// (0x0602af78), step 3, sound 0x49, wait (0x0602938e). B: step 0, sound 0x4D, the car (0x06028d18). Either clears the
// highlight (0x06029ba0).
void f_06029178() {
    G<undefined2>(0x060a88e0) = 0;
    f_06024aec(0);
    if (G<short>(0x060a88c2) != 0) {
        const int gearbox = f_06022e92(1, 1, 0);
        const std::uint32_t slot = G<short>(0x060a88a8) == 0 ? 0x06040037u : 0x06040038u;
        G<byte>(0x06040036) = byte(gearbox);
        G<byte>(0x060aa812) = byte(gearbox);
        G<byte>(slot) = byte(gearbox);
        f_0602add4();
        f_06016fbc(0x48);
    }
    const short act = G<short>(0x060a88e0);
    if (act == 0) return;
    if (act == 1) {
        f_0602af78();
        G<byte>(0x060aa816) = 0;
        G<undefined2>(0x060a88dc) = 3;
        f_06016fbc(0x49);
        G<uint>(0x060a8804) = 0x0602938eu;
    } else {
        G<undefined2>(0x060a88dc) = 0;
        f_06016fbc(0x4d);
        G<uint>(0x060a8804) = 0x06028d18u;
    }
    f_06029ba0();
}

// 0x06029308: 2P handler, player 1 ready: once both players are (steps add up to 6), action 1, player 2 idles
// (0x0602aa08), sound 0x49, on to the course (0x060298c4). Else B goes back: to the car list (step 0, 0x06028bb0) or
// with the extra car to its list (step 1, sound 0x4D, 0x06028e84), the panels redrawn (0x0602af8c, 0x0602b506 /
// 0x0602b60a, 0x0602ab9c).
void f_06029308() {
    if (G<short>(0x060a88da) + G<short>(0x060a88dc) == 6) {
        G<undefined2>(0x060a88de) = 1;
        G<uint>(0x060a8804) = 0x0602aa08u;
        f_06016fbc(0x49);
        G<uint>(0x060a8800) = 0x060298c4u;
        return;
    }
    f_06024a60(0);
    if (G<short>(0x060a88de) != -1) return;
    if (G<std::int8_t>(0x0604002d) == 0) {
        G<undefined2>(0x060a88da) = 0;
        f_0602af8c();
        f_0602b506();
        f_0602ab9c();
        G<uint>(0x060a8800) = 0x06028bb0u;
    } else {
        G<undefined2>(0x060a88da) = 1;
        f_0602af8c();
        f_0602b60a();
        f_0602ab9c();
        f_06016fbc(0x4d);
        G<uint>(0x060a8800) = 0x06028e84u;
    }
}

// 0x0602938e: 2P handler, player 2 ready (as 0x06029308 with pad 2): both ready sets player 1's action, player 2's
// handler to 0x0602aa08 and then 0x060298c4. B: back to the car list (0x06028d18) or the extra car's (0x06028ffa),
// the panels redrawn (0x0602aff6, 0x0602b5be / 0x0602b65c, 0x0602acf8).
void f_0602938e() {
    if (G<short>(0x060a88da) + G<short>(0x060a88dc) == 6) {
        G<undefined2>(0x060a88de) = 1;
        G<uint>(0x060a8804) = 0x0602aa08u;
        f_06016fbc(0x49);
        G<uint>(0x060a8804) = 0x060298c4u;
        return;
    }
    f_06024aec(0);
    if (G<short>(0x060a88e0) != -1) return;
    if (G<std::int8_t>(0x0604002e) == 0) {
        G<undefined2>(0x060a88dc) = 0;
        f_0602aff6();
        f_0602b5be();
        f_0602acf8();
        G<uint>(0x060a8804) = 0x06028d18u;
    } else {
        G<undefined2>(0x060a88dc) = 1;
        f_0602aff6();
        f_0602b65c();
        f_0602acf8();
        f_06016fbc(0x4d);
        G<uint>(0x060a8804) = 0x06028ffau;
    }
}

// 0x06029414: 2P handler, the course: up/down (0x06024a60; 0x06024a48 the button combination) through the courses
// (0x06022e7a, 0 to 0x060A8901; kept in 0x06040039 and 0x060AA87E), the course sprite slides (0x0602a862), shown
// (0x0602ab9c), sound 0x48. Confirm: step 5 with the saved handicap (0x0604003A), sound 0x49, 0x060298d8. B: sound
// 0x4D, back to the players (0x060298c4).
void f_06029414() {
    G<undefined2>(0x060a88de) = 0;
    f_06024a60(0);
    f_06024a48();
    if (G<short>(0x060a88c0) != 0) {
        G<uint>(0x060a8808) = 0x0602a862u;
        G<short>(0x060a88e4) = short(G<short>(0x060a88e4) + 1);
        G<short>(0x060a88a6) = G<short>(0x060a88a4).get();
        const int course = f_06022e7a(0, G<std::int8_t>(0x060a8901), 0);
        G<byte>(0x06040039) = byte(course);
        G<short>(0x060a88a4) = short(course);
        G<short>(0x060aa87e) = short(course);
        f_0602ab9c();
        f_06016fbc(0x48);
    }
    const short act = G<short>(0x060a88de);
    if (act == 0) return;
    if (act == 1) {
        G<undefined2>(0x060a88da) = 5;
        G<short>(0x060a88a4) = G<std::int8_t>(0x0604003a).get();
        f_06016fbc(0x49);
        G<uint>(0x060a8800) = 0x060298d8u;
    } else {
        G<byte>(0x060aa82e) = 0;
        f_06016fbc(0x4d);
        G<uint>(0x060a8800) = 0x060298c4u;
    }
}

// 0x060294a8: 2P handler, the handicap (0 to 2; kept in 0x0604003A), its sprite slides (0x0602a8b0), shown
// (0x0602ab9c), sound 0x48. Confirm: 0x060AA006 = 3 for 0, 5 for 1, else 0; sound 0x49; choice 2 goes to its value
// (0x06029914), the others on (0x060298ec). B: the course again (0x06040039), sound 0x4D, 0x060298d8.
void f_060294a8() {
    G<undefined2>(0x060a88de) = 0;
    f_06024a60(0);
    if (G<short>(0x060a88c0) != 0) {
        G<uint>(0x060a8808) = 0x0602a8b0u;
        G<short>(0x060a88e4) = short(G<short>(0x060a88e4) + 1);
        G<short>(0x060a88a6) = G<short>(0x060a88a4).get();
        const int choice = f_06022e7a(0, 2, 0);
        G<byte>(0x0604003a) = byte(choice);
        G<short>(0x060a88a4) = short(choice);
        f_0602ab9c();
        f_06016fbc(0x48);
    }
    const short act = G<short>(0x060a88de);
    if (act == 0) return;
    if (act == 1) {
        const std::int8_t choice = G<std::int8_t>(0x0604003a);
        G<undefined2>(0x060aa006) = choice == 0 ? 3 : choice == 1 ? 5 : 0;
        f_06016fbc(0x49);
        G<uint>(0x060a8800) = choice == 2 ? 0x06029914u : 0x060298ecu;
    } else {
        G<byte>(0x060aa82e) = 0;
        G<short>(0x060a88a4) = G<std::int8_t>(0x06040039).get();
        f_06016fbc(0x4d);
        G<uint>(0x060a8800) = 0x060298d8u;
    }
}

// 0x06029600: 2P handler, the head start (0x0604003D, -30 to 30; up/down move it the other way, the ends hold without
// a sound, 0x060A88EC), shown (0x0602b362, 0x0602b3dc), sound 0x48. Confirm: the head start in frames (30 a step) to
// player 2 (0x060AA8E4) when negative, else player 1 (0x060AA8E2), sound 0x49, 0x06029900. B: back to the handicap
// (0x0604003A), sound 0x4D, 0x060298ec.
void f_06029600() {
    G<undefined2>(0x060a88de) = 0;
    G<undefined2>(0x060a88ec) = 0;
    f_06024a60(0);
    if (G<short>(0x060a88c0) != 0) {
        int v = G<std::int8_t>(0x0604003d) - G<short>(0x060a88c0);
        if (v == 0x1f) {
            G<undefined2>(0x060a88ec) = 1;
            v = 0x1e;
        }
        if (v == -0x1f) {
            G<undefined2>(0x060a88ec) = 1;
            v = -0x1e;
        }
        G<std::int8_t>(0x0604003d) = std::int8_t(v);
        f_0602b362();
        f_0602b3dc();
        if (G<short>(0x060a88ec) == 0) f_06016fbc(0x48);
    }
    const short act = G<short>(0x060a88de);
    if (act == 0) return;
    if (act == 1) {
        const int v = G<std::int8_t>(0x0604003d);
        const short frames = short((v < 0 ? -v : v) * 0x1e);
        if (v < 0) {
            G<undefined2>(0x060aa8e2) = 0;
            G<short>(0x060aa8e4) = frames;
        } else {
            G<undefined2>(0x060aa8e4) = 0;
            G<short>(0x060aa8e2) = frames;
        }
        f_06016fbc(0x49);
        G<uint>(0x060a8800) = 0x06029900u;
    } else {
        G<short>(0x060a88a4) = G<std::int8_t>(0x0604003a).get();
        f_06016fbc(0x4d);
        G<uint>(0x060a8800) = 0x060298ecu;
    }
}

// 0x060296b6: 2P handler, the last choice (0 or 1; kept in 0x0604003C), shown (0x0602ab9c), sound 0x48. Confirm:
// 0x060AA826 = 2 for 0, else 3; sound 0x4E, start (0x06029950). B: sound 0x4D, 0x06029900.
void f_060296b6() {
    G<byte>(0x060aa80e) = 0;
    G<undefined2>(0x060a88de) = 0;
    f_06024a60(0);
    if (G<short>(0x060a88c0) != 0) {
        G<undefined2>(0x060a88a6) = G<undefined2>(0x060a88a4).get();
        const int choice = f_06022e7a(0, 1, 0);
        G<byte>(0x0604003c) = byte(choice);
        G<short>(0x060a88a4) = short(choice);
        f_0602ab9c();
        f_06016fbc(0x48);
    }
    const short act = G<short>(0x060a88de);
    if (act == 0) return;
    if (act == 1) {
        G<byte>(0x060aa826) = G<std::int8_t>(0x0604003c) == 0 ? 2 : 3;
        f_06016fbc(0x4e);
        G<uint>(0x060a8800) = 0x06029950u;
    } else {
        f_06016fbc(0x4d);
        G<uint>(0x060a8800) = 0x06029900u;
    }
}

// 0x06029734: 2P handler, the handicap value (0x0604003B, 1 to 9; up/down move it the other way, the ends hold
// without a sound), kept in 0x060AA827, shown (0x0602b490), sound 0x48. Confirm: 0x060AA80E = 1, sound 0x4E, start
// (0x06029950). B: the handicap again (0x0604003A), sound 0x4D, 0x06029914.
void f_06029734() {
    G<undefined2>(0x060a88de) = 0;
    G<undefined2>(0x060a88ec) = 0;
    f_06024a60(0);
    if (G<short>(0x060a88c0) != 0) {
        int v = G<std::int8_t>(0x0604003b) - G<short>(0x060a88c0);
        if (v == 0) {
            G<undefined2>(0x060a88ec) = 1;
            v = 1;
        }
        if (v == 10) {
            G<undefined2>(0x060a88ec) = 1;
            v = 9;
        }
        G<std::int8_t>(0x0604003b) = std::int8_t(v);
        G<std::int8_t>(0x060aa827) = std::int8_t(v);
        f_0602b490();
        if (G<short>(0x060a88ec) == 0) f_06016fbc(0x48);
    }
    const short act = G<short>(0x060a88de);
    if (act == 0) return;
    if (act == 1) {
        G<byte>(0x060aa80e) = 1;
        G<std::int8_t>(0x060aa827) = G<std::int8_t>(0x0604003b).get();
        f_06016fbc(0x4e);
        G<uint>(0x060a8800) = 0x06029950u;
    } else {
        G<short>(0x060a88a4) = G<std::int8_t>(0x0604003a).get();
        f_06016fbc(0x4d);
        G<uint>(0x060a8800) = 0x06029914u;
    }
}

// 0x060297c8: 2P handler, back to the menus: fade out (0 to 255 by 17), then 0x0602767e.
void f_060297c8() {
    f_0602253c(0, 0xff, 17);
    G<uint>(0x060a8800) = 0x0602767eu;
}

// 0x060297e2: 2P handler: player 1's car sprite slides (0x06029be4); the cursor's slide (0x060A88B2 = 1, step 0x1B),
// then 0x06029c7a.
void f_060297e2() {
    G<uint>(0x060a8808) = 0x06029be4u;
    G<short>(0x060a88e4) = short(G<short>(0x060a88e4) + 1);
    G<undefined2>(0x060a88b2) = 1;
    G<undefined2>(0x060a88cc) = 0x1b;
    G<uint>(0x060a8800) = 0x06029c7au;
}

// 0x060298a0: 2P handler: player 2's car sprite slides (0x06029c2e); player 2's cursor slide (0x060A88B4 = 1, step
// -0x19 in 0x060A88D0), then 0x06029e42.
void f_060298a0() {
    G<uint>(0x060a880c) = 0x06029c2eu;
    G<short>(0x060a88e6) = short(G<short>(0x060a88e6) + 1);
    G<undefined2>(0x060a88b4) = 1;
    G<undefined2>(0x060a88d0) = 0xffe7;
    G<uint>(0x060a8804) = 0x06029e42u;
}

namespace {
// The cursor's slide (0x060A88B2 = 1, step -0x19), then `next` as player 1's handler.
void cursor_slide(std::uint32_t next) {
    G<undefined2>(0x060a88b2) = 1;
    G<undefined2>(0x060a88cc) = 0xffe7;
    G<uint>(0x060a8800) = next;
}
}  // namespace

// 0x060298c4: 2P handler: the cursor's slide, then 0x06029f9e (to the course).
void f_060298c4() { cursor_slide(0x06029f9eu); }

// 0x060298d8: 2P handler: the cursor's slide, then 0x0602a39c (to the handicap).
void f_060298d8() { cursor_slide(0x0602a39cu); }

// 0x060298ec: 2P handler: the cursor's slide, then 0x0602a566 (to the head start).
void f_060298ec() { cursor_slide(0x0602a566u); }

// 0x06029900: 2P handler: the cursor's slide, then 0x0602a6e0 (to the last choice).
void f_06029900() { cursor_slide(0x0602a6e0u); }

// 0x06029914: 2P handler, the handicap value's panel: going back (0x060A88DE not 1) clear it (0x25E388C0, 8 x 5) and
// return to the handicap (0x060294a8, step 5); going on show it (0x0602b346, 0x0602b490), its value (0x06029734, step
// 8).
void f_06029914() {
    if (G<short>(0x060a88de) != 1) {
        f_0601d986(0, P<undefined2>(0x25e388c0), 0x00080005);
        G<uint>(0x060a8800) = 0x060294a8u;
        G<undefined2>(0x060a88da) = 5;
    } else {
        f_0602b346();
        f_0602b490();
        G<uint>(0x060a8800) = 0x06029734u;
        G<undefined2>(0x060a88da) = 8;
    }
}

// 0x06029950: 2P handler, start: the extra cars' settings (0x0602a8fe for player 1 with 0x0604002D, 0x0602a9a0 for
// player 2 with 0x0604002E); fade out (0 to 255 by 17), then 0x0602769c.
void f_06029950() {
    if (G<std::int8_t>(0x0604002d) == 1) f_0602a8fe();
    if (G<std::int8_t>(0x0604002e) == 1) f_0602a9a0();
    f_0602253c(0, 0xff, 17);
    G<uint>(0x060a8800) = 0x0602769cu;
}

// 0x06029a00: the menus' extra entries: 0x060A88FB = a Car Settings record saved (0x06024ba0; the "Tuned CAR" entry,
// last in the car list), 0x060A88FC = the Lancia Stratos unlocked (0x06024b7c), 0x060A88FE = the last car slot (1 +
// both). (Older comments call the records "extra courses" and both entries "the extra car".)
void f_06029a00() {
    const int course = f_06024ba0() ? 1 : 0;
    G<std::int8_t>(0x060a88fb) = std::int8_t(course);
    const int car = f_06024b7c() ? 1 : 0;
    G<std::int8_t>(0x060a88fc) = std::int8_t(car);
    G<std::int8_t>(0x060a88fe) = std::int8_t(car + 1 + course);
}

// 0x06029a28: 0x060A88FF = the Car Settings records in use (0x0604002A) less one.
void f_06029a28() { G<std::int8_t>(0x060a88ff) = std::int8_t(G<std::int8_t>(0x0604002a) - 1); }

// 0x06029a50: 0x060A88FD = bit 1 of 0x06040062 (0x06024b8e, Lakeside unlocked), 0x060A8901 = it plus 2 (the last
// course).
void f_06029a50() {
    const int bit = f_06024b8e() ? 1 : 0;
    G<std::int8_t>(0x060a88fd) = std::int8_t(bit);
    G<std::int8_t>(0x060a8901) = std::int8_t(bit + 2);
}

namespace {
// A gearbox highlight window: corners from the tables (4 bytes a car, by the car `slot`) into the window words
// (`win`, `win` + 2, `win` + 4, `win` + 6) and their copies (`copy`..); the window's colour words 0x060AA8B0..
// 0xA0A, 10, 0, 0.
void gearbox_window(int slot, std::uint32_t left, std::uint32_t right, std::uint32_t win, std::uint32_t copy) {
    const std::uint32_t i = std::uint32_t(slot) * 4;
    const ushort a = G<ushort>(right + i), b = G<ushort>(right + 2 + i);
    const ushort c = G<ushort>(left + i), d = G<ushort>(left + 2 + i);
    G<ushort>(win + 2) = a;
    G<ushort>(copy + 2) = a;
    G<ushort>(win + 6) = b;
    G<ushort>(copy + 6) = b;
    G<ushort>(win) = c;
    G<ushort>(copy) = c;
    G<ushort>(win + 4) = d;
    G<ushort>(copy + 4) = d;
    G<undefined2>(0x060aa8b0) = 0xa0a;
    G<undefined2>(0x060aa8b2) = 10;
    G<undefined2>(0x060aa8b4) = 0;
    G<undefined2>(0x060aa8b6) = 0;
}
}  // namespace

// 0x06029a74: player 1's gearbox panel (0x0602adbc) and its highlight window (tables 0x06029AD4 / 0x06029B4C by the
// car 0x060A88A4; 0x060AA8A0.. and 0x060A8894..).
void f_06029a74() {
    f_0602adbc();
    gearbox_window(G<short>(0x060a88a4), 0x06029ad4, 0x06029b4c, 0x060aa8a0, 0x060a8894);
}

// 0x06029ae0: player 2's gearbox panel (0x0602add4) and its highlight window (tables 0x06029B40 / 0x06029B4C by the
// car 0x060A88A8; 0x060AA8A8.. and 0x060A889C..).
void f_06029ae0() {
    f_0602add4();
    gearbox_window(G<short>(0x060a88a8), 0x06029b40, 0x06029b4c, 0x060aa8a8, 0x060a889c);
}

// 0x06029b5c: player 1's highlight window off and the gearbox panel cleared (0x25E3C71C, 5 x 8).
void f_06029b5c() {
    for (std::uint32_t a : {0x060a8894u, 0x060a8896u, 0x060a8898u, 0x060a889au, 0x060aa8a0u, 0x060aa8a2u, 0x060aa8a4u,
                            0x060aa8a6u})
        G<undefined2>(a) = 0;
    f_0601d986(0, P<undefined2>(0x25e3c71c), 0x00050008);
}

// 0x06029ba0: player 2's highlight window off and the gearbox panel cleared (0x25E3C746, 5 x 8).
void f_06029ba0() {
    for (std::uint32_t a : {0x060a889cu, 0x060a889eu, 0x060a88a0u, 0x060a88a2u, 0x060aa8a8u, 0x060aa8aau, 0x060aa8acu,
                            0x060aa8aeu})
        G<undefined2>(a) = 0;
    f_0601d986(0, P<undefined2>(0x25e3c746), 0x00050008);
}

// 0x06029be4: sprite handler, player 1's car sprite slides left by 0x30 to X -0x15E, then back (0x06029c04).
void f_06029be4() {
    if (f_0602686e(-0x30, 0x060a8858, -0x15e)) G<uint>(0x060a8808) = 0x06029c04u;
}

// 0x06029c04: sprite handler, player 1's car sprite slides right by 0x30 to X -0xA0; then one slide fewer pending
// (0x060A88E4).
void f_06029c04() {
    if (!f_06026848(0x30, 0x060a8858, -0xa0)) return;
    const short n = short(G<short>(0x060a88e4) - 1);
    G<short>(0x060a88e4) = n;
    if (n != 0) G<uint>(0x060a8808) = 0x06029c04u;
}

// 0x06029c2e: sprite handler, player 2's car sprite slides right by 0x30 to X 0xC6, then back (0x06029c50).
void f_06029c2e() {
    if (f_06026848(0x30, 0x060a885c, 0xc6)) G<uint>(0x060a880c) = 0x06029c50u;
}

// 0x06029c50: sprite handler, player 2's car sprite slides left by 0x30 to X 8; then one slide fewer pending
// (0x060A88E6).
void f_06029c50() {
    if (!f_0602686e(-0x30, 0x060a885c, 8)) return;
    const short n = short(G<short>(0x060a88e6) - 1);
    G<short>(0x060a88e6) = n;
    if (n != 0) G<uint>(0x060a880c) = 0x06029c50u;
}

// 0x06029c7a: 2P handler, player 1's panel slides out: 0x060A88B2 rows of the 0x25E7FC00 line scroll from line 14 up
// by the step 0x060A88CC (+2 a row) to 0xA0. Done: the extra cars' list (0x060A88A4 from 0x06040030 going on, else
// the extra slot 0x060A88FE), its panel (0x0602ae38, 0x0602ab9c), the step negated, one row, then the slide in
// (0x06029dd8). Else the rows grow (to 4).
void f_06029c7a() {
    const MenuSlide s =
        battle_slide_rows(f_060267d8, 14, G<short>(0x060a88cc), 2, 0xa0, G<short>(0x060a88b2));
    if (!s.done) {
        battle_slide_grow(s, false, 4, 4, 0x060a88b2, 0x060a88cc);
        return;
    }
    G<undefined2>(0x060a88a6) = 0;
    G<short>(0x060a88a4) = G<std::int8_t>(G<short>(0x060a88de) == 1 ? 0x06040030u : 0x060a88feu).get();
    G<undefined2>(0x060a88a6) = 0;
    f_0602ae38();
    f_0602ab9c();
    G<uint>(0x060a8800) = 0x06029dd8u;
    G<short>(0x060a88cc) = short(-G<short>(0x060a88cc));
    G<undefined2>(0x060a88b2) = 1;
}

// 0x06029dd8: 2P handler, player 1's panel slides in: the rows from line 14 down by the step (-1 a row) to 0. Done:
// the extra car's list (0x06028e84) going on, else the cars (0x06028bb0); the action cleared. The rows grow (to 4).
void f_06029dd8() {
    const MenuSlide s =
        battle_slide_rows(f_06026818, 14, G<short>(0x060a88cc), -1, 0, G<short>(0x060a88b2));
    if (s.done) {
        G<uint>(0x060a8800) = G<short>(0x060a88de) == 1 ? 0x06028e84u : 0x06028bb0u;
        G<undefined2>(0x060a88de) = 0;
    }
    battle_slide_grow(s, true, 4, 4, 0x060a88b2, 0x060a88cc);
}

// 0x06029e42: 2P handler, player 2's panel slides out: 0x060A88B4 rows of the 0x25E7FE00 line scroll from line 14
// down by the step 0x060A88D0 (+2 a row) to -0xA0. Done: the extra cars' list (0x060A88A8 from 0x06040032 going on,
// else 0x060A88FE), its panel (0x0602aecc, 0x0602acf8), the step negated, one row, then 0x06029f34. Else the rows grow.
void f_06029e42() {
    const MenuSlide s =
        battle_slide_rows(f_06026808, 14, G<short>(0x060a88d0), 2, -0xa0, G<short>(0x060a88b4));
    if (!s.done) {
        battle_slide_grow(s, false, 4, 4, 0x060a88b4, 0x060a88d0);
        return;
    }
    G<short>(0x060a88a8) = G<std::int8_t>(G<short>(0x060a88e0) == 1 ? 0x06040032u : 0x060a88feu).get();
    G<undefined2>(0x060a88aa) = 0;
    f_0602aecc();
    f_0602acf8();
    G<uint>(0x060a8804) = 0x06029f34u;
    G<short>(0x060a88d0) = short(-G<short>(0x060a88d0));
    G<undefined2>(0x060a88b4) = 1;
}

// 0x06029f34: 2P handler, player 2's panel slides in: the rows from line 14 up by the step (-1 a row) to 0. Done: the
// extra car's list (0x06028ffa) going on, else the cars (0x06028d18); the action cleared. The rows grow (to 4).
void f_06029f34() {
    const MenuSlide s =
        battle_slide_rows(f_060267c6, 14, G<short>(0x060a88d0), -1, 0, G<short>(0x060a88b4));
    if (s.done) {
        G<uint>(0x060a8804) = G<short>(0x060a88e0) == 1 ? 0x06028ffau : 0x06028d18u;
        G<undefined2>(0x060a88e0) = 0;
    }
    battle_slide_grow(s, true, 4, 4, 0x060a88b4, 0x060a88d0);
}

// 0x06029f9e: 2P handler, the players' panels slide out to the course: going on (0x060A88DE above 0) the car sprites
// (0x060A8858 / 0x060A8838 left, 0x060A885C / 0x060A8840 right), going back the course sprites (0x060A8834 left,
// 0x060A8830 right); the preview offsets (0x060A882C, 0x060A883C); line 9 down to -0xF0; the rows of 0x25E7FC00 from
// line 14 up by minus the step to 0x9D and of 0x25E7FE00 from line 12 down to -0xA0 (+2 a row). Done: the step
// (0x060A88DA 4 going on, else the extra car flag), the course panel (0x0602b052), the selections (the course
// 0x06040039 going on; else each player's car or extra car, player 2's only after B), the panels (0x0602ab9c,
// 0x0602acf8; going back also the lists 0x0602b506 / 0x0602b60a and 0x0602b5be / 0x0602b65c), the step -(step - 1),
// one row, then 0x0602a258. Else the rows grow (to 5).
void f_06029f9e() {
    const int step = G<short>(0x060a88cc);
    if (G<short>(0x060a88de) > 0) {
        f_0602686e(step, 0x060a8858, -0x154);
        f_0602686e(step, 0x060a8838, -0x136);
        f_06026848(-step, 0x060a885c, 0xbc);
        f_06026848(-step, 0x060a8840, 0xda);
    } else {
        f_0602686e(step, 0x060a8834, -0x12c);
        f_06026848(-step, 0x060a8830, 0xb4);
    }
    f_0602686e(step, 0x060a882c, -0x15e);
    f_06026848(-step, 0x060a883c, 0x163);
    battle_slide_pair(f_06026808, 9, step, -0xf0);
    const int rows = G<short>(0x060a88b2);
    MenuSlide s = battle_slide_rows(f_060267d8, 14, -step, 2, 0x9d, rows);
    const bool reached = s.reached;
    s = battle_slide_rows(f_06026808, 12, step, 2, -0xa0, rows);
    s.reached = s.reached || reached;
    if (!s.done) {
        battle_slide_grow(s, false, 5, 5, 0x060a88b2, 0x060a88cc);
        return;
    }
    const short act = G<short>(0x060a88de);
    G<short>(0x060a88da) = act > 0 ? short(4) : short(G<std::int8_t>(0x0604002d));
    G<undefined2>(0x060a88a6) = 0;
    f_0602b052();
    if (G<short>(0x060a88de) == 1) {
        const short course = G<std::int8_t>(0x06040039);
        G<short>(0x060aa87e) = course;
        G<short>(0x060a88a4) = course;
    } else {
        const std::int8_t extra = G<std::int8_t>(0x0604002d);
        G<short>(0x060a88da) = extra;
        G<short>(0x060a88a4) = G<std::int8_t>(extra == 0 ? 0x0604002fu : 0x06040030u).get();
    }
    if (G<short>(0x060a88de) == -1) {
        const std::int8_t extra = G<std::int8_t>(0x0604002e);
        G<short>(0x060a88dc) = extra;
        G<short>(0x060a88a8) = G<std::int8_t>(extra == 0 ? 0x06040031u : 0x06040032u).get();
    }
    G<undefined2>(0x060a88a6) = 0;
    G<undefined2>(0x060a88aa) = 0;
    f_0602ab9c();
    f_0602acf8();
    if (G<short>(0x060a88de) != 1) {
        if (G<short>(0x060a88da) == 0) f_0602b506();
        else f_0602b60a();
        if (G<short>(0x060a88dc) == 0) f_0602b5be();
        else f_0602b65c();
    }
    G<uint>(0x060a8800) = 0x0602a258u;
    G<short>(0x060a88cc) = short(-(G<short>(0x060a88cc) - 1));
    G<undefined2>(0x060a88b2) = 1;
}

}  // namespace stratos::game
