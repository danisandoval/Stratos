// Ported functions at 0x06025000-0x06025FFF.
#include "game/functions.h"
#include "game/menu_slide.h"

namespace stratos::game {

// 0x0602513c: Time Attack handler, the panel slides in: going on (0x060A88DE above 0) the course sprites (0x060A8830 /
// 0x060A8834 right to -0x70 / -0x80, 0x060A8838 left to 0), going back the car sprite (0x060A8858, to -0x80); the
// title (0x060A882C, to -0x3C); the rows up to 0 (step -1 a row). At the end: the course (record 0x06024c6c,
// 0x060247ce) going on, else the car (0x060243d6, or the Tuned CAR's record list 0x06024574 when 0x0604001A is set).
void f_0602513c() {
    const int step = G<short>(0x060a88cc);
    if (G<short>(0x060a88de) > 0) {
        f_06026848(step, 0x060a8830, -0x70);
        f_06026848(step, 0x060a8834, -0x80);
        f_0602686e(-step, 0x060a8838, 0);
    } else {
        f_06026848(step, 0x060a8858, -0x80);
    }
    f_06026848(step, 0x060a882c, -0x3c);
    const MenuSlide s = menu_slide_rows(true, 0, -1);
    if (s.done) {
        if (G<short>(0x060a88de) == 1) {
            f_06024c6c();
            G<uint>(0x060a8800) = 0x060247ceu;
        } else {
            G<uint>(0x060a8800) = G<short>(0x0604001a) == 0 ? 0x060243d6u : 0x06024574u;
        }
    }
    menu_slide_grow(s, true);
}

// 0x06025268: Time Attack handler, the rows slide out to the summary (down to -0xA0, step +2 a row). At the end:
// going on the summary (0x060A88D6 = 4, the mode 0x06040028), going back the course (0x060A88D6 = 3, 0x06040026, also
// 0x060AA87E); the summary panel (0x06025f7c) and the name (0x0602573a); then the slide in (0x0602537a, step negated).
void f_06025268() {
    const MenuSlide s = menu_slide_rows(false, -0xa0, 2);
    if (!s.done) {
        menu_slide_grow(s, false);
        return;
    }
    if (G<short>(0x060a88de) == 1) {
        G<undefined2>(0x060a88d6) = 4;
        G<short>(0x060a88a4) = G<short>(0x06040028).get();
    } else {
        G<undefined2>(0x060a88d6) = 3;
        const short course = G<short>(0x06040026);
        G<short>(0x060a88a4) = course;
        G<short>(0x060aa87e) = course;
    }
    G<undefined2>(0x060a88a6) = 0;
    f_06025f7c();
    f_0602573a();
    G<uint>(0x060a8800) = 0x0602537au;
    G<short>(0x060a88cc) = short(-G<short>(0x060a88cc));
    G<undefined2>(0x060a88b2) = 1;
}

// 0x0602537a: Time Attack handler, the rows slide in (up to 0, step -1 a row). At the end the record (0x06024c6c) and
// going on the mode (0x060248c6), going back the course (race kind 4, 0x060247ce).
void f_0602537a() {
    const MenuSlide s = menu_slide_rows(true, 0, -1);
    if (s.done) {
        f_06024c6c();
        if (G<short>(0x060a88de) == 1) {
            G<uint>(0x060a8800) = 0x060248c6u;
        } else {
            G<undefined2>(0x060aa860) = 4;
            G<uint>(0x060a8800) = 0x060247ceu;
        }
        G<undefined2>(0x060a88de) = 0;
    }
    menu_slide_grow(s, true);
}

// 0x0602542a: sprite handler, the course sprite at 0x060A8834 slides left by 0x19 to X -0xA0, then is put at
// (-0x148, 0x49) and slides back (0x0602544e).
void f_0602542a() {
    if (!f_0602686e(-0x19, 0x060a8834, -0xa0)) return;
    G<uint>(0x060a8808) = 0x0602544eu;
    G<uint>(0x060a8834) = 0xfeb80049u;
}

// 0x0602544e: sprite handler, the course sprite slides right by 0x19 to X -0x80; then one slide fewer pending
// (0x060A88E4).
void f_0602544e() {
    if (!f_06026848(0x19, 0x060a8834, -0x80)) return;
    const short n = short(G<short>(0x060a88e4) - 1);
    G<short>(0x060a88e4) = n;
    if (n != 0) G<uint>(0x060a8808) = 0x0602544eu;
}

// 0x06025478: the Tuned CAR's settings from its Car Settings record (0x0604001C) at 0x06040064 (8 bytes a record): car
// 0x060AA80A, gearbox 0x060AA809, 0x060AA817..0x060AA81B; 0x060AA811 = 1, 0x060AA816 = 0.
void f_06025478() {
    G<byte>(0x060aa811) = 1;
    G<byte>(0x060aa816) = 0;
    const std::uint32_t e = 0x06040064 + std::uint32_t(std::int32_t(G<short>(0x0604001c))) * 8;
    G<byte>(0x060aa80a) = G<byte>(e + 6).get();
    G<byte>(0x060aa809) = G<byte>(e + 5).get();
    G<byte>(0x060aa817) = G<byte>(e + 1).get();
    G<byte>(0x060aa818) = G<byte>(e + 2).get();
    G<byte>(0x060aa819) = G<byte>(e + 3).get();
    G<byte>(0x060aa81a) = G<byte>(e + 4).get();
    G<byte>(0x060aa81b) = G<byte>(e + 7).get();
}

// 0x0602552c: the Time Attack screen (menu choice 1): from the disc TM_ATT0.DAT (sources biased by 0xFDA35000), else
// the three packed lists at 0x060255E8; the name blocks at 0x06025618; with the Stratos (0x06024b7c) those at
// 0x06025690; with a Car Settings record (0x06024ba0) those at 0x06025670 (0x06025680 with the Stratos too); the longword
// copies at 0x060256A0; the name blocks and copies at 0x060256EC.
void f_0602552c() {
    std::uint32_t bias = 0;
    if ((G<byte>(0x060aa803) & 0x10) != 0) {
        f_0600f354(P<char>(0x0602570c));
        bias = 0xfda35000u;
    } else {
        std::uint32_t list = 0x060255e8;
        list = f_060227c8(list, bias);
        list = f_060227c8(list, bias);
        f_060227c8(list, bias);
    }
    f_060227e4(0x06025618, bias);
    const bool car = f_06024b7c();
    if (car) f_060227e4(0x06025690, bias);
    if (f_06024ba0()) f_060227e4(car ? 0x06025680u : 0x06025670u, bias);
    f_06022832(0x060256a0, bias);
    f_06022832(f_060227e4(0x060256ec, bias), bias);
}

// 0x06025718: the Time Attack palette cycle block at 0x060E5980: 0x060B8800 into 0x060B8400 with 0x060B8E00 and
// 0x060B8A00, 0x100 colours, index and phase 0 (as 0x060236f4).
void f_06025718() {
    constexpr std::uint32_t c = 0x060e5980;
    G<uint>(c) = 0;
    G<uint>(c + 4) = 0x060b8400u;
    G<uint>(c + 8) = 0x060b8800u;
    G<uint>(c + 12) = 0x060b8e00u;
    G<uint>(c + 16) = 0x100u;
    G<uint>(c + 20) = 0;
    G<uint>(c + 24) = 0x060b8a00u;
    G<uint>(c + 28) = 0;
}

// 0x0602573a: the Time Attack name rows: the previous choice's (0x060A88A6, lists at 0x060257E0), then the current
// one's (0x060A88A4, lists at 0x060257CC), by the step 0x060A88D6 (step 0 counts as 2 with the extra car).
void f_0602573a() {
    const std::uint32_t bias = (G<byte>(0x060aa803) & 0x10) != 0 ? 0xfda35000u : 0u;
    std::int32_t step = G<short>(0x060a88d6);
    if (step == 0 && f_06024b7c()) step += 2;
    const std::uint32_t current =
        G<uint>(0x060257cc + std::uint32_t(step) * 4) + std::uint32_t(std::int32_t(G<short>(0x060a88a4))) * 4;
    const std::uint32_t previous =
        G<uint>(0x060257e0 + std::uint32_t(step) * 4) + std::uint32_t(std::int32_t(G<short>(0x060a88a6))) * 4;
    f_060227e4(G<uint>(previous), bias);
    f_060227e4(G<uint>(current), bias);
}

// 0x06025afc: the gearbox panel: one name block from the list at 0x06025B60, picked by the gearbox (0x06025B5C) and
// the car (0x06025B54) offsets (0x06022800).
void f_06025afc() {
    const std::int32_t gearbox = G<short>(0x06025b5c + std::uint32_t(std::int32_t(G<short>(0x060a88ac))) * 2);
    const std::int32_t car = G<short>(0x06025b54 + std::uint32_t(std::int32_t(G<short>(0x060a88a4))) * 2);
    const std::uint32_t bias = (G<byte>(0x060aa803) & 0x10) != 0 ? 0xfda35000u : 0u;
    f_06022800(0x06025b60 + std::uint32_t(gearbox + car), bias);
}

// 0x06025ba8: the saved-settings car's panel: clear 0x25E3863E (11 x 8 cells), then its name blocks (0x060227e4):
// going on (0x060A88DE == 1) those at 0x06025C34 and 0x060260f6; else those at 0x06025C98 (0x06025CC0 with the extra
// car unlocked, 0x06024b7c) and 0x060260b4.
void f_06025ba8() {
    f_0601d986(0, P<undefined2>(0x25e3863e), 0x000b0008);
    const std::uint32_t bias = (G<byte>(0x060aa803) & 0x10) != 0 ? 0xfda35000u : 0u;
    const bool on = G<short>(0x060a88de) == 1;
    const std::uint32_t list = on ? 0x06025c34u : f_06024b7c() ? 0x06025cc0u : 0x06025c98u;
    f_060227e4(list, bias);
    if (on)
        f_060260f6();
    else
        f_060260b4();
}

// 0x06025cf4: the course panel: clear 0x25E384AC (22 x 12 cells), then its name blocks (0x060227e4): going on
// (0x060A88DE == 1) those at 0x06025DB0 and the row clear 0x06026144; else with the Tuned CAR (0x0604001A) those at
// 0x06025E08 and 0x060260f6; else those at 0x06025EA8 (0x06025F0C with the Stratos unlocked) and 0x060260b4.
void f_06025cf4() {
    f_0601d986(0, P<undefined2>(0x25e384ac), 0x0016000c);
    const std::uint32_t bias = (G<byte>(0x060aa803) & 0x10) != 0 ? 0xfda35000u : 0u;
    const bool on = G<short>(0x060a88de) == 1;
    const bool extra = G<short>(0x0604001a) != 0;
    std::uint32_t list = 0x06025e08;
    if (on)
        list = 0x06025db0;
    else if (!extra)
        list = f_06024b7c() ? 0x06025f0cu : 0x06025ea8u;
    f_060227e4(list, bias);
    if (on)
        f_06026144();
    else if (!extra)
        f_060260b4();
    else
        f_060260f6();
}

// 0x06025f7c: the summary panel: clear 0x25E384AC (22 x 12 cells), then its name blocks (0x060227e4) at 0x06025FE8
// going on (0x060A88DE == 1), else at 0x06026034 and, going back (-1), the row clear 0x06026144.
void f_06025f7c() {
    f_0601d986(0, P<undefined2>(0x25e384ac), 0x0016000c);
    const std::uint32_t bias = (G<byte>(0x060aa803) & 0x10) != 0 ? 0xfda35000u : 0u;
    f_060227e4(G<short>(0x060a88de) == 1 ? 0x06025fe8u : 0x06026034u, bias);
    if (G<short>(0x060a88de) == -1) f_06026144();
}

}  // namespace stratos::game
