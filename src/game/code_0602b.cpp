// Ported functions at 0x0602B000-0x0602BFFF: the 2P select's course, handicap and head start panels.
#include "game/functions.h"

namespace stratos::game {

namespace {
// The name-block bias of the 2P select's lists: 0xFD9D5C20 when they came from the disc (bit 4 of 0x060AA803).
std::uint32_t battle_bias() { return (G<byte>(0x060aa803) & 0x10) != 0 ? 0xfd9d5c20u : 0u; }

// One 16-bit name block list (0x060227e4) with the 2P select's bias; returns the end of the list.
std::uint32_t names(std::uint32_t list) { return f_060227e4(list, battle_bias()); }

// One digit (the name block at `table` + 4 x `digit`) at `dst` (0x0601d938, names + 0x7000).
void digit(std::uint32_t table, int value, std::uint32_t dst) {
    f_0601d938(G<uint>(table + std::uint32_t(value) * 4) + battle_bias(), dst, 0x7000);
}
}  // namespace

// 0x0602b052: the course panel: the players' panels cleared (0x25E38416 23 x 2, 0x25E385B6 14 x 11, 0x25E2ED18 14 x 9);
// its names (0x0602C054 going on; else 0x0602C0C4 with player 2's extra car, 0x0602C164 / 0x0602C1C8 with the
// extra car unlocked). Going on the extra course line (0x0602b6a4); else the players' car lists again (player 2's
// rows 0x0602b5be / 0x0602b65c; player 1's names 0x0602BED4 with its extra car, else 0x0602BF38 / 0x0602BF60, and
// rows 0x0602b506 / 0x0602b60a).
void f_0602b052() {
    f_0601d986(0, P<undefined2>(0x25e38416), 0x00170002);
    f_0601d986(0, P<undefined2>(0x25e385b6), 0x000e000b);
    f_0601d9a6(0, 0x25e2ed18, 0x000e0009);
    const bool on = G<short>(0x060a88de) == 1;
    names(on                                  ? 0x0602c054u
          : G<std::int8_t>(0x0604002e) != 0   ? 0x0602c0c4u
          : G<std::int8_t>(0x060a88fc) == 0   ? 0x0602c164u
                                              : 0x0602c1c8u);
    if (G<short>(0x060a88de) == 1) {
        f_0602b6a4();
        return;
    }
    if (G<std::int8_t>(0x0604002e) == 0) f_0602b5be();
    else f_0602b65c();
    const std::uint32_t list = G<std::int8_t>(0x0604002d) != 0   ? 0x0602bed4u
                               : G<std::int8_t>(0x060a88fc) == 0 ? 0x0602bf38u
                                                                 : 0x0602bf60u;
    f_06022816(list, battle_bias());
    if (G<std::int8_t>(0x0604002d) == 0) f_0602b506();
    else f_0602b60a();
}

// 0x0602b1cc: the handicap panel: cleared (0x25E38414 26 x 3, 0x25E38536 14 x 11); its names (0x0602C238 going on,
// else the course's 0x0602C054); back to the course the extra course line (0x0602b6a4).
void f_0602b1cc() {
    f_0601d986(0, P<undefined2>(0x25e38414), 0x001a0003);
    f_0601d986(0, P<undefined2>(0x25e38536), 0x000e000b);
    names(G<short>(0x060a88de) == 1 ? 0x0602c238u : 0x0602c054u);
    if (G<short>(0x060a88de) == -1) f_0602b6a4();
}

// 0x0602b240: the head start panel: cleared (0x25E38414 26 x 3, 0x25E384B6 14 x 13); going on its value (0x0602b362,
// 0x0602b3dc) and names (0x0602C290), else the handicap's (0x0602C238).
void f_0602b240() {
    f_0601d986(0, P<undefined2>(0x25e38414), 0x001a0003);
    f_0601d986(0, P<undefined2>(0x25e384b6), 0x000e000d);
    if (G<short>(0x060a88de) == 1) {
        f_0602b362();
        f_0602b3dc();
        names(0x0602c290);
    } else {
        names(0x0602c238);
    }
}

// 0x0602b2ca: the last choice's panel: cleared (0x25E38414 26 x 3, 0x25E38536 14 x 13); going on its names
// (0x0602C2AC), back the head start's value (0x0602b362, 0x0602b3dc) and names (0x0602C290).
void f_0602b2ca() {
    f_0601d986(0, P<undefined2>(0x25e38414), 0x001a0003);
    f_0601d986(0, P<undefined2>(0x25e38536), 0x000e000d);
    if (G<short>(0x060a88de) == 1) {
        names(0x0602c2ac);
    } else {
        f_0602b362();
        f_0602b3dc();
        names(0x0602c290);
    }
}

// 0x0602b346: the handicap value's names (0x0602C2D4).
void f_0602b346() { names(0x0602c2d4); }

// 0x0602b362: the head start's value (|0x0604003D| seconds): cleared (0x25E3873E, 4 x 2); one digit (table 0x0602C604)
// at 0x25E38740, or the ones (table 0x0602C62C) at 0x25E38742 and the tens (table 0x0602C654, from 1) at 0x25E3873E.
void f_0602b362() {
    f_0601d986(0, P<undefined2>(0x25e3873e), 0x00040002);
    int v = G<std::int8_t>(0x0604003d);
    if (v < 0) v = -v;
    if (v < 10) {
        digit(0x0602c604, v, 0x25e38740);
        return;
    }
    int tens = 0;
    do {
        v -= 10;
        ++tens;
    } while (v >= 10);
    digit(0x0602c62c, v, 0x25e38742);
    digit(0x0602c654, tens - 1, 0x25e3873e);
}

// 0x0602b3dc: the head start's arrows: which player gets it (0x0604003D: none 0x0602C5C4 and its next list; player 1
// 0x0602C434 and 0x0602C5C4 + 16; player 2 0x0602C5C4 and 0x0602C434 + 16); the up/down marks (0x0602C660 and
// + 16), one cleared at the ends (30: 0x25E386C0, -30: 0x25E38840; 2 x 1).
void f_0602b3dc() {
    const int v = G<std::int8_t>(0x0604003d);
    if (v == 0) {
        names(names(0x0602c5c4));
    } else if (v > 0) {
        names(0x0602c434);
        names(0x0602c5c4 + 16);
    } else {
        names(0x0602c5c4);
        names(0x0602c434 + 16);
    }
    if (v == 30) {
        f_0601d986(0, P<undefined2>(0x25e386c0), 0x00020001);
        names(0x0602c660 + 16);
    } else if (v == -30) {
        f_0601d986(0, P<undefined2>(0x25e38840), 0x00020001);
        names(0x0602c660);
    } else {
        names(0x0602c660);
        names(0x0602c660 + 16);
    }
}

// 0x0602b490: the handicap value (0x0604003B, 1 to 9): its digit (table 0x0602C604) at 0x25E38940 and the up/down
// marks (0x0602C6A0 and the next list), one cleared at the ends (1: 0x25E38A40, 9: 0x25E388C0; 2 x 1).
void f_0602b490() {
    const int v = G<std::int8_t>(0x0604003b);
    digit(0x0602c604, v, 0x25e38940);
    if (v == 1) {
        f_0601d986(0, P<undefined2>(0x25e38a40), 0x00020001);
        names(0x0602c6a0);
    } else if (v == 9) {
        f_0601d986(0, P<undefined2>(0x25e388c0), 0x00020001);
        names(0x0602c6a0 + 16);
    } else {
        names(names(0x0602c6a0));
    }
}

// 0x0602b506: with no extra course, clear player 1's unused car row (0x25E2F118, or 0x25E2F318 with the extra car;
// 14 x 2, 0x0601d9a6).
void f_0602b506() {
    if (f_06024ba0()) return;
    f_0601d9a6(0, f_06024b7c() ? 0x25e2f318u : 0x25e2f118u, 0x000e0002);
}

// 0x0602b5be: with no extra course, clear player 2's unused car row (0x25E388B6, or 0x25E389B6 with the extra car).
void f_0602b5be() {
    if (f_06024ba0()) return;
    f_0601d986(0, P<undefined2>(f_06024b7c() ? 0x25e389b6u : 0x25e388b6u), 0x000e0002);
}

// 0x0602b60a: clear player 1's rows past the extra cars (4 - 0x0604002A rows, addresses at 0x0602B64C; 14 x 2).
void f_0602b60a() {
    int n = 4 - G<std::int8_t>(0x0604002a);
    for (std::uint32_t p = 0x0602b64c; n != 0; --n, p += 4) f_0601d9a6(0, G<uint>(p), 0x000e0002);
}

// 0x0602b65c: clear player 2's rows past the extra cars (addresses at 0x0602B694).
void f_0602b65c() {
    int n = 4 - G<std::int8_t>(0x0604002a);
    for (std::uint32_t p = 0x0602b694; n != 0; --n, p += 4) f_0601d986(0, P<undefined2>(G<uint>(p)), 0x000e0002);
}

// 0x0602b6a4: unless bit 1 of 0x06040062 is set (0x06024b8e), clear the extra course line (0x25E388B6, 14 x 3).
void f_0602b6a4() {
    if (!f_06024b8e()) f_0601d986(0, P<undefined2>(0x25e388b6), 0x000e0003);
}

// 0x0602b6c2: the 2P select's course pictures (as 0x06026162 without its first two steps): with bit 4 of
// 0x060AA803 clear, three entries of the list at 0x0602B744 (0x060227c8, bias 0); then the list at 0x0602B774:
// 0x06022816, 0x06022832, 0x06022816 with the bias 0xFDA44000 (bit 4 set; else 0), then 0x060227e4 and 0x06022832
// with the bias 0xFD9D7200 (else 0).
void f_0602b6c2() {
    std::uint32_t bias = 0, bias2 = 0;
    if ((G<byte>(0x060aa803) & 0x10) != 0) {
        bias = 0xfda44000u;
        bias2 = 0xfd9d7200u;
    } else {
        std::uint32_t list = 0x0602b744;
        for (int i = 0; i < 3; ++i) list = f_060227c8(list, bias);
    }
    std::uint32_t list = 0x0602b774;
    list = f_06022816(list, bias);
    list = f_06022832(list, bias);
    list = f_06022816(list, bias);
    list = f_060227e4(list, bias2);
    f_06022832(list, bias2);
}

// 0x0602b7e4: back into the 2 Player Battle select (scene, after its result 0x0603539c; the next scene is the 2P
// select 0x06028a10). With 0x060A88EA clear first 0x06005310, 0x06004600, 0x06015e40, 0x060233ec and the press words
// 0x060AA994 / 0x060AA99A cleared. Then 0x0601d6c8, 0x0601aba2, the menu set (0x0601add8), 0x060183d4, the two preview
// cars (0x06026510, 0x0602672c / 0x06026734), VDP2 registers (BGON 0x1D, the priorities, colour RAM offsets 0x404,
// 0x25F80050 from 0x0602BAB8), the scroll words (0x060AA868 = 0x100), sound set 3 with request 71, the menu screen
// (0x0602358c when the word at 0x060AAAD8 is 0: the SH-2 code reads it through the r1 that 0x060173ac leaves, not
// 0x060A88EA), 0x0602aa0c, 0x060A88EA = 0, the preview offsets, a fade in (0x0602253c from 0xFF to 0 by -18), BGON
// 0x1F; then once a frame the slave jobs 0x0601d5c0 and 0x0601864a, 0x060225dc, 0x06017580, the light (0x06023c70,
// also as a slave job), the cars (0x0602674c), 0x06023fc4, 0x06017bac, 0x0601b284 and the frame wait, until bit 1 of
// 0x060AA803 (set at once unless bit 5 is); then 0x060A88DE = 0.
void f_0602b7e4() {
    f_06005560();
    if (G<short>(0x060a88ea) == 0) {
        f_06005310();
        f_06004600();
        f_06015e40();
        f_060233ec();
        G<ushort>(0x060aa994) = 0;
        G<ushort>(0x060aa99a) = 0;
    }
    f_0601d6c8();
    f_0601aba2();
    f_0601add8();
    f_060183d4();
    f_06026510();
    f_0602672c(0x060e5180);
    f_06026734(0x060e5580);
    G<short>(0x25f80020) = 0x1d;
    G<short>(0x060aa8e6) = 0x1d;
    G<short>(0x25f800f8) = 0x406;
    G<short>(0x25f800fa) = 0x604;
    G<short>(0x25f800fc) = 2;
    G<short>(0x25f80038) = 0;
    for (std::uint32_t i = 0; i < 4; ++i) G<short>(0x25f800f0 + i * 2) = 0x404;
    for (std::uint32_t i = 0; i < 8; ++i) G<ushort>(0x25f80050 + i * 2) = G<ushort>(0x0602bab8 + i * 2).get();
    G<short>(0x060b9048) = 0xe0;
    G<short>(0x060aa864) = 0;
    G<short>(0x060aa868) = 0x100;
    for (const std::uint32_t a : {0x060aa870u, 0x060aa86cu, 0x060aa876u, 0x060aa874u, 0x060aa87au, 0x060aa878u})
        G<short>(a) = 0;
    f_060173ac(3, 71);
    if (G<short>(0x060aaad8) == 0) f_0602358c();  // r1 = 0x060AAAD8 after 0x060173ac (see above)
    f_0602aa0c();
    G<short>(0x060a88ea) = 0;
    G<uint>(0x060a882c) = 0xffac0016u;
    G<uint>(0x060a883c) = 0x00540016u;
    G<uint>(0x060a8838) = 0xff7effe6u;
    G<uint>(0x060a8840) = 0x0026ffe6u;
    G<uint>(0x060a8858) = 0xff60003cu;
    G<uint>(0x060a885c) = 0x0008003cu;
    f_0602253c(0xff, 0, -18);
    G<short>(0x25f80020) = 0x1f;
    G<short>(0x060aa8e6) = 0x1f;
    f_0600553c();
    do {
        f_06018634();
        f_06017b90(0x0601d5c0);
        f_06017b90(0x0601864a);
        f_060225dc();
        f_06017580();
        if ((G<byte>(0x060aa803) & 0x20) == 0) G<byte>(0x060aa803) = byte(G<byte>(0x060aa803) | 2);
        f_06023c70();
        f_06017b90(0x06023c70);
        f_0602674c();
        f_06023fc4();
        f_06017bac();
        f_0601b284();
        f_0600521c(0x2e);
    } while ((G<byte>(0x060aa803) & 2) == 0);
    G<byte>(0x060aa803) = byte(G<byte>(0x060aa803) & 0xfd);
    G<short>(0x060a88de) = 0;
    G<uint>(0x060a001c) = 0x06028a10u;
}

}  // namespace stratos::game
