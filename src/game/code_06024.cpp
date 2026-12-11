// Ported functions at 0x06024000-0x06024FFF.
#include "game/functions.h"
#include "game/menu_slide.h"

namespace stratos::game {

// The Time Attack's panel slides (0x06024e18, 0x06024f9a, 0x0602513c, 0x06025268, 0x0602537a) move rows of the line
// scroll (0x060267c6 up / 0x06026808 down to `limit`): lines 10 and 9 by the step 0x060A88CC; then 0x060A88B2 pairs
// from line 13 (+2 a row), the step changed by `delta` a row; each move repeated 0x060A88CE times. `done`: the last
// move reached the limit; `reached`: any row move did (the slides set r11 to 1 then and never clear it; the
// oracle's step keeps growing in each slide until a row first reaches its limit, so r11 is not 1 on entry).
namespace {
// The row moves alone (0x060A88B2 pairs from line 13), as the Tuned CAR's slides 0x06024e18 / 0x06024f18 do them.
MenuSlide slide_row_pairs(bool up, int limit, int delta) {
    const auto move = up ? f_060267c6 : f_06026808;
    int step = G<short>(0x060a88cc);
    MenuSlide s;
    int line = 13;
    for (int rows = G<short>(0x060a88b2); rows != 0; --rows, line += 2, step += delta) {
        for (int n = G<short>(0x060a88ce); n != 0; --n) {
            s.done = move(line, 2, step, limit);
            if (s.done) s.reached = true;
        }
    }
    return s;
}
}  // namespace

MenuSlide menu_slide_rows(bool up, int limit, int delta) {
    const auto move = up ? f_060267c6 : f_06026808;
    const int step = G<short>(0x060a88cc);
    for (int n = G<short>(0x060a88ce); n != 0; --n) move(10, 2, step, limit);
    return slide_row_pairs(up, limit, delta);
}

// The slides' row count 0x060A88B2 grows to 4; unless a row reached its limit this frame the step 0x060A88CC grows
// by one (the slides out: once the count is 4; the slides in, `always`: every frame).
void menu_slide_grow(const MenuSlide& s, bool always) {
    const int rows = G<short>(0x060a88b2) + 1;
    if (rows < 4 && !always) {
        G<short>(0x060a88b2) = short(rows);
        return;
    }
    if (!s.reached) G<short>(0x060a88cc) = short(G<short>(0x060a88cc) - 1);
    G<short>(0x060a88b2) = short(rows < 4 ? rows : 4);
}

// 0x06024068: set up the Time Attack screen (menu choice 1; scene 0x0602425c): the course preview (0x06023b08),
// priorities and colour calculation, the line scroll from line 0x19 (17 lines of 0) and its registers, the screen's
// state (0x060A88xx: selection, the car's slide -6 a frame, ...; race kind 0x060AA860 = 4), first handler
// 0x060243d6; the pad repeat (0x0602d504), the menus' extra entries (0x06029a00 / 0x06029a28 / 0x06029a50); the
// selection from the settings' car (0x0604001C, or the Tuned CAR's slot 0x060A88FE when 0x0604001A is set); the palette
// cycle (0x06025718), the car names (0x0602573a) and the sprite positions.
void f_06024068() {
    G<uint>(0x060a001c) = 0x0602425cu;  // next scene
    f_06023b08();
    for (std::uint32_t i = 0; i < 8; i += 2) G<undefined2>(0x25f800f0 + i) = 0x404;
    G<undefined2>(0x25f800f8) = 0x606;
    G<undefined2>(0x25f800fa) = 0x404;
    G<undefined2>(0x25f800fc) = 2;
    G<undefined2>(0x060b9048) = 0xe0;
    G<undefined2>(0x25f8009a) = 0x3200;
    G<uint>(0x25f800a4) = 0x12f3ff00u;
    f_060267a8(0x19, 0x11, 0);
    for (std::uint32_t a : {0x060a88e4u, 0x060aa8b0u, 0x060aa8b2u, 0x060aa8b4u, 0x060aa8b6u, 0x060a88a4u, 0x060a88a6u})
        G<undefined2>(a) = 0;
    G<undefined2>(0x060a88cc) = 0xfffa;
    G<undefined2>(0x060a88ce) = 1;
    G<undefined2>(0x060a88b6) = 0xe;
    for (std::uint32_t a : {0x060a88c0u, 0x060a88deu, 0x060a88d6u, 0x060a88eau}) G<undefined2>(a) = 0;
    G<undefined2>(0x060a88be) = 3;
    for (std::uint32_t a : {0x060aa809u, 0x060aa811u, 0x060aa816u}) G<byte>(a) = 0;
    G<byte>(0x060aa81b) = 2;
    G<byte>(0x060aa820) = 2;
    G<byte>(0x060aa82e) = 0;
    G<short>(0x060aa860) = 4;
    G<uint>(0x060a8850) = 0xffc40014u;
    G<uint>(0x060a8800) = 0x060243d6u;
    f_0602d504();
    f_06029a00();
    f_06029a28();
    f_06029a50();
    G<short>(0x060a88a4) = G<short>(0x0604001c).get();
    if (G<short>(0x0604001a) != 0) G<short>(0x060a88a4) = short(G<std::int8_t>(0x060a88fe).get());
    f_06025718();
    f_0602573a();
    G<uint>(0x060a8830) = 0xff130038u;
    G<uint>(0x060a8834) = 0xff600049u;
    G<uint>(0x060a8838) = 0x01150038u;
    G<undefined2>(0x060a88bc) = 0;
}

// 0x0602425c: the Time Attack screen (scene). Each frame: the master's projection block reset, the palette cycle,
// the handler (0x060A8800), 0x06017580, the sprite handler (0x060A8808) while 0x060A88E4 is set; 0x060A88EA ends the
// loop; the light; before the summary (0x060A88D6 below 3) the preview car turning (0x060266fc) and its sprite,
// else the course preview and the summary sprites; the VDP1 list and the frame wait (state 0x2E). Then back to the
// menus (0x060A88EA == 1) or on to the course intro 0x06015408.
void f_0602425c() {
    f_06024068();
    G<undefined2>(0x060aa994) = 0;
    G<byte>(0x060a0001) = 2;
    G<byte>(0x060a0013) = 2;
    f_060051fc();
    do {
        f_06018634();
        f_0602ef68(0x060e5980);
        call(G<uint>(0x060a8800));
        f_06017580();
        if (G<short>(0x060a88e4) != 0) call(G<uint>(0x060a8808));
        if (G<short>(0x060a88ea) != 0) G<byte>(0x060aa803) = byte(G<byte>(0x060aa803) | 2);
        G<undefined2>(0x060aa994) = 0;
        f_06023c70();
        if (G<short>(0x060a88d6) < 3) {
            f_060266fc(0x060e5180, 0x80, 0x060a882c);
            f_06023cc0();
        } else {
            f_06023bc8();
            f_06023d44();
        }
        f_0601b284();
        f_0600521c(0x2e);
    } while ((G<byte>(0x060aa803) & 2) == 0);
    G<byte>(0x060aa803) = byte(G<byte>(0x060aa803) & 0xfd);
    if (G<short>(0x060a88ea) == 1) {
        G<uint>(0x060a001c) = 0x06022894u;
    } else {
        G<byte>(0x060aa816) = 0;
        G<undefined2>(0x060a88ea) = 0;
        G<byte>(0x060aa810) = 0;
        G<uint>(0x060a001c) = 0x06015408u;
    }
}

// 0x060243d6: Time Attack handler, the car: up/down (0x06024a60) moves through the cars (0x06022e7a, 0 to 0x060A88FE;
// Celica, Delta, the Stratos when unlocked; the last is the Tuned CAR when a Car Settings record exists, 0x0604001A = 1
// and its car from the record 0x0604001E at 0x0604006A), slides the car sprite out (0x06024d1a), shows it (0x0602672c,
// 0x0602573a), sound 0x48. B: sound 0x4D, back (0x06024994). Confirm: the Tuned CAR goes on to its record list
// (0x060249ae, summary state 1, then 0x06024574); others to the gearbox (0x060246de) with the car's saved gearbox
// (0x06040022 / 0x06040024).
void f_060243d6() {
    G<undefined2>(0x060a88de) = 0;
    f_06024a60(0);
    if (G<short>(0x060a88c0) != 0) {
        G<uint>(0x060a8808) = 0x06024d1au;
        G<short>(0x060a88e4) = short(G<short>(0x060a88e4) + 1);
        G<short>(0x060a88a6) = G<short>(0x060a88a4).get();
        const int last = G<std::int8_t>(0x060a88fe);
        int car = f_06022e7a(0, last, 0);
        G<short>(0x060a88a4) = short(car);
        G<short>(0x0604001c) = short(car);
        if (car == last && G<std::int8_t>(0x060a88fb) == 1) {
            G<undefined2>(0x0604001a) = 1;
            car = G<std::int8_t>(0x0604006a + std::uint32_t(std::int32_t(G<short>(0x0604001e))) * 8);
        } else {
            G<undefined2>(0x0604001a) = 0;
        }
        G<byte>(0x060aa80a) = byte(car);
        f_0602672c(0x060e5180);
        f_0602573a();
        f_06016fbc(0x48);
    }
    const short act = G<short>(0x060a88de);
    if (act == 0) return;
    if (act == -1) {
        f_06016fbc(0x4d);
        G<uint>(0x060a8800) = 0x06024994u;
    } else if (G<short>(0x060a88a4) == G<std::int8_t>(0x060a88fe) && G<std::int8_t>(0x060a88fb) == 1) {
        G<undefined2>(0x060a88d6) = 1;
        G<undefined2>(0x060a88a4) = 0;
        f_06016fbc(0x49);
        G<uint>(0x060a8800) = 0x060249aeu;
    } else {
        G<undefined2>(0x060a88d6) = 2;
        const short gearbox = G<short>(G<short>(0x060a88a4) == 0 ? 0x06040022u : 0x06040024u);
        G<short>(0x060a88ac) = gearbox;
        G<short>(0x06040020) = gearbox;
        G<byte>(0x060aa809) = byte(gearbox);
        f_06024bbe();
        f_06016fbc(0x49);
        G<uint>(0x060a8800) = 0x060246deu;
    }
}

// 0x06024574: Time Attack handler, the saved-settings car (0x0604001A = 1; the Car Settings records, 8 bytes each at
// 0x06040064): up/down (0x06024a60) moves through the records (0x06022e7a, 0 to 0x0604002A - 1; kept in 0x0604001E)
// with the car sprite's slide (0x06024d1a) unless there is one record; the record's car (+6) to 0x060AA80A and gearbox
// (+5) to 0x060AA809, shown (0x0602672c, 0x0602573a), sound 0x48. Confirm: 0x060AA811 = 1, the record to 0x0604001C,
// its gearbox, the course from 0x06040026 (also 0x060AA87E), sound 0x49, on to the course (0x060249d0). B: summary
// step 0, 0x060AA811 = 0, the car shown, the selection on the last car (0x060A88FE), sound 0x4D, back to the car list
// (0x060249ae).
void f_06024574() {
    G<undefined2>(0x060a88de) = 0;
    G<undefined2>(0x0604001a) = 1;
    f_06024a60(0);
    if (G<short>(0x060a88c0) != 0) {
        if (G<std::int8_t>(0x0604002a) != 1) {
            G<uint>(0x060a8808) = 0x06024d1au;
            G<short>(0x060a88e4) = short(G<short>(0x060a88e4) + 1);
        }
        G<short>(0x060a88a6) = G<short>(0x060a88a4).get();
        const int record = f_06022e7a(0, G<std::int8_t>(0x0604002a) - 1, 0);
        G<short>(0x060a88a4) = short(record);
        G<short>(0x0604001e) = short(record);
        const std::uint32_t at = std::uint32_t(std::int32_t(short(record))) * 8;
        G<byte>(0x060aa80a) = G<byte>(0x0604006a + at).get();
        G<byte>(0x060aa809) = G<byte>(0x06040069 + at).get();
        f_0602672c(0x060e5180);
        f_0602573a();
        f_06016fbc(0x48);
    }
    const short act = G<short>(0x060a88de);
    if (act == 0) return;
    if (act == 1) {
        G<byte>(0x060aa811) = 1;
        G<undefined2>(0x0604001a) = 1;
        const short record = G<short>(0x060a88a4);
        G<short>(0x0604001c) = record;
        G<byte>(0x060aa809) = G<byte>(0x06040069 + std::uint32_t(std::int32_t(record)) * 8).get();
        const short course = G<short>(0x06040026);
        G<short>(0x060a88a4) = course;
        G<short>(0x060aa87e) = course;
        f_06016fbc(0x49);
        G<uint>(0x060a8800) = 0x060249d0u;
    } else {
        G<undefined2>(0x060a88d6) = 0;
        G<byte>(0x060aa811) = 0;
        f_0602672c(0x060e5180);
        G<short>(0x060a88a4) = short(G<std::int8_t>(0x060a88fe).get());
        f_06016fbc(0x4d);
        G<uint>(0x060a8800) = 0x060249aeu;
    }
}

// 0x060246de: Time Attack handler, the gearbox (0x060A88AC, 0 or 1; 0x06022e7a with `which` 1): kept in 0x060AA809,
// 0x06040020 and the car's slot (0x06040022 / 0x06040024), shown (0x06025afc), sound 0x48. Confirm: the course (from
// 0x06040026; sound 0x49, 0x060249d0); B: back to the car (sound 0x4D, 0x060243d6). Either clears the highlight
// (0x06024c20).
void f_060246de() {
    G<undefined2>(0x060a88de) = 0;
    f_06024a60(0);
    if (G<short>(0x060a88c0) != 0) {
        const int gearbox = f_06022e7a(1, 1, 0);
        G<byte>(0x060aa809) = byte(gearbox);
        G<short>(0x06040020) = short(gearbox);
        G<short>(G<short>(0x060a88a4) == 0 ? 0x06040022u : 0x06040024u) = short(gearbox);
        f_06025afc();
        f_06016fbc(0x48);
    }
    const short act = G<short>(0x060a88de);
    if (act == 0) return;
    if (act == 1) {
        G<byte>(0x060aa811) = 0;
        G<short>(0x060a88a4) = G<short>(0x06040026).get();
        G<short>(0x060aa87e) = G<short>(0x06040026).get();
        f_06016fbc(0x49);
        G<uint>(0x060a8800) = 0x060249d0u;
    } else {
        G<undefined2>(0x060a88d6) = 0;
        f_06016fbc(0x4d);
        G<uint>(0x060a8800) = 0x060243d6u;
    }
    f_06024c20();
}

// 0x060247ce: Time Attack handler, the course: up/down (0x06024a60; 0x06024a48 the button combination) moves through
// the courses (0x06022e7a, 0 to 0x060A8901; kept in 0x06040026 and 0x060AA87E), slides the course sprite (0x0602542a),
// shows its record (0x06024c6c) and name (0x0602573a), sound 0x48. Confirm: the summary step (0x060A88D6 = 4) with the
// saved mode (0x06040028), sound 0x49, 0x060249fe. B: clear the record panel (0x0602608c), sound 0x4D, back to the
// gearbox slide (0x060249d0).
void f_060247ce() {
    G<undefined2>(0x060a88de) = 0;
    f_06024a60(0);
    f_06024a48();
    if (G<short>(0x060a88c0) != 0) {
        G<uint>(0x060a8808) = 0x0602542au;
        G<short>(0x060a88e4) = short(G<short>(0x060a88e4) + 1);
        G<short>(0x060a88a6) = G<short>(0x060a88a4).get();
        const int course = f_06022e7a(0, G<std::int8_t>(0x060a8901), 0);
        G<short>(0x060a88a4) = short(course);
        G<short>(0x060aa87e) = short(course);
        G<short>(0x06040026) = short(course);
        f_06024c6c();
        f_0602573a();
        f_06016fbc(0x48);
    }
    const short act = G<short>(0x060a88de);
    if (act == 0) return;
    if (act == 1) {
        G<undefined2>(0x060a88d6) = 4;
        G<short>(0x060a88a4) = G<short>(0x06040028).get();
        f_06016fbc(0x49);
        G<uint>(0x060a8800) = 0x060249feu;
    } else {
        G<byte>(0x060aa82e) = 0;
        f_0602608c();
        f_06016fbc(0x4d);
        G<uint>(0x060a8800) = 0x060249d0u;
    }
}

// 0x060248c6: Time Attack handler, the mode (0x06022e7a, 0 or 1; kept in 0x06040028; race kind 0x060AA860 4, or 6 for
// mode 1), its record (0x06024c6c) and name (0x0602573a), sound 0x48. Confirm: sound 0x4E, start (0x06024a12). B: the
// course again (0x06040026), sound 0x4D, 0x060249fe.
void f_060248c6() {
    G<undefined2>(0x060a88de) = 0;
    f_06024a60(0);
    if (G<short>(0x060a88c0) != 0) {
        G<short>(0x060a88a6) = G<short>(0x060a88a4).get();
        const int mode = f_06022e7a(0, 1, 0);
        G<short>(0x060a88a4) = short(mode);
        G<short>(0x06040028) = short(mode);
        G<undefined2>(0x060aa860) = mode == 1 ? 6 : 4;
        f_06024c6c();
        f_0602573a();
        f_06016fbc(0x48);
    }
    const short act = G<short>(0x060a88de);
    if (act == 0) return;
    if (act == 1) {
        f_06016fbc(0x4e);
        G<uint>(0x060a8800) = 0x06024a12u;
    } else {
        G<byte>(0x060aa82e) = 0;
        G<short>(0x060a88a4) = G<short>(0x06040026).get();
        f_06016fbc(0x4d);
        G<uint>(0x060a8800) = 0x060249feu;
    }
}

// 0x06024994: Time Attack handler, back to the menus: fade out (0 to 255 by 17), then 0x0602767e.
void f_06024994() {
    f_0602253c(0, 0xff, 17);
    G<uint>(0x060a8800) = 0x0602767eu;
}

// 0x060249ae: Time Attack handler, the Tuned CAR chosen (or B from its record list): slide the car sprite out (0x06024d1a), then the course with
// the cursor's slide (0x060A88B2 = 1, step -0x19) at 0x06024e18.
void f_060249ae() {
    G<uint>(0x060a8808) = 0x06024d1au;
    G<short>(0x060a88e4) = short(G<short>(0x060a88e4) + 1);
    G<undefined2>(0x060a88b2) = 1;
    G<undefined2>(0x060a88cc) = 0xffe7;
    G<uint>(0x060a8800) = 0x06024e18u;
}

// 0x060249d0: Time Attack handler: after B, clear the gearbox panel (0x25E38AC2, 9 x 7); the cursor's slide (0x060A88B2
// = 1, step -0x19), then 0x06024f9a.
void f_060249d0() {
    if (G<short>(0x060a88de) == -1) f_0601d986(0, P<undefined2>(0x25e38ac2), 0x00090007);
    G<undefined2>(0x060a88b2) = 1;
    G<undefined2>(0x060a88cc) = 0xffe7;
    G<uint>(0x060a8800) = 0x06024f9au;
}

// 0x060249fe: Time Attack handler: the cursor's slide (0x060A88B2 = 1, step -0x19), then 0x06025268.
void f_060249fe() {
    G<undefined2>(0x060a88b2) = 1;
    G<undefined2>(0x060a88cc) = 0xffe7;
    G<uint>(0x060a8800) = 0x06025268u;
}

// 0x06024a12: Time Attack handler, start: race kind 6 for mode 1; with the Tuned CAR its record's settings (0x06025478); fade
// out (0 to 255 by 17), then 0x0602769c.
void f_06024a12() {
    if (G<short>(0x06040028) == 1) G<undefined2>(0x060aa860) = 6;
    if (G<short>(0x0604001a) == 1) f_06025478();
    f_0602253c(0, 0xff, 17);
    G<uint>(0x060a8800) = 0x0602769cu;
}

// 0x06024a48: with buttons 0x220 held together (0x060AA990) on a selection screen, set bit 0 of 0x060AA82E.
void f_06024a48() {
    if (G<short>(0x060aa990) == 0x220) G<byte>(0x060aa82e) = byte(G<byte>(0x060aa82e) | 1);
}

// 0x06024a60: a menu screen's pad (0x0602d524 with repeat, kept in 0x060A8810): the vertical step 0x060A88C0 (up -1,
// down +1; `mode` 0 or 2) and the horizontal 0x060A88C4 (left -1, right +1; `mode` 1 or 2; with mode 2 counted on
// from the vertical one, as the SH-2 code does); 0x060A88DE = -1 for B, 1 for A, C or Start.
void f_06024a60(int mode) {
    const std::uint32_t pad = std::uint32_t(f_0602d524(0));
    G<short>(0x060a88c0) = 0;
    G<short>(0x060a88c4) = 0;
    G<uint>(0x060a8810) = pad;
    int r4 = 0;
    bool horizontal = mode != 0;
    if (mode != 1) {
        if (pad & 0x1000) G<short>(0x060a88c0) = short(--r4);
        if (pad & 0x2000) {
            G<short>(0x060a88c0) = short(++r4);
            horizontal = mode == 2;
        }
    }
    if (horizontal) {
        if (pad & 0x4000) G<short>(0x060a88c4) = short(--r4);
        if (pad & 0x8000) G<short>(0x060a88c4) = short(++r4);
    }
    const std::uint32_t held = G<uint>(0x060a8810);
    if (held & 0x100) G<short>(0x060a88de) = -1;
    if (held & 0xe00) G<short>(0x060a88de) = 1;
}

// 0x06024aec: as 0x06024a60 for pad 2 (0x0602d524(1)): the vertical step 0x060A88C2 and the action 0x060A88E0 (the
// horizontal one still in 0x060A88C4, the pad in 0x060A8810).
void f_06024aec(int mode) {
    const std::uint32_t pad = std::uint32_t(f_0602d524(1));
    G<short>(0x060a88c2) = 0;
    G<short>(0x060a88c4) = 0;
    G<uint>(0x060a8810) = pad;
    int r4 = 0;
    bool horizontal = mode != 0;
    if (mode != 1) {
        if (pad & 0x1000) G<short>(0x060a88c2) = short(--r4);
        if (pad & 0x2000) {
            G<short>(0x060a88c2) = short(++r4);
            horizontal = mode == 2;
        }
    }
    if (horizontal) {
        if (pad & 0x4000) G<short>(0x060a88c4) = short(--r4);
        if (pad & 0x8000) G<short>(0x060a88c4) = short(++r4);
    }
    const std::uint32_t held = G<uint>(0x060a8810);
    if (held & 0x100) G<short>(0x060a88e0) = -1;
    if (held & 0xe00) G<short>(0x060a88e0) = 1;
}

// 0x06024b7c: whether the extra car, the Lancia Stratos, is unlocked (bit 2 of 0x06040062: set by 0x06006a18 for a
// Championship won at Lakeside on an Arcade difficulty above Easy).
bool f_06024b7c() { return (G<byte>(0x06040062) & 4) != 0; }

// 0x06024b8e: whether the extra course, Lakeside, is open outside the Championship (bit 1 of 0x06040062: set by
// 0x06006a18 for 1st place at Mountain in the Championship).
bool f_06024b8e() { return (G<byte>(0x06040062) & 2) != 0; }

// 0x06024ba0: the Car Settings records in use (the "Tuned CAR" entries A-C; older comments say "extra courses"):
// 0x0604002A = the position of the highest bit set in 0x06040063 (0 when none; the
// byte is read sign-extended, so bit 7 counts to 32); whether any is set.
bool f_06024ba0() {
    std::uint32_t bits = std::uint32_t(std::int32_t(G<std::int8_t>(0x06040063)));
    byte n = 0;
    const bool any = bits != 0;
    while (bits != 0) {
        bits >>= 1;
        ++n;
    }
    G<byte>(0x0604002a) = n;
    return any;
}

// 0x06024bbe: the gearbox panel (0x06025afc) and its highlight window: the corners for the car (tables at 0x06024C04 /
// 0x06024C10, 4 bytes a car) into 0x060AA8A0.. and 0x060A8894..; the window's colour words 0x060AA8B0.. 0x202, 2, 0, 0.
void f_06024bbe() {
    f_06025afc();
    const std::uint32_t i = std::uint32_t(std::int32_t(G<short>(0x060a88a4))) * 4;
    const ushort a = G<ushort>(0x06024c10 + i), b = G<ushort>(0x06024c12 + i);
    const ushort c = G<ushort>(0x06024c04 + i), d = G<ushort>(0x06024c06 + i);
    G<ushort>(0x060aa8a2) = a;
    G<ushort>(0x060a8896) = a;
    G<ushort>(0x060aa8a6) = b;
    G<ushort>(0x060a889a) = b;
    G<ushort>(0x060aa8a0) = c;
    G<ushort>(0x060a8894) = c;
    G<ushort>(0x060aa8a4) = d;
    G<ushort>(0x060a8898) = d;
    G<undefined2>(0x060aa8b0) = 0x202;
    G<undefined2>(0x060aa8b2) = 2;
    G<undefined2>(0x060aa8b4) = 0;
    G<undefined2>(0x060aa8b6) = 0;
}

// 0x06024c20: clear the highlight window (0x060A8894.., 0x060AA8A0.., 0x060AA8B0..).
void f_06024c20() {
    for (std::uint32_t a : {0x060a8894u, 0x060a8896u, 0x060a8898u, 0x060a889au, 0x060aa8a0u, 0x060aa8a2u, 0x060aa8a4u,
                            0x060aa8a6u, 0x060aa8b0u, 0x060aa8b2u, 0x060aa8b4u, 0x060aa8b6u})
        G<undefined2>(a) = 0;
}

// 0x06024c6c: the record panel: its labels (0x06024ce2), then from the race's time table (0x0602c9e8(0), r0) the
// times at +0 (row 0x25E38BC2; not for mode 1 in the summary, 0x060A88D6 == 4 and 0x060A88A4 == 1) and +40 (row
// 0x25E38AC2) (0x06024caa).
void f_06024c6c() {
    f_06024ce2();
    const std::uint32_t times = std::uint32_t(f_0602c9e8(0));
    if (G<short>(0x060a88d6) != 4 || G<short>(0x060a88a4) != 1) f_06024caa(0x25e38bc2, 0x25e38c42, times);
    f_06024caa(0x25e38ac2, 0x25e38b42, times + 40);
}

// 0x06024caa: one time on the record panel: the BCD bytes at +1 (low digit only), +2 and +3 of `time` (r2) as
// two-cell-high digits (character 0x6002 + 4 a digit; the lower half +2) at `top` (r9) / `bottom` (r10), 6 bytes a
// field.
void f_06024caa(uint top, uint bottom, uint time) {
    const auto high = [&](int v) {
        const int c = ((v & 0xf0) >> 2) + 0x6002;
        G<short>(top) = short(c);
        G<short>(bottom) = short(c + 2);
    };
    const auto low = [&](int v) {
        const int c = (v & 0xf) * 4 + 0x6002;
        G<short>(top + 2) = short(c);
        G<short>(bottom + 2) = short(c + 2);
    };
    low(G<std::int8_t>(time + 1));
    for (std::uint32_t i = 2; i <= 3; ++i) {
        top += 6;
        bottom += 6;
        const int v = G<std::int8_t>(time + i);
        high(v);
        low(v);
    }
}

// 0x06024ce2: the record panel's labels: 7 x 2 cells from 0x06024D0C (character base 0x6002) at 0x25E38AC4 and
// 0x25E38BC4 (0x060056d4).
void f_06024ce2() {
    f_060056d4(P<byte>(0x06024d0c), P<undefined2>(0x25e38ac4), 7, 2, 0x6002);
    f_060056d4(P<byte>(0x06024d0c), P<undefined2>(0x25e38bc4), 7, 2, 0x6002);
}

// 0x06024d1a: sprite handler, the car sprite at 0x060A8858 slides left by 0x30 to X -0x15E, then back (0x06024d3a).
void f_06024d1a() {
    if (f_0602686e(-0x30, 0x060a8858, -0x15e)) G<uint>(0x060a8808) = 0x06024d3au;
}

// 0x06024d3a: sprite handler, the car sprite slides right by 0x30 to X -0x80; then one slide fewer pending (0x060A88E4).
void f_06024d3a() {
    if (!f_06026848(0x30, 0x060a8858, -0x80)) return;
    const short n = short(G<short>(0x060a88e4) - 1);
    G<short>(0x060a88e4) = n;
    if (n != 0) G<uint>(0x060a8808) = 0x06024d3au;
}

// 0x06024e18: Time Attack handler, the rows slide out between the car list and the saved-settings car (from 0x060249ae):
// the row pairs from line 13 down to -0xA0 (step +2 a row). At the end: the selection is the record 0x0604001E going
// on (0x060A88DE == 1), else the settings car's place in the car list (3 with the Stratos unlocked, 0x06024b7c,
// else 2); the panel (0x06025ba8) and the name (0x0602573a); then the slide in (0x06024f18, step negated).
void f_06024e18() {
    const MenuSlide s = slide_row_pairs(false, -0xa0, 2);
    if (!s.done) {
        menu_slide_grow(s, false);
        return;
    }
    if (G<short>(0x060a88de) == 1) {
        G<short>(0x060a88a4) = G<short>(0x0604001e).get();
        G<undefined2>(0x060a88a6) = 0;
    } else {
        G<undefined2>(0x060a88a6) = 0;
        G<undefined2>(0x060a88a4) = f_06024b7c() ? 3 : 2;
    }
    f_06025ba8();
    f_0602573a();
    G<uint>(0x060a8800) = 0x06024f18u;
    G<short>(0x060a88cc) = short(-G<short>(0x060a88cc));
    G<undefined2>(0x060a88b2) = 1;
}

// 0x06024f18: Time Attack handler, the rows slide in (row pairs from line 13 up to 0, step -1 a row). At the end the
// saved-settings car (0x06024574) going on, else the car list (0x060243d6); 0x060A88DE = 0.
void f_06024f18() {
    const MenuSlide s = slide_row_pairs(true, 0, -1);
    if (s.done) {
        G<uint>(0x060a8800) = G<short>(0x060a88de) == 1 ? 0x06024574u : 0x060243d6u;
        G<undefined2>(0x060a88de) = 0;
    }
    menu_slide_grow(s, true);
}

// 0x06024f9a: Time Attack handler, the panel slides out to the course: going on (0x060A88DE above 0) the car sprite
// (0x060A8858, to -0x15E), going back the course sprites (0x060A8830 / 0x060A8834 left to -0x11C / -0x12C,
// 0x060A8838 right to 0xB4); the title (0x060A882C, to -0x15E); the rows down to -0xA0 (step +2 a row). At the end:
// summary step 0x060A88D6 (3 going on, else 0x0604001A), the course panel (0x06025cf4), the course (0x06040026 going
// on, else the car 0x0604001C) and its name (0x0602573a); then the slide in (0x0602513c) with step 1 - step.
void f_06024f9a() {
    const int step = G<short>(0x060a88cc);
    if (G<short>(0x060a88de) > 0) {
        f_0602686e(step, 0x060a8858, -0x15e);
    } else {
        f_0602686e(step, 0x060a8830, -0x11c);
        f_0602686e(step, 0x060a8834, -0x12c);
        f_06026848(-step, 0x060a8838, 0xb4);
    }
    f_0602686e(step, 0x060a882c, -0x15e);
    const MenuSlide s = menu_slide_rows(false, -0xa0, 2);
    if (!s.done) {
        menu_slide_grow(s, false);
        return;
    }
    G<short>(0x060a88d6) = G<short>(0x060a88de) > 0 ? short(3) : G<short>(0x0604001a).get();
    f_06025cf4();
    G<short>(0x060a88a4) = G<short>(G<short>(0x060a88de) == 1 ? 0x06040026u : 0x0604001cu).get();
    G<undefined2>(0x060a88a6) = 0;
    f_0602573a();
    G<uint>(0x060a8800) = 0x0602513cu;
    G<short>(0x060a88cc) = short(1 - G<short>(0x060a88cc));
    G<undefined2>(0x060a88b2) = 1;
}

}  // namespace stratos::game
