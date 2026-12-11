// Ported functions at 0x06023000-0x06023FFF: the menus' screen set-up (VDP2 name tables from the menu files).
#include "game/functions.h"

namespace stratos::game {

namespace {
// The lists' source addresses are where the menu data sits on the cartridge; booted from the disc (bit 4 of
// 0x060AA803) it is loaded elsewhere and every source is biased by 0xFDA44000.
std::uint32_t menu_bias() { return (G<byte>(0x060aa803) & 0x10) != 0 ? 0xfda44000u : 0u; }
}  // namespace

// 0x0602302c: menu handler: choice 1 sets up player 1's preview car (0x06023424), choice 2 both (0x06023458);
// choices 1-5 run their set-up (table at 0x06023078) and their extra screens (0x06023918); BGON 0x1F. Next
// 0x0602308c.
void f_0602302c() {
    const int choice = G<short>(0x060a88a4);
    if (choice == 1) f_06023424();
    else if (choice == 2) f_06023458();
    const int index = G<short>(0x060a88a4) - 1;
    if (index < 5) {
        call(G<uint>(0x06023078 + std::uint32_t(index) * 4));
        f_06023918();
    }
    G<uint>(0x060a8800) = 0x0602308cu;
    G<undefined2>(0x060aa8e6) = 0x1f;
}

// 0x0602308c: menu handler: the slide's distance 0x060A88C0 = 0xF0 - the choice's row (table at 0x060230AE). Next
// 0x060230b8.
void f_0602308c() {
    G<short>(0x060a88c0) = short(0xf0 - G<short>(0x060230ae + std::uint32_t(G<short>(0x060a88a4) - 1) * 2));
    G<uint>(0x060a8800) = 0x060230b8u;
}

namespace {
// The confirmed menu's slide: the scroll 0x060A8892 (to 0x060B9048), 0x060A8882 (to 0x060AA868) and 0x060A888A (to
// 0x060AA876 / 0x060AA870 / 0x060AA87A) move by the step 0x060A88D0 (next step 0x060A88CC), 0x060A88C4 is the
// vertical speed and 0x060A88C0 the distance left.
void publish_slide() {
    G<short>(0x060b9048) = G<short>(0x060a8892).get();
    G<short>(0x060aa868) = G<short>(0x060a8882).get();
    const short x = G<short>(0x060a888a);
    G<short>(0x060aa876) = x;
    G<short>(0x060aa870) = x;
    G<short>(0x060aa87a) = x;
    G<short>(0x060a88d0) = G<short>(0x060a88cc).get();
}

void add_short(std::uint32_t at, int v) { G<short>(at) = short(G<short>(at) + v); }
}  // namespace

// 0x060230b8: menu handler, the slide accelerates: the sprites slide (0x060A88E8); step 2 below 9, then 4; from 0x15
// on to 0x060231f0. The speed drops by one a frame.
void f_060230b8() {
    G<undefined2>(0x060a88e8) = 1;
    const short x = G<short>(0x060a8892);
    if (x < 9) {
        G<short>(0x060a88cc) = 2;
    } else if (x < 0x15) {
        G<short>(0x060a88cc) = 4;
    } else {
        G<uint>(0x060a8800) = 0x060231f0u;
        G<short>(0x060a88cc) = 4;
    }
    const int step = G<short>(0x060a88d0);
    add_short(0x060a8892, step);
    add_short(0x060a888a, step);
    add_short(0x060a88c4, -1);
    const int speed = G<short>(0x060a88c4);
    add_short(0x060a8882, speed);
    add_short(0x060a88c0, speed - step);
    publish_slide();
}

// 0x060231f0: menu handler, the slide at step 8 while the distance lasts; then 0x06023266 with the overshoot taken
// back.
void f_060231f0() {
    const int step = G<short>(0x060a88d0);
    add_short(0x060a8892, step);
    add_short(0x060a888a, step);
    G<short>(0x060a88cc) = 8;
    const int speed = G<short>(0x060a88c4);
    G<short>(0x060a88c4) = short(speed - 1);
    add_short(0x060a8882, speed - 1);
    const int left = G<short>(0x060a88c0) + speed - 9;
    G<short>(0x060a88c0) = short(left);
    if (left < 1) {
        add_short(0x060a8882, -G<short>(0x060a88c0));
        G<short>(0x060a88c0) = 0;
        G<uint>(0x060a8800) = 0x06023266u;
    }
    publish_slide();
}

// 0x06023266: menu handler, the bounce: the speed grows by 0x20 (0x28 when not positive) until the distance is
// back; then 0x060232ee, 4 higher.
void f_06023266() {
    const int step = G<short>(0x060a88d0);
    add_short(0x060a8892, step);
    add_short(0x060a888a, step);
    G<short>(0x060a88cc) = 8;
    int speed = G<short>(0x060a88c4);
    speed += speed < 1 ? 0x28 : 0x20;
    G<short>(0x060a88c4) = short(speed);
    add_short(0x060a8882, G<short>(0x060a88c4));
    const int left = G<short>(0x060a88c0) + G<short>(0x060a88c4) - 8;
    G<short>(0x060a88c0) = short(left);
    if (left > 0) {
        const short y = short(G<short>(0x060a8882) - G<short>(0x060a88c0));
        G<short>(0x060a88c0) = 0;
        G<short>(0x060a88c4) = 0;
        G<uint>(0x060a8800) = 0x060232eeu;
        G<short>(0x060a8882) = short(y - 4);
    }
    publish_slide();
}

// 0x060232ee: menu handler, the slide slows down: step 8 below 0xC0, 4 below 0xD0, then 2; at 0xDE the sprites stop
// sliding, and at 0xE0 it stops there and goes on to 0x0602337e.
void f_060232ee() {
    const short x = G<short>(0x060a8892);
    short step;
    if (x < 0xc0) {
        step = 8;
    } else if (x < 0xd0) {
        step = 4;
    } else {
        step = 2;
        if (x >= 0xde) {
            G<undefined2>(0x060a88e8) = 0;
            if (x >= 0xe0) {
                G<uint>(0x060a8800) = 0x0602337eu;
                G<short>(0x060a8892) = 0xe0;
                publish_slide();
                return;
            }
        }
    }
    G<short>(0x060a88cc) = step;
    const int d = G<short>(0x060a88d0);
    add_short(0x060a8892, d);
    add_short(0x060a8882, d);
    add_short(0x060a888a, d);
    publish_slide();
}

// 0x0602337e: menu handler: the sprites stop; the choice's screen position (table at 0x060233C0) into 0x060A8880 /
// 0x060A8882, 0x060AA864 / 0x060AA8B8 and 0x060AA868 / 0x060AA8BC; wait 10 frames (0x060233d4).
void f_0602337e() {
    G<undefined2>(0x060a88e8) = 0;
    const std::uint32_t at = 0x060233c0 + std::uint32_t(G<short>(0x060a88a4) - 1) * 4;
    const ushort x = G<ushort>(at), y = G<ushort>(at + 2);
    G<ushort>(0x060a8880) = x;
    G<ushort>(0x060a8882) = y;
    G<ushort>(0x060aa864) = x;
    G<ushort>(0x060aa8b8) = x;
    G<ushort>(0x060aa868) = y;
    G<ushort>(0x060aa8bc) = y;
    G<uint>(0x060a8800) = 0x060233d4u;
    G<undefined2>(0x060a88b8) = 10;
}

// 0x060233d4: menu handler: count 0x060A88B8 down; at 0 end the menu loop (0x060A88EA = 1).
void f_060233d4() {
    const short n = short(G<short>(0x060a88b8) - 1);
    G<short>(0x060a88b8) = n;
    if (n == 0) G<undefined2>(0x060a88ea) = 1;
}

// 0x060233ec: clear four 0x40 x 0x40 longword name tables in VDP2 VRAM (0x25E28000, 0x25E2C000, 0x25E38000,
// 0x25E3C000).
void f_060233ec() {
    for (std::uint32_t at : {0x25e28000u, 0x25e2c000u, 0x25e38000u, 0x25e3c000u}) f_0601d9a6(0, at, 0x00400040);
}

namespace {
// A player's car from the game settings: when the flag is 1, the car of the entry the index picks in the table at
// 0x0604006A (8 bytes an entry), else the car byte itself.
byte settings_car(bool from_table, int index, std::uint32_t car) {
    return from_table ? G<byte>(0x0604006a + std::uint32_t(index) * 8).get() : G<byte>(car).get();
}
}  // namespace

// 0x06023424: player 1's car (0x060AA80A) for choice 1 from the settings at 0x0604001A.., shown by the preview
// object 0x060E5180 (0x0602672c).
void f_06023424() {
    G<byte>(0x060aa80a) = G<short>(0x0604001a) == 1 ? settings_car(true, G<short>(0x0604001e), 0)
                                                    : byte(G<ushort>(0x0604001c).get());
    f_0602672c(0x060e5180);
}

// 0x06023458: both players' cars for choice 2 from the settings at 0x0604002D.. (0x060AA80A, object 0x060E5180;
// 0x060AA813, object 0x060E5580).
void f_06023458() {
    G<byte>(0x060aa80a) = settings_car(G<std::int8_t>(0x0604002d) == 1, G<std::int8_t>(0x06040030), 0x0604002f);
    f_0602672c(0x060e5180);
    G<byte>(0x060aa813) = settings_car(G<std::int8_t>(0x0604002e) == 1, G<std::int8_t>(0x06040032), 0x06040031);
    f_06026734(0x060e5580);
}

// 0x0602358c: the menu backgrounds: from the disc MD_SLT0.DAT (0x0600f354), else the two packed lists at
// 0x060235E0 (0x060227c8); then the lists at 0x06023600: name blocks (0x06022816), longword copies
// (0x06022832), name blocks again.
void f_0602358c() {
    std::uint32_t bias = 0;
    if ((G<byte>(0x060aa803) & 0x10) != 0) {
        f_0600f354(P<char>(0x060236d8));
        bias = 0xfda44000u;
    } else {
        std::uint32_t list = 0x060235e0;
        list = f_060227c8(list, bias);
        f_060227c8(list, bias);
    }
    std::uint32_t list = 0x06023600;
    list = f_06022816(list, bias);
    list = f_06022832(list, bias);
    f_06022816(list, bias);
}

// 0x060236f4: the palette cycle block at 0x060E5980: sets 0x060B8000 / 0x060B8E00 / 0x060B8800 into 0x060B8600,
// 0x100 colours, index and phase 0 (as 0x0602f64e's at 0x060E4000).
void f_060236f4() {
    constexpr std::uint32_t c = 0x060e5980;
    G<uint>(c) = 0;
    G<uint>(c + 4) = 0x060b8600u;
    G<uint>(c + 8) = 0x060b8000u;
    G<uint>(c + 12) = 0x060b8e00u;
    G<uint>(c + 16) = 0x100u;
    G<uint>(c + 20) = 0;
    G<uint>(c + 24) = 0x060b8800u;
    G<uint>(c + 28) = 0;
}

// 0x06023716: the menu's name blocks for the current choices: by 0x060A88A6 the list at 0x06023898, by 0x060A88A4
// the one at 0x060237D8 (or 0x06023838 when 0x060A88DE is set), each picked by 16-byte steps (table 0x060237CC);
// unless 0x060A88A4 is 2, also the panel 0x060238F8 when pad 2's device id (high byte, 0x060AA9A6) is 0xF0 (none),
// else 0x06023908.
void f_06023716() {
    const std::uint32_t first = std::uint32_t(std::int32_t(G<short>(0x060237cc + std::uint32_t(G<short>(0x060a88a4) * 2))));
    const std::uint32_t second = std::uint32_t(std::int32_t(G<short>(0x060237cc + std::uint32_t(G<short>(0x060a88a6) * 2))));
    const std::uint32_t bias = menu_bias();
    f_06022816(0x06023898 + second, bias);
    f_06022816((G<short>(0x060a88de) == 0 ? 0x060237d8u : 0x06023838u) + first, bias);
    if (G<short>(0x060a88a4) == 2) return;
    f_06022816(G<std::int8_t>(0x060aa9a6) == -16 ? 0x060238f8u : 0x06023908u, bias);
}

// 0x06023918: choices 4 and 5 draw their screen: from the cartridge the packed list at 0x060239A8 (offsets at
// 0x06023998), then the name blocks at 0x060239C8 (offsets at 0x0602399C) and the longword copies after them; from the
// disc the sources are biased by the choice's entry at 0x060239A0 and the packed list is skipped.
void f_06023918() {
    const int choice = G<short>(0x060a88a4);
    if (choice < 4) return;
    const std::uint32_t i = std::uint32_t(choice - 4);
    std::uint32_t bias = 0;
    if ((G<byte>(0x060aa803) & 0x10) != 0) {
        bias = G<uint>(0x060239a0 + i * 4);
    } else {
        f_060227c8(0x060239a8 + std::uint32_t(std::int32_t(G<short>(0x06023998 + i * 2))), 0);
    }
    const std::uint32_t list = f_060227e4(0x060239c8 + std::uint32_t(std::int32_t(G<short>(0x0602399c + i * 2))), bias);
    f_06022832(list, bias);
}

// 0x06023a08: the Records screen drawn again after a ghost run: 0x060B9048 = 0xE0; from the cartridge the three packed
// lists at 0x06023A88 (0x060227c8); then the blocks at 0x06023AB8 (0x06022816 twice and the longword copies
// 0x06022832), and the name blocks after them (0x060227e4, 0x06022832) with a second bias; from the disc (bit 4 of
// 0x060AA803) the packed lists are skipped and the sources biased by 0xFDA44000 and 0xFDA23200.
void f_06023a08() {
    G<undefined2>(0x060b9048) = 0xe0;
    std::uint32_t bias = 0, names_bias = 0;
    if ((G<byte>(0x060aa803) & 0x10) != 0) {
        bias = 0xfda44000u;
        names_bias = 0xfda23200u;
    } else {
        std::uint32_t packed = 0x06023a88;
        for (int i = 0; i < 3; ++i) packed = f_060227c8(packed, bias);
    }
    std::uint32_t list = f_06022816(0x06023ab8, bias);
    list = f_06022816(list, bias);
    list = f_06022832(list, bias);
    list = f_060227e4(list, names_bias);
    f_06022832(list, names_bias);
}

// 0x06023b08: the menu's course preview object 0x060E5100: model 0x06066C74 (+36), position (-0x1000, 0x24000,
// 0x377000) (+12..+20), angles 0x1000 / 0 / 0 (+24..+32).
void f_06023b08() {
    constexpr std::uint32_t o = 0x060e5100;
    G<uint>(o + 36) = 0x06066c74u;
    G<uint>(o + 12) = 0xfffff000u;
    G<uint>(o + 16) = 0x00024000u;
    G<uint>(o + 20) = 0x00377000u;
    G<uint>(o + 24) = 0x00001000u;
    G<uint>(o + 28) = 0;
    G<uint>(o + 32) = 0;
}

// 0x06023b48: the Car Settings preview object 0x060E5100: model 0x06069D74 (+36), position (0x28000, 0x30000,
// 0x610000) at +12..+20, +24 = 0xC00, +28 / +32 cleared.
void f_06023b48() {
    constexpr std::uint32_t o = 0x060e5100;
    G<uint>(o + 36) = 0x06069d74u;
    G<uint>(o + 12) = 0x00028000u;
    G<uint>(o + 16) = 0x00030000u;
    G<uint>(o + 20) = 0x00610000u;
    G<uint>(o + 24) = 0x00000c00u;
    G<uint>(o + 28) = 0;
    G<uint>(o + 32) = 0;
}

// 0x06023c14: draw the Car Settings row's model (table at 0x06023C50 by the row 0x060A88A4), placed by 0x06023c84,
// with this CPU's matrix (0x060189b8).
void f_06023c14() {
    const std::uint32_t model = G<uint>(0x06023c50 + std::uint32_t(std::int32_t(G<short>(0x060a88a4))) * 4);
    const std::uint32_t m = f_06023c84();
    f_060189b8(P<int>(m), model);
}

// 0x06023b88: the 2P select's course preview block 0x060E5100: model 0x06066C74 (+36), position (0, 2.0, 0x39.8),
// angles 0xF00 / 0 / 0.
void f_06023b88() {
    G<uint>(0x060e5124) = 0x06066c74u;
    G<uint>(0x060e510c) = 0;
    G<uint>(0x060e5110) = 0x00020000u;
    G<uint>(0x060e5114) = 0x00398000u;
    G<uint>(0x060e5118) = 0xf00u;
    G<uint>(0x060e511c) = 0;
    G<uint>(0x060e5120) = 0;
}

// 0x06023bc8: draw the course preview: the course's model (table at 0x06023C04 by 0x060AA87E) to +36, placed by
// 0x06023c84, drawn with this CPU's matrix (0x060189b8).
void f_06023bc8() {
    const std::uint32_t model = G<uint>(0x06023c04 + std::uint32_t(std::int32_t(G<short>(0x060aa87e))) * 4);
    G<uint>(0x060e5124) = model;
    const std::uint32_t m = f_06023c84();
    f_060189b8(P<int>(m), model);
}

// 0x06023c70 (also a slave job): the menu preview's light, turned 0xA000 about X (0x0601a750).
void f_06023c70() { f_0601a750(0xa000, 0, 0); }

// 0x06023c84: place the course preview 0x060E5100: screen offset 0x060A882C, turned 0x80 more about Y (+28); this
// CPU's matrix (0x06017d18) moved to its position (+12) and turned by its X and Y angles (+24, +28); returned.
uint f_06023c84() {
    constexpr std::uint32_t o = 0x060e5100;
    f_060186e4(G<uint>(0x060a882c));
    G<int>(o + 28) = G<int>(o + 28) + 0x80;
    const Ptr<int> m = P<int>(f_06017d18());
    f_06017dd0(m, P<int>(o + 12));
    f_06017f76(m, G<int>(o + 24));
    f_06017fc2(m, G<int>(o + 28));
    return m.addr;
}

namespace {
// The menu's sprites slide by -0x060A88CC a frame while 0x060A88E8 is 1.
int sprite_slide() { return G<short>(0x060a88e8) == 1 ? -G<short>(0x060a88cc) : 0; }

// Move the sprite position at `pos` by `slide` and queue the sprite `sprite` there (0x06018360, depth 1.0).
void slide_sprite(std::uint32_t pos, int slide, std::uint32_t sprite) {
    G<int>(pos) = G<int>(pos) + slide;
    f_06018360(G<uint>(pos), sprite, 0x10000);
}

// The sprite record of a player's car (table at 0x06023D38 by the car byte).
std::uint32_t car_sprite(std::uint32_t car_byte) { return G<uint>(0x06023d38 + std::uint32_t(G<byte>(car_byte)) * 4); }
}  // namespace

// 0x06023cc0: the menu's choice 1 (single player) sprite: player 1's car (0x060AA80A) at 0x060A8858.
void f_06023cc0() { slide_sprite(0x060a8858, sprite_slide(), car_sprite(0x060aa80a)); }

// 0x06023d44: the Time Attack summary sprites: the car (table 0x06023DF8 by 0x060AA80A) at 0x060A8830, the gearbox
// (0x060AA809; table 0x06023E14, 0x06023E1C for the extra car's 0x0604001A) 0x20 rows above it, the course (table
// 0x06023E04 by 0x060AA87E) at 0x060A8834, the record 0x06048310 at 0x060A8838.
void f_06023d44() {
    const std::uint32_t car = std::uint32_t(std::int32_t(G<std::int8_t>(0x060aa80a))) * 4;
    f_06018360(G<uint>(0x060a8830), G<uint>(0x06023df8 + car), 0x10000);
    const std::uint32_t gears = G<short>(0x0604001a) == 0 ? 0x06023e14u : 0x06023e1cu;
    const std::uint32_t gear = std::uint32_t(std::int32_t(G<std::int8_t>(0x060aa809))) * 4;
    f_06018360(G<uint>(0x060a8830) - 0x200000u, G<uint>(gears + gear), 0x10000);
    f_06018360(G<uint>(0x060a8834), G<uint>(0x06023e04 + std::uint32_t(std::int32_t(G<short>(0x060aa87e))) * 4), 0x10000);
    f_06018360(G<uint>(0x060a8838), 0x06048310, 0x10000);
}

// 0x06023e24: the 2P select's summary sprites: the course (table 0x06023F98 by 0x060AA87E) at 0x060A8834; the two
// players' cars (table 0x06023F8C by 0x060AA80A / 0x060AA813) at 0x060A8830 and 0x58 rows below; their gearboxes
// (0x060AA809 / 0x060AA812; table 0x06023FA8, 0x06023FB0 for an extra car) 0xE to the right; the labels 0x060484D0
// and 0x06048508; from step 5 the handicap (table 0x06023FB8 by 0x0604003A) at 0x060A8844.
void f_06023e24() {
    const auto sprite = [](std::uint32_t table, std::uint32_t index_byte) {
        return G<uint>(table + std::uint32_t(std::int32_t(G<std::int8_t>(index_byte))) * 4);
    };
    const std::uint32_t pos = G<uint>(0x060a8830);
    f_06018360(G<uint>(0x060a8834), G<uint>(0x06023f98 + std::uint32_t(std::int32_t(G<short>(0x060aa87e))) * 4),
               0x10000);
    f_06018360(pos, sprite(0x06023f8c, 0x060aa80a), 0x10000);
    f_06018360(G<uint>(0x060a8830) + 0x580000u, sprite(0x06023f8c, 0x060aa813), 0x10000);
    f_06018360(G<uint>(0x060a8830) + 0xeu,
               sprite(G<std::int8_t>(0x0604002d) == 0 ? 0x06023fa8u : 0x06023fb0u, 0x060aa809), 0x10000);
    f_06018360(G<uint>(0x060a8830) + 0x58000eu,
               sprite(G<std::int8_t>(0x0604002e) == 0 ? 0x06023fa8u : 0x06023fb0u, 0x060aa812), 0x10000);
    f_06018360(G<uint>(0x060a8830) + 0x0020000eu, 0x060484d0, 0x10000);
    f_06018360(G<uint>(0x060a8830) + 0x0078000eu, 0x06048508, 0x10000);
    if (G<short>(0x060a88da) > 4) f_06018360(G<uint>(0x060a8844), sprite(0x06023fb8, 0x0604003a), 0x10000);
}

// 0x06023fc4: the menu's choice 2 (two players) sprites: the two records 0x06048460 / 0x06048498 at 0x060A8838 /
// 0x060A8840, player 1's car (0x060AA80A) at 0x060A8858 and player 2's (0x060AA813) at 0x060A885C.
void f_06023fc4() {
    const int slide = sprite_slide();
    slide_sprite(0x060a8838, slide, 0x06048460);
    slide_sprite(0x060a8840, slide, 0x06048498);
    slide_sprite(0x060a8858, slide, car_sprite(0x060aa80a));
    slide_sprite(0x060a885c, slide, car_sprite(0x060aa813));
}

}  // namespace stratos::game
