// Ported functions at 0x06027000-0x06027FFF.
#include "game/functions.h"
#include "game/menu_slide.h"

namespace stratos::game {

// 0x0602714c: menu handler, the settings pages settle: the preview car's offset 0x060A882C left by twice the step
// 0x060A88CC to 64, the pairs from line 9 down to 0 (the step -1 a pair). Done: the panel's names (0x06027c74), the
// highlighted lines, the chosen car's settings (0x06027432), the description slide (0x060A88E4 + 1, sprite handler
// 0x06026fd2), next 0x06026d6e. 0x060A88B2 grows by one to 9; the step shrinks by one unless a pair reached 0.
void f_0602714c() {
    f_0602686e(G<short>(0x060a88cc) * 2, 0x060a882c, 64);
    const MenuSlide s = menu_slide_pairs(false, 9, G<short>(0x060a88cc), -1, 0);
    if (s.done) {
        f_06027c74();
        f_060280e6();
        f_06027432();
        G<uint>(0x060a8800) = 0x06026d6eu;
        G<short>(0x060a88e4) = short(G<short>(0x060a88e4) + 1);
        G<uint>(0x060a8808) = 0x06026fd2u;
    }
    const int rows = G<short>(0x060a88b2) + 1;
    if (!s.reached) G<short>(0x060a88cc) = short(G<short>(0x060a88cc) - 1);
    G<short>(0x060a88b2) = short(rows >= 9 ? 9 : rows);
}

// 0x060271ce: menu or sprite handler, the row description slides out: lines 13-8 down by the step 0x060A88CC to 0.
// Then on a cancel (0x060A88DE = -1) next menu handler 0x06026fa4; else the slide in (0x060A88B2 = 1, 0x060A88CC = 25,
// sprite handler 0x06027270). (The SH-2 code means to clear 0x060A88E4 below row 6 but tests r5, still 13: never.)
void f_060271ce() {
    if (!f_06026808(13, 6, G<short>(0x060a88cc), 0)) return;
    if (G<short>(0x060a88de) == -1) {
        G<uint>(0x060a8800) = 0x06026fa4u;
        return;
    }
    G<undefined2>(0x060a88b2) = 1;
    G<undefined2>(0x060a88cc) = 25;
    G<uint>(0x060a8808) = 0x06027270u;
}

// 0x06027270: sprite handler, the row description slides in: its text (0x06027d34), the row's value (0x06027554, old
// value 0x060A88B0 = 0) shown (0x060284ca), lines 13-8 up by the step 0x060A88CC to 0xB8; done: sprite handler
// 0x06026fd2 again and 0x060A88E4 - 1.
void f_06027270() {
    f_06027d34();
    f_06027554();
    G<undefined2>(0x060a88b0) = 0;
    f_060284ca();
    if (!f_060267c6(13, 6, G<short>(0x060a88cc), 0xb8)) return;
    G<uint>(0x060a8808) = 0x06026fd2u;
    G<short>(0x060a88e4) = short(G<short>(0x060a88e4) - 1);
}

// 0x060272e4: menu handler, the settings pages slide out: the pairs from line 9 up by the step 0x060A88CC to 0xA0 (+2 a
// pair). Done: the preview shows player 1's car (0x0602672c), the pages' names (0x06027980), the first page's panels
// (0x06027a44, 0x060278ec), page 0, the row from the car choice 0x060A88F2 (old row 0), the step -(step - 1),
// 0x060A88B2 = 5, next 0x060273b0. Else 0x060A88B2 grows by one; past 8 back to 1 and the step shrinks by 2 unless a
// pair reached its limit.
void f_060272e4() {
    const MenuSlide s = menu_slide_pairs(true, 9, G<short>(0x060a88cc), 2, 0xa0);
    if (s.done) {
        f_0602672c(0x060e5180);
        f_06027980();
        f_06027a44();
        f_060278ec();
        G<undefined2>(0x060a88d8) = 0;
        G<undefined2>(0x060a88a6) = 0;
        G<short>(0x060a88a4) = short(G<std::int8_t>(0x060a88f2).get());
        G<uint>(0x060a8800) = 0x060273b0u;
        G<short>(0x060a88cc) = short(-(G<short>(0x060a88cc) - 1));
        G<undefined2>(0x060a88b2) = 5;
        return;
    }
    int rows = G<short>(0x060a88b2) + 1;
    if (rows >= 9) {
        if (!s.reached) G<short>(0x060a88cc) = short(G<short>(0x060a88cc) - 2);
        rows = 1;
    }
    G<short>(0x060a88b2) = short(rows);
}

// 0x060273b0: menu handler, the first page slides back: lines 10-8 down by the step 0x060A88CC to 0, lines 15-11 up by
// minus it to 0, the preview car's offset 0x060A882C left by it to 70, the pairs from line 17 down to 0 (+2 a pair).
// Done: the highlighted lines, next 0x06026b54. 0x060A88B2 grows by one to 6; the step shrinks by one unless a pair
// reached 0.
void f_060273b0() {
    const int step = G<short>(0x060a88cc);
    f_06026808(10, 3, step, 0);
    f_060267c6(15, 5, -step, 0);
    f_0602686e(G<short>(0x060a88cc), 0x060a882c, 70);
    const MenuSlide s = menu_slide_pairs(false, 17, G<short>(0x060a88cc), 2, 0);
    if (s.done) {
        f_060280e6();
        G<uint>(0x060a8800) = 0x06026b54u;
    }
    const int rows = G<short>(0x060a88b2) + 1;
    if (!s.reached) G<short>(0x060a88cc) = short(G<short>(0x060a88cc) - 1);
    G<short>(0x060a88b2) = short(rows >= 6 ? 6 : rows);
}

// 0x06027432: the settings being edited (0x060A88F3-0x060A88F9): the defaults for the standard car (0x060A88F2 = 0,
// 0x06027484), else those saved for the chosen extra car (0x060274e8).
void f_06027432() {
    if (G<std::int8_t>(0x060a88f2) == 0) {
        f_06027484();
    } else {
        f_060274e8();
    }
}

// 0x06027484: the default settings: 0x060A88F3 = 0, 0x060A88F4 = 1, 0x060A88F5-0x060A88F8 = 2, 0x060A88F9 = the extra
// courses open (0x06024ba0; 4 counts as 3).
void f_06027484() {
    G<byte>(0x060a88f3) = 0;
    G<byte>(0x060a88f4) = 1;
    for (std::uint32_t a = 0x060a88f5; a <= 0x060a88f8; ++a) G<byte>(a) = 2;
    f_06024ba0();
    const std::int8_t open = G<std::int8_t>(0x0604002a);
    G<byte>(0x060a88f9) = byte(open == 4 ? 3 : open);
}

// 0x060274e8: the settings saved in record 0x060A88F2 - 1 (8 bytes a record at 0x06040064): +5, +1, +2, +3, +4, +7 to
// 0x060A88F3-0x060A88F8, +6 (the car) to 0x060AA80A, the record to 0x060A88F9.
void f_060274e8() {
    const std::int32_t record = G<std::int8_t>(0x060a88f2) - 1;
    const std::uint32_t base = 0x06040064 + std::uint32_t(record) * 8;
    G<byte>(0x060a88f3) = G<byte>(base + 5).get();
    G<byte>(0x060a88f4) = G<byte>(base + 1).get();
    G<byte>(0x060a88f5) = G<byte>(base + 2).get();
    G<byte>(0x060a88f6) = G<byte>(base + 3).get();
    G<byte>(0x060a88f7) = G<byte>(base + 4).get();
    G<byte>(0x060a88f8) = G<byte>(base + 7).get();
    G<byte>(0x060aa80a) = G<byte>(base + 6).get();
    G<byte>(0x060a88f9) = byte(record);
}

// The table at 0x06027594 has pointers for rows 0-6 only. Row 7 (EXIT) reads the word after it, the first code of
// 0x060275b0 (0x4F22D419): an address in the SH-2's associative purge area (0x40000000-0x5FFFFFFF, address bits
// 31-29 = 2), which is no memory. A read there gives all ones (the oracle's 0x060A88AC is -1 on row 7); a write
// purges a cache line and stores nothing.
namespace {
bool purge_area(std::uint32_t at) { return (at >> 29) == 2; }
}  // namespace

// 0x06027554: the row's value: 0x060A88AC = the signed byte its pointer (table at 0x06027594 by row 0x060A88A4) shows.
void f_06027554() {
    const std::uint32_t at = G<uint>(0x06027594 + std::uint32_t(std::int32_t(G<short>(0x060a88a4))) * 4);
    G<short>(0x060a88ac) = purge_area(at) ? short(-1) : short(G<std::int8_t>(at).get());
}

// 0x06027574: store the row's value 0x060A88AC through its pointer (table at 0x06027594 by row 0x060A88A4).
void f_06027574() {
    const std::uint32_t at = G<uint>(0x06027594 + std::uint32_t(std::int32_t(G<short>(0x060a88a4))) * 4);
    if (!purge_area(at)) G<byte>(at) = byte(G<short>(0x060a88ac));
}

// 0x060275b0: SAVE: the settings into record 0x060A88AC (8 bytes at 0x06040064: +5, +1, +2, +3, +4, +7 from
// 0x060A88F3-0x060A88F8, +6 the car 0x060AA80A). Saving into the first unused record (the records in use,
// 0x06024ba0) opens one more: 0x0604002B = 1, 0x0604002A + 1, 0x06040063 = the byte at 0x06027654 by that count.
// Then the backup record (0x0602fc40).
void f_060275b0() {
    const std::int32_t record = G<short>(0x060a88ac);
    const std::uint32_t base = 0x06040064 + std::uint32_t(record) * 8;
    G<byte>(base + 5) = G<byte>(0x060a88f3).get();
    G<byte>(base + 1) = G<byte>(0x060a88f4).get();
    G<byte>(base + 2) = G<byte>(0x060a88f5).get();
    G<byte>(base + 3) = G<byte>(0x060a88f6).get();
    G<byte>(base + 4) = G<byte>(0x060a88f7).get();
    G<byte>(base + 7) = G<byte>(0x060a88f8).get();
    G<byte>(base + 6) = G<byte>(0x060aa80a).get();
    f_06024ba0();
    if (std::int32_t(G<std::int8_t>(0x0604002a)) == G<short>(0x060a88ac)) {
        G<byte>(0x0604002b) = 1;
        const std::int32_t open = G<std::int8_t>(0x0604002a) + 1;
        G<byte>(0x0604002a) = byte(open);
        G<byte>(0x06040063) = G<byte>(0x06027654 + std::uint32_t(open)).get();
    }
    f_0602fc40(0, 0, 0, 0);
}

// 0x0602769c: menu handler, the closing fade to the race: once it ends, leave the menu loop (0x060A88EA = 2).
void f_0602769c() {
    f_060225dc();
    if ((G<byte>(0x060aa803) & 0x20) == 0) G<undefined2>(0x060a88ea) = 2;
}

// 0x060276e0: set up the Car Settings screen (menu choice 3): from the disc its file list (0x060278DC, sources then
// biased by 0xFDA2A000), else the three lists at 0x06027764 (0x060227c8); the bias to 0x060A8870; the lists at
// 0x060277AC and 0x060278B0 (0x060227e4, then 0x06022832 on the rest); the locked courses' cells (0x060278ec).
void f_060276e0() {
    std::uint32_t bias = 0;
    if ((G<byte>(0x060aa803) & 0x10) != 0) {
        f_0600f354(P<char>(0x060278dc));
        bias = 0xfda2a000u;
    } else {
        std::uint32_t list = 0x06027764;
        list = f_060227c8(list, bias);
        list = f_060227c8(list, bias);
        f_060227c8(list, bias);
    }
    G<uint>(0x060a8870) = bias;
    f_06022832(f_060227e4(0x060277ac, bias), bias);
    f_06022832(f_060227e4(0x060278b0, bias), bias);
    f_060278ec();
}

// 0x060278ec: for each course not yet open (4 less the Car Settings records counted by 0x06024ba0), two blocks from the
// list at 0x06027940 (source, biased by 0xFDA2A000 from the disc; destination) with 0x4000 added (0x0601d938).
void f_060278ec() {
    f_06024ba0();
    const std::int32_t closed = 4 - std::int32_t(G<std::int8_t>(0x0604002a));
    if (closed == 0) return;
    const std::uint32_t bias = (G<byte>(0x060aa803) & 0x10) != 0 ? 0xfda2a000u : 0u;
    std::uint32_t list = 0x06027940;
    for (std::int32_t n = closed * 2; n != 0; --n) {
        f_0601d938(G<uint>(list) + bias, G<uint>(list + 4), 0x4000);
        list += 8;
    }
}

// 0x0602765c: the preview car follows the chosen setting 0x060A88AC: 0x060AA813 = the byte at 0x0604006A + 8 x it,
// shown on the preview object 0x060E5180 (0x06026734).
void f_0602765c() {
    G<byte>(0x060aa813) = G<byte>(0x0604006a + std::uint32_t(std::int32_t(G<short>(0x060a88ac))) * 8).get();
    f_06026734(0x060e5180);
}

// 0x0602767e: menu handler, the closing fade: once it ends, leave the menu loop (0x060A88EA = 1).
void f_0602767e() {
    f_060225dc();
    if ((G<byte>(0x060aa803) & 0x20) == 0) G<undefined2>(0x060a88ea) = 1;
}

namespace {
// The name-block bias of the Car Settings lists: 0xFDA2A000 when they came from the disc (bit 4 of 0x060AA803).
std::uint32_t list_bias() { return (G<byte>(0x060aa803) & 0x10) != 0 ? 0xfda2a000u : 0u; }
}  // namespace

// 0x06027980: the pages' names: the counted list at 0x060279CC (0x060227e4), then the one at 0x060279DC on a confirm
// (0x060A88DE = 1), else at 0x06027A10 (0x06022832).
void f_06027980() {
    const std::uint32_t bias = list_bias();
    f_060227e4(0x060279cc, bias);
    f_06022832(G<short>(0x060a88de) == 1 ? 0x060279dcu : 0x06027a10u, bias);
}

// 0x06027a44: the first page's panels: clear 0x25E38400 (0x3F x 0x14 cells), the line scroll of lines 10-8 (0xA0),
// 15-11 (-0xB4) and 29-18 (0x90), clear 0x25E3C408 (0x26 x 0x12 cells), the counted list at 0x06027AC8.
void f_06027a44() {
    f_0601d986(0, P<undefined2>(0x25e38400), 0x003f0014);
    f_060267a8(10, 3, 0xa0);
    f_060267a8(15, 5, 0xff4c);
    f_060267a8(29, 12, 0x90);
    f_0601d986(0, P<undefined2>(0x25e3c408), 0x00260012);
    f_060227e4(0x06027ac8, list_bias());
}

// 0x06027b68: the settings pages' panels: on a confirm (0x060A88DE = 1) clear 0x25E38408; else lines 25-8 of the line
// scroll to 0, clear 0x25E38000 (0x40 x 0x12 cells) and 0x25E3C408; the cleared block is 0x28 x 0x12 cells. Then lines
// 25-8 to 0xB4 and the counted list at 0x06027BF8.
void f_06027b68() {
    std::uint32_t clear = 0x25e38408;
    if (G<short>(0x060a88de) != 1) {
        f_060267a8(25, 18, 0);
        f_0601d986(0, P<undefined2>(0x25e38000), 0x00400012);
        clear = 0x25e3c408;
    }
    f_0601d986(0, P<undefined2>(clear), 0x00280012);
    f_060267a8(25, 18, 0xb4);
    f_060227e4(0x06027bf8, list_bias());
}

// 0x06027c74: the settings panel's names (the counted list at 0x06027CB8), clear 0x25E38400 (0x16 x 0x12 cells).
void f_06027c74() {
    f_060227e4(0x06027cb8, list_bias());
    f_0601d986(0, P<undefined2>(0x25e38400), 0x00160012);
}

// 0x06027d34: the row description: clear 0x25E383D0 (0x18 x 9 cells); below row 7 the row's text (counted list from
// the table at 0x06027D94 by row 0x060A88A4), on row 6 with the unused save records' cells (0x06027f78).
void f_06027d34() {
    f_0601d986(0, P<undefined2>(0x25e383d0), 0x00180009);
    const std::int32_t row = G<short>(0x060a88a4);
    if (row == 7) return;
    f_060227e4(G<uint>(0x06027d94 + std::uint32_t(row) * 4), list_bias());
    if (G<short>(0x060a88a4) == 6) f_06027f78();
}

// 0x06027f78: for each save record not yet open (3 less the records in use, 0x06024ba0), a name block from the list
// at 0x06027FC8 (source, biased by 0xFDA2A000 from the disc; destination) with 0x3262 added (0x0601d938).
void f_06027f78() {
    f_06024ba0();
    const std::int32_t closed = 3 - std::int32_t(G<std::int8_t>(0x0604002a));
    if (closed <= 0) return;
    const std::uint32_t bias = list_bias();
    std::uint32_t list = 0x06027fc8;
    for (std::int32_t n = closed; n != 0; --n, list += 8) f_0601d938(G<uint>(list) + bias, G<uint>(list + 4), 0x3262);
}

}  // namespace stratos::game
