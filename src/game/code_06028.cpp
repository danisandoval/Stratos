// Ported functions at 0x06028000-0x06028FFF: the Car Settings screen's palette and highlighted lines.
#include "game/functions.h"

namespace stratos::game {

// 0x0602806c: the Car Settings palette cycle block at 0x060E5980: 0x002BF000 into 0x060B8400 with 0x060B8E00 and
// 0x002BF200, 0x100 colours, index and phase 0.
void f_0602806c() {
    constexpr std::uint32_t c = 0x060e5980;
    G<uint>(c) = 0;
    G<uint>(c + 4) = 0x060b8400u;
    G<uint>(c + 8) = 0x002bf000u;
    G<uint>(c + 12) = 0x060b8e00u;
    G<uint>(c + 16) = 0x100u;
    G<uint>(c + 20) = 0;
    G<uint>(c + 24) = 0x002bf200u;
    G<uint>(c + 28) = 0;
}

// 0x0602808e: the Car Settings palette: nothing while 0x060A8902 is 1; on the first page (0x060A88D8 = 0) the palette
// cycle (0x0602ef68 on 0x060E5980); else the blend (0x0601db80) of 0x060B8400 / 0x060B8600 (page 1) or 0x060B8800 /
// 0x002BF400 (pages from 2) into 0x060B8E00, 0x100 colours, weighted by the step 0x060A88BC of the table at
// 0x0602F000 (back to step 0 after its zero).
void f_0602808e() {
    if (G<std::int8_t>(0x060a8902) == 1) return;
    const std::int32_t page = G<short>(0x060a88d8);
    if (page == 0) {
        f_0602ef68(0x060e5980);
        return;
    }
    const bool first = page < 2;
    const std::uint32_t a = first ? 0x060b8400u : 0x060b8800u;
    const std::uint32_t b = first ? 0x060b8600u : 0x002bf400u;
    const std::int32_t step = G<short>(0x060a88bc);
    const std::int32_t weight = G<ushort>(0x0602f000 + std::uint32_t(step * 2));
    G<short>(0x060a88bc) = short(weight > 0 ? step + 1 : 0);
    f_0601db80(a, b, 0x060b8e00, 0x100, weight);
}

// 0x060280e6: the highlighted lines of the page 0x060A88D8: the lists at (0x060281A0 by page) and (0x06028194 by
// page), each moved on by the offset (16-bit, table at 0x060281AC by page) of the row 0x060A88A6 and 0x060A88A4
// respectively, through 0x060227e4 (sources biased by 0xFDA2A000 from the disc).
void f_060280e6() {
    const std::uint32_t bias = (G<byte>(0x060aa803) & 0x10) != 0 ? 0xfda2a000u : 0u;
    const std::uint32_t page = std::uint32_t(std::int32_t(G<short>(0x060a88d8))) * 4;
    const std::uint32_t first = G<uint>(0x06028194 + page);
    const std::uint32_t second = G<uint>(0x060281a0 + page);
    const std::uint32_t offsets = G<uint>(0x060281ac + page);
    const std::int32_t row = G<short>(offsets + std::uint32_t(std::int32_t(G<short>(0x060a88a4))) * 2);
    const std::int32_t other = G<short>(offsets + std::uint32_t(std::int32_t(G<short>(0x060a88a6))) * 2);
    f_060227e4(second + std::uint32_t(other), bias);
    f_060227e4(first + std::uint32_t(row), bias);
}

namespace {
// The name-block bias of the Car Settings lists: 0xFDA2A000 when they came from the disc (bit 4 of 0x060AA803).
std::uint32_t list_bias() { return (G<byte>(0x060aa803) & 0x10) != 0 ? 0xfda2a000u : 0u; }
}  // namespace

// 0x06028460: the car page's names (the counted list at 0x0602848C, 0x060227e4).
void f_06028460() { f_060227e4(0x0602848c, list_bias()); }

// 0x060284a8: back from the car page: the two counted lists from 0x060283A8 (0x060227e4 twice, the second going on
// where the first ended).
void f_060284a8() {
    const std::uint32_t bias = list_bias();
    f_060227e4(f_060227e4(0x060283a8, bias), bias);
}

// 0x060284ca: the row's value cells (below row 7): the old value's list (table at 0x0602856C by row 0x060A88A4, moved
// on by the 16-bit offset at 0x06028544 by the old value 0x060A88B0), then the new value's (table at 0x06028550, by
// 0x060A88AC), through 0x060227e4. (The SH-2 code leaves the new one's address in r11.)
void f_060284ca() {
    const std::int32_t row = G<short>(0x060a88a4);
    if (row == 7) return;
    const std::uint32_t bias = list_bias();
    const auto offset = [](std::uint32_t var) {
        return std::uint32_t(std::int32_t(G<short>(0x06028544 + std::uint32_t(std::int32_t(G<short>(var))) * 2)));
    };
    const std::uint32_t now = G<uint>(0x06028550 + std::uint32_t(row) * 4) + offset(0x060a88ac);
    const std::uint32_t old = G<uint>(0x0602856c + std::uint32_t(row) * 4) + offset(0x060a88b0);
    f_060227e4(old, bias);
    f_060227e4(now, bias);
}

// 0x060286e8: set up the 2P select (next scene 0x06028a10): the course preview block (0x06023b88), VDP2 priorities;
// on a fresh entry (0x060A88DE = 0) the window and line scroll set-up (0x060267a8 / 0x060267b4); the menu state
// cleared, the two players' handlers 0x06028bb0 / 0x06028d18; the menus' extra entries; each player's car (the extra
// car's slot 0x060A88FE when 0x0604002D / 0x0604002E is set, else 0x0604002F / 0x06040031); the palette cycle block
// (0x06025718), both players' highlighted lines (0x0602ab9c, 0x0602acf8) and the sprite positions.
void f_060286e8() {
    G<uint>(0x060a001c) = 0x06028a10u;  // next scene
    f_06023b88();
    for (std::uint32_t i = 0; i < 8; i += 2) G<undefined2>(0x25f800f0 + i) = 0x404;
    G<undefined2>(0x25f800f8) = 0x606;
    G<undefined2>(0x25f800fa) = 0x604;
    G<undefined2>(0x25f800fc) = 2;
    G<undefined2>(0x060b9048) = 0xe0;
    if (G<short>(0x060a88de) == 0) {
        G<undefined2>(0x25f8009a) = 0x3232;
        G<uint>(0x25f800a4) = 0x12f3ff00u;
        f_060267a8(27, 25, 0);
        G<uint>(0x25f800a0) = 0x12f3fe00u;
        f_060267b4(27, 27, 0);
    }
    G<undefined2>(0x060a88e4) = 0;
    G<undefined2>(0x060a88e6) = 0;
    G<undefined2>(0x060aa8b0) = 0;
    G<undefined2>(0x060aa8b2) = 10;
    G<undefined2>(0x060aa8b4) = 0;
    G<undefined2>(0x060aa8b6) = 0;
    for (std::uint32_t a = 0x060aa8a0; a < 0x060aa8b0; a += 2) G<undefined2>(a) = 0;
    f_0602ab06();
    G<undefined2>(0x060a88a6) = 0;
    G<undefined2>(0x060a88aa) = 0;
    G<undefined2>(0x060a88cc) = 0xfffa;
    G<undefined2>(0x060a88ce) = 1;
    G<undefined2>(0x060a88d0) = 0xfffa;
    G<undefined2>(0x060a88d2) = 1;
    G<undefined2>(0x060a88b6) = 0xe;
    G<undefined2>(0x060a88c0) = 0;
    G<undefined2>(0x060a88c2) = 0;
    G<undefined2>(0x060a88de) = 0;
    G<undefined2>(0x060a88e0) = 0;
    G<undefined2>(0x060a88da) = 0;
    G<undefined2>(0x060a88dc) = 0;
    G<undefined2>(0x060a88ea) = 0;
    G<undefined2>(0x060a88be) = 3;
    G<byte>(0x060aa809) = 0;
    G<byte>(0x060aa811) = 0;
    G<byte>(0x060aa812) = 0;
    G<byte>(0x060aa816) = 0;
    G<byte>(0x060aa82e) = 0;
    G<undefined2>(0x060aa860) = 10;
    G<undefined2>(0x060aa006) = 0;
    G<byte>(0x060aa826) = 0;
    G<undefined2>(0x060aa8e2) = 0;
    G<undefined2>(0x060aa8e4) = 0;
    G<byte>(0x060aa827) = 0;
    G<undefined2>(0x060a88ec) = 0;
    G<uint>(0x060a8800) = 0x06028bb0u;
    G<uint>(0x060a8804) = 0x06028d18u;
    f_0602d504();
    f_06029a00();
    f_06029a28();
    f_06029a50();
    G<short>(0x060a88a4) = G<std::int8_t>(G<std::int8_t>(0x0604002d) == 0 ? 0x0604002fu : 0x060a88feu).get();
    G<short>(0x060a88a8) = G<std::int8_t>(G<std::int8_t>(0x0604002e) == 0 ? 0x06040031u : 0x060a88feu).get();
    f_06025718();
    f_0602ab9c();
    f_0602acf8();
    G<uint>(0x060a8830) = 0x01150042u;
    G<uint>(0x060a8834) = 0xff600049u;
    G<uint>(0x060a8844) = 0xff800059u;
}

// 0x06028a10: the 2P select (scene): set up (0x060286e8), then each frame: the projection blocks (0x06018634; the
// slave's as a job), the palette cycle (0x060E5980), player 1's handler (0x060A8800) and player 2's (0x060A8804),
// 0x06017580, the sprite slides while pending (0x060A8808 / 0x060A880C); 0x060A88EA ends the loop. The preview light
// on both CPUs; below step 4 (0x060A88DA) the preview cars (0x0602674c) and the two players' sprites (0x06023fc4),
// else the course preview (0x06023bc8) and the summary sprites (0x06023e24); the VDP1 list and the frame wait (state
// 0x2E). Then back to the menus (0x06022894) when 0x060A88EA is 1, else to the race (0x06015408).
void f_06028a10() {
    f_060286e8();
    G<undefined2>(0x060aa994) = 0;
    G<undefined2>(0x060aa99a) = 0;
    G<byte>(0x060a0001) = byte(2);
    G<byte>(0x060a0013) = byte(2);
    f_060051fc();
    do {
        f_06018634();
        f_06017b90(0x0601d5c0);
        f_06017b90(0x0601864a);
        f_0602ef68(0x060e5980);
        call(G<uint>(0x060a8800));
        call(G<uint>(0x060a8804));
        f_06017580();
        if (G<short>(0x060a88e4) != 0) call(G<uint>(0x060a8808));
        if (G<short>(0x060a88e6) != 0) call(G<uint>(0x060a880c));
        if (G<short>(0x060a88ea) != 0) G<byte>(0x060aa803) = byte(G<byte>(0x060aa803) | 2);
        G<undefined2>(0x060aa994) = 0;
        G<undefined2>(0x060aa99a) = 0;
        f_06023c70();
        f_06017b90(0x06023c70);
        if (G<short>(0x060a88da) <= 3) {
            f_0602674c();
            f_06023fc4();
        } else {
            f_06023bc8();
            f_06023e24();
        }
        f_06017bac();
        f_0601b284();
        f_0600521c(0x2e);
    } while ((G<byte>(0x060aa803) & 2) == 0);
    G<byte>(0x060aa803) = byte(G<byte>(0x060aa803) & 0xfd);
    if (G<short>(0x060a88ea) == 1) {
        G<uint>(0x060a001c) = 0x06022894u;
    } else {
        G<undefined2>(0x060a88ea) = 0;
        G<byte>(0x060aa810) = 0;
        G<uint>(0x060a001c) = 0x06015408u;
    }
}

namespace {
// A player's car choice moved (`hi` = the last slot 0x060A88FE): the extra car's slot (with an extra car unlocked,
// 0x060A88FB) takes its car from the table at 0x0604006A by `extra`; returns the car.
int extra_car(int slot, int hi, std::uint32_t flag, std::uint32_t extra) {
    if (slot == hi && G<std::int8_t>(0x060a88fb) == 1) {
        G<byte>(flag) = 1;
        return G<std::int8_t>(0x0604006a + std::uint32_t(std::int32_t(G<std::int8_t>(extra))) * 8);
    }
    G<byte>(flag) = 0;
    return slot;
}
}  // namespace

// 0x06028bb0: 2P handler, player 1's car: up/down (0x06024a60) moves through the cars (0x06022e7a, 0 to 0x060A88FE;
// kept in 0x0604002F; the last is the extra car when unlocked, 0x0604002D = 1 and its car by 0x06040030), slides the
// car sprite (0x06029be4), shows it (0x0602672c on 0x060E5180, 0x0602ab9c), sound 0x48. B: sound 0x4D, back
// (0x060297c8). Confirm: the extra car goes on (0x060297e2, step 1); others to the gearbox (0x060290ea, step 2) with
// the car's saved gearbox (0x06040034 / 0x06040035).
void f_06028bb0() {
    G<undefined2>(0x060a88de) = 0;
    f_06024a60(0);
    if (G<short>(0x060a88c0) != 0) {
        G<uint>(0x060a8808) = 0x06029be4u;
        G<short>(0x060a88e4) = short(G<short>(0x060a88e4) + 1);
        G<short>(0x060a88a6) = G<short>(0x060a88a4).get();
        const int last = G<std::int8_t>(0x060a88fe);
        const int slot = f_06022e7a(0, last, 0);
        G<short>(0x060a88a4) = short(slot);
        G<byte>(0x0604002f) = byte(slot);
        G<byte>(0x060aa80a) = byte(extra_car(slot, last, 0x0604002d, 0x06040030));
        f_0602672c(0x060e5180);
        f_0602ab9c();
        f_06016fbc(0x48);
    }
    const short act = G<short>(0x060a88de);
    if (act == 0) return;
    if (act == -1) {
        f_06016fbc(0x4d);
        G<uint>(0x060a8800) = 0x060297c8u;
    } else if (G<short>(0x060a88a4) == G<std::int8_t>(0x060a88fe) && G<std::int8_t>(0x060a88fb) == 1) {
        G<undefined2>(0x060a88da) = 1;
        G<undefined2>(0x060a88a4) = 0;
        f_06016fbc(0x49);
        G<uint>(0x060a8800) = 0x060297e2u;
    } else {
        G<undefined2>(0x060a88da) = 2;
        const std::int8_t gearbox = G<std::int8_t>(G<short>(0x060a88a4) == 0 ? 0x06040034u : 0x06040035u);
        G<std::int8_t>(0x06040033) = gearbox;
        G<short>(0x060a88ac) = gearbox;
        G<std::int8_t>(0x060aa809) = gearbox;
        f_06029a74();
        f_06016fbc(0x49);
        G<uint>(0x060a8800) = 0x060290eau;
    }
}

// 0x06028d18: 2P handler, player 2's car (as 0x06028bb0 with pad 2, 0x06024aec, and 0x06022e92): kept in 0x06040031,
// the extra car's flag 0x0604002E by 0x06040032, the car byte 0x060AA813 on 0x060E5580 (0x06026734, 0x0602acf8).
// Confirm only (player 2 has no B): the extra car goes on (0x060298a0, step 1); others to the gearbox (0x06029178,
// step 2) with the car's saved gearbox (0x06040037 / 0x06040038).
void f_06028d18() {
    G<undefined2>(0x060a88e0) = 0;
    f_06024aec(0);
    if (G<short>(0x060a88c2) != 0) {
        G<uint>(0x060a880c) = 0x06029c2eu;
        G<short>(0x060a88e6) = short(G<short>(0x060a88e6) + 1);
        G<short>(0x060a88aa) = G<short>(0x060a88a8).get();
        const int last = G<std::int8_t>(0x060a88fe);
        const int slot = f_06022e92(0, last, 0);
        G<short>(0x060a88a8) = short(slot);
        G<byte>(0x06040031) = byte(slot);
        G<byte>(0x060aa813) = byte(extra_car(slot, last, 0x0604002e, 0x06040032));
        f_06026734(0x060e5580);
        f_0602acf8();
        f_06016fbc(0x48);
    }
    if (G<short>(0x060a88e0) != 1) return;
    if (G<short>(0x060a88a8) == G<std::int8_t>(0x060a88fe) && G<std::int8_t>(0x060a88fb) == 1) {
        G<undefined2>(0x060a88dc) = 1;
        G<undefined2>(0x060a88a8) = 0;
        G<uint>(0x060a8804) = 0x060298a0u;
    } else {
        G<undefined2>(0x060a88dc) = 2;
        const std::int8_t gearbox = G<std::int8_t>(G<short>(0x060a88a8) == 0 ? 0x06040037u : 0x06040038u);
        G<std::int8_t>(0x06040036) = gearbox;
        G<short>(0x060a88ae) = gearbox;
        G<std::int8_t>(0x060aa812) = gearbox;
        f_06029ae0();
        G<uint>(0x060a8804) = 0x06029178u;
    }
    f_06016fbc(0x49);
}

// 0x06028e84: 2P handler, player 1's extra car (0x0604002D = 1): up/down through the extra cars (0x06022e7a, 0 to
// 0x0604002A - 1; kept in 0x06040030; car and gearbox from the table at 0x06040069, 8 bytes a car), the car sprite
// slides (0x06029be4) when there is more than one, shown (0x0602672c, 0x0602ab9c), sound 0x48. Confirm: done (step 3,
// 0x060AA811 = 1, the slot 0x0604002F, sound 0x49, 0x06029308). B: back to the car list on the extra slot (step 0,
// sound 0x4D, 0x060297e2).
void f_06028e84() {
    G<undefined2>(0x060a88de) = 0;
    G<byte>(0x0604002d) = 1;
    f_06024a60(0);
    if (G<short>(0x060a88c0) != 0) {
        if (G<std::int8_t>(0x0604002a) != 1) {
            G<uint>(0x060a8808) = 0x06029be4u;
            G<short>(0x060a88e4) = short(G<short>(0x060a88e4) + 1);
        }
        G<short>(0x060a88a6) = G<short>(0x060a88a4).get();
        const int extra = f_06022e7a(0, G<std::int8_t>(0x0604002a) - 1, 0);
        G<short>(0x060a88a4) = short(extra);
        G<byte>(0x06040030) = byte(extra);
        G<byte>(0x060aa80a) = G<byte>(0x0604006a + std::uint32_t(extra) * 8).get();
        G<byte>(0x060aa809) = G<byte>(0x06040069 + std::uint32_t(extra) * 8).get();
        f_0602672c(0x060e5180);
        f_0602ab9c();
        f_06016fbc(0x48);
    }
    const short act = G<short>(0x060a88de);
    if (act == 0) return;
    if (act == 1) {
        f_0602af64();
        G<byte>(0x060aa811) = 1;
        G<byte>(0x0604002d) = 1;
        G<byte>(0x0604002f) = byte(G<short>(0x060a88a4));
        G<byte>(0x060aa809) = G<byte>(0x06040069 + std::uint32_t(std::int32_t(G<short>(0x060a88a4))) * 8).get();
        G<undefined2>(0x060a88da) = 3;
        f_06016fbc(0x49);
        G<uint>(0x060a8800) = 0x06029308u;
    } else {
        G<undefined2>(0x060a88da) = 0;
        G<byte>(0x060aa811) = 0;
        f_0602672c(0x060e5180);
        G<short>(0x060a88a4) = G<std::int8_t>(0x060a88fe).get();
        f_06016fbc(0x4d);
        G<uint>(0x060a8800) = 0x060297e2u;
    }
}

// 0x06028ffa: 2P handler, player 2's extra car (as 0x06028e84 with pad 2 and 0x06022e92): kept in 0x06040032, the
// car byte 0x060AA813 and the gearbox 0x060AA812, on 0x060E5580 (0x06026734, 0x0602acf8), sprite slide 0x06029c2e.
// Confirm: done (step 3, 0x060AA816 = 1, the slot 0x06040032, sound 0x49, 0x0602938e). Else back to the car list on
// the extra slot (step 0, sound 0x4E, 0x060298a0).
void f_06028ffa() {
    G<undefined2>(0x060a88e0) = 0;
    G<byte>(0x0604002e) = 1;
    f_06024aec(0);
    if (G<short>(0x060a88c2) != 0) {
        if (G<std::int8_t>(0x0604002a) != 1) {
            G<uint>(0x060a880c) = 0x06029c2eu;
            G<short>(0x060a88e6) = short(G<short>(0x060a88e6) + 1);
        }
        G<short>(0x060a88aa) = G<short>(0x060a88a8).get();
        const int extra = f_06022e92(0, G<std::int8_t>(0x0604002a) - 1, 0);
        G<short>(0x060a88a8) = short(extra);
        G<byte>(0x06040032) = byte(extra);
        G<byte>(0x060aa813) = G<byte>(0x0604006a + std::uint32_t(extra) * 8).get();
        G<byte>(0x060aa812) = G<byte>(0x06040069 + std::uint32_t(extra) * 8).get();
        f_06026734(0x060e5580);
        f_0602acf8();
        f_06016fbc(0x48);
    }
    const short act = G<short>(0x060a88e0);
    if (act == 0) return;
    if (act == 1) {
        f_0602af78();
        G<byte>(0x060aa816) = 1;
        G<byte>(0x0604002e) = 1;
        G<byte>(0x06040032) = byte(G<short>(0x060a88a8));
        G<byte>(0x060aa812) = G<byte>(0x06040069 + std::uint32_t(std::int32_t(G<short>(0x060a88a8))) * 8).get();
        G<undefined2>(0x060a88dc) = 3;
        f_06016fbc(0x49);
        G<uint>(0x060a8804) = 0x0602938eu;
    } else {
        G<undefined2>(0x060a88dc) = 0;
        G<byte>(0x060aa816) = 0;
        f_06026734(0x060e5580);
        G<short>(0x060a88a8) = G<std::int8_t>(0x060a88fe).get();
        f_06016fbc(0x4e);
        G<uint>(0x060a8804) = 0x060298a0u;
    }
}

}  // namespace stratos::game
