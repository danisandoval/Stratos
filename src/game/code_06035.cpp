// Game code at 0x06035000-0x06035FFF (in the library range; game code by the lead's rule of 2026-12-03): the result
// screens' banner sprite and the 2 Player Battle result (0x0603539c) with its tasks.
#include "game/functions.h"
#include "game/records.h"

namespace stratos::game {

// 0x06035110: the result screens' banner (object `obj`, r14), by its state +68 (table at 0x06035138): 0 sets it up
// (+36 the course's sprite record from 0x06035180 by 0x060AA87E, +20 depth 0x10000, +56 position 0xFF780050, Y + 4
// in mode 10) and state 1, drawing nothing; 1 +4 = 24; 2 moves it up by 20 (+56) and +4 = 8; 1 and 2 then queue the
// sprite (0x06018360).
void f_06035110(uint obj) {
    const std::int32_t state = G<short>(obj + 68);
    switch (state) {
    case 0:
        G<uint>(obj + 36) = G<uint>(0x06035180 + std::uint32_t(G<short>(0x060aa87e)) * 4).get();
        G<int>(obj + 20) = 0x10000;
        G<uint>(obj + 56) = G<short>(0x060aa860) == 10 ? 0xff780054u : 0xff780050u;
        G<short>(obj + 68) = 1;
        return;
    case 1: G<int>(obj + 4) = 24; break;
    case 2:
        G<uint>(obj + 56) = G<uint>(obj + 56) + 0xffec0000u;
        G<int>(obj + 4) = state * 4;
        break;
    default: sat::fatal("0x06035110: state out of range");
    }
    f_06018360(G<uint>(obj + 56), G<uint>(obj + 36), G<int>(obj + 20));
}

namespace {
// The sprite tasks' common tail: queue the block's sprite (0x06018360 with +56 position, +36 record, +20 depth).
void task_sprite(std::uint32_t block, std::uint32_t pos) {
    f_06018360(pos, G<uint>(block + 36), G<int>(block + 20));
}

// The slide of states 2 of the sprite tasks: +56 moves by `dx` (X, high half), +4 counts down and state 0 at its end.
void task_slide(std::uint32_t block, std::uint32_t dx) {
    G<uint>(block + 56) = G<uint>(block + 56) + (dx << 16);
    const std::int32_t n = G<int>(block + 4) - 1;
    if (n == 0) G<short>(block + 68) = 0;
    G<int>(block + 4) = n;
}
}  // namespace

// 0x060351a8: task, the 2P result's player signs (blocks 0x060E6600, index +70 the player), by the state +68 (table
// 0x060351E8): 0 sets up (+36 the sprite from 0x0603522C, depth 0x10000, +56 at 0xFF60FFC0 for player 1, 0x0008FFC0
// for player 2) and state 1, drawing nothing; 1 +4 = 24; 2 slides by -20 / +20. Drawn 16 lower without the lap times
// (0x060AA827 > 0) or with 3 laps (0x060AA006).
void f_060351a8(uint, uint block) {
    const std::int32_t index = G<short>(block + 70);
    switch (G<short>(block + 68)) {
    case 0:
        G<uint>(block + 36) = G<uint>(0x0603522c + std::uint32_t(index) * 4).get();
        G<int>(block + 20) = 0x10000;
        G<uint>(block + 56) = index == 0 ? 0xff60ffc0u : 0x0008ffc0u;
        G<short>(block + 68) = 1;
        return;
    case 1: G<int>(block + 4) = 24; break;
    case 2: task_slide(block, index == 0 ? std::uint32_t(-20) : 20u); break;
    default: sat::fatal("0x060351a8: state out of range");
    }
    std::uint32_t pos = G<uint>(block + 56);
    if (G<std::int8_t>(0x060aa827) > 0 || G<short>(0x060aa006) == 3) pos += 16;
    task_sprite(block, pos);
}

// 0x06035260: task, the 2P result's centre sign (block 0x060E6700), by the state +68 (table 0x06035288): 0 sets up
// (+36 the sprite at the literal 0x060352B0, depth 0x10000, +56 at 0xFFF20053) and state 1, drawing nothing; 1 +4 =
// 24; 2 slides by +24.
void f_06035260(uint, uint block) {
    switch (G<short>(block + 68)) {
    case 0:
        G<uint>(block + 36) = G<uint>(0x060352b0).get();
        G<int>(block + 20) = 0x10000;
        G<uint>(block + 56) = 0xfff20053u;
        G<short>(block + 68) = 1;
        return;
    case 1: G<int>(block + 4) = 24; break;
    case 2: task_slide(block, 24); break;
    default: sat::fatal("0x06035260: state out of range");
    }
    task_sprite(block, G<uint>(block + 56));
}

// 0x060352dc: task, the 2P result's WIN / LOSE signs (blocks 0x060E6500, index +70 the player), by the state +68
// (table 0x06035304): 0 sets up (+36 the sprite from 0x06035350, depth 0x10000, +56 the position and +60 the slide
// step from the pairs at 0x06035358 by the winner 0x060B00B6 and the player) and state 1, drawing nothing; 1 +4 =
// 24; 2 slides by the step +60.
void f_060352dc(uint, uint block) {
    const std::int32_t index = G<short>(block + 70);
    switch (G<short>(block + 68)) {
    case 0: {
        G<uint>(block + 36) = G<uint>(0x06035350 + std::uint32_t(index) * 4).get();
        G<int>(block + 20) = 0x10000;
        const std::uint32_t at = std::uint32_t(((G<std::int8_t>(0x060b00b6) - 1) * 2 + index) * 8);
        G<uint>(block + 56) = G<uint>(0x06035358 + at).get();
        G<uint>(block + 60) = G<uint>(0x0603535c + at).get();
        G<short>(block + 68) = 1;
        return;
    }
    case 1: G<int>(block + 4) = 24; break;
    case 2: task_slide(block, G<uint>(block + 60)); break;
    default: sat::fatal("0x060352dc: state out of range");
    }
    task_sprite(block, G<uint>(block + 56));
}

namespace {
constexpr std::uint32_t kVsState = 0x060a8ca0;  // byte: the 2P result's state (table at 0x060356E8)
constexpr std::uint32_t kVsFade = 0x060a8c30;   // longword: colour offset level
constexpr std::uint32_t kVsCount = 0x060a8c38;  // byte: frame count (r13 of the lap time tasks)
constexpr std::uint32_t kVsTimes = 0x060e6000;  // the lap time tasks (0x060358f8), 2 x 0x060AA006 blocks

void vs_offset(std::int32_t v) {
    G<short>(0x25f80114) = short(v);
    G<short>(0x25f80116) = short(v);
    G<short>(0x25f80118) = short(v);
}

bool vs_lap_times() { return G<std::int8_t>(0x060aa827) <= 0; }
int vs_time_tasks() { return G<short>(0x060aa006) * 2; }
}  // namespace

// 0x0603539c: the 2 Player Battle result (scene, after the race 0x06011108). The next scene is 0x0602b7e4 (back to
// the 2P select). Set-up (interrupts masked on the SH-2): 0x06005560, 0x060A88EA = 1, sound set 2 with request 60,
// the menu set (0x0601add8), the VDP2 registers 0x25F80050 from 0x06035474, scroll words, the RESULT2 set (disc list
// 0x06035458 with the bias 0x038B0000, or the cartridge) unpacked from the list 0x060358A8, the course pictures
// (0x0602b6c2); with lap times (0x060AA827 <= 0) the two LAP blocks (one row lower with 3 laps 0x060AA006); the
// winning time (0x060B050C, 0x060B0B0C when player 2 won, 0x060B00B6 = 2) at 0x25E3CCC0; the tasks: lap times
// (0x060358f8 at 0x060E6000, 2 x 0x060AA006 blocks), WIN / LOSE (0x060352dc), the player signs (0x060351a8), the
// centre sign (0x06035260); the two preview cars (0x060E5180 / 0x060E5580 at 0x060A882C / 0x060A883C); the banner
// (0x060E4180, state 0); colour offsets from white. Then once a frame (0x06017580, 0x06018634, slave job 0x0601864a),
// state 0x060A8CA0: 0 fade in by 10 (mode 6 ends the scene at once with 0x060AA810 = 0); 1 a press of 0x0F00:
// sound 0x41, sound command 6 (0, 0, 32), state 2; 2 fade out by 20 (at once on a press), clear two blocks and end.
// States 0 and 1 count 0x060A8C38 and run the lap time tasks. Each frame then the banner (0x06035110), the light
// (0x06023c70 here and as a slave job), the preview cars (0x0602674c), the light 0x0601a750(-0x2000), the sign
// tasks, 0x06017bac, 0x0601b284 and the frame wait (state 0x2E), until bit 1 of 0x060AA803.
void f_0603539c() {
    G<uint>(0x060a001c) = 0x0602b7e4u;
    f_06005560();
    G<short>(0x060a88ea) = 1;
    G<byte>(0x060aa80d) = 1;
    f_060173ac(2, 60);
    f_06004600();
    f_06015e40();
    f_0601add8();
    f_060183d4();
    G<short>(0x25f80038) = 0;
    for (std::uint32_t i = 0; i < 8; ++i) G<ushort>(0x25f80050 + i * 2) = G<ushort>(0x06035474 + i * 2).get();
    G<short>(0x060aa864) = 0;
    G<short>(0x060aa868) = 0x100;
    std::uint32_t bias = 0x038b0000;
    if ((G<byte>(0x060aa803) & 0x10) != 0) {
        f_0600f550(0x06035458);
    } else {
        bias = 0;
    }
    f_0602d370(f_0602d330(f_0602d2b8(0x060358a8, bias), bias));
    f_0602b6c2();
    G<uint>(0x060aa8b0) = 0;
    const std::uint32_t row = G<short>(0x060aa006) == 3 ? 0x100u : 0u;
    if (vs_lap_times()) {
        f_0602ef2e(0x203a, P<short>(0x25e38410 + row), 7, 2);
        f_0602ef2e(0x20ae, P<short>(0x25e3c43a + row), 7, 2);
    }
    const std::uint32_t total = G<std::int8_t>(0x060b00b6) == 2 ? 0x060b0b0cu : 0x060b050cu;
    write_time(0x25e3ccc0, G<uint>(total), 0x0602cc44, 0, -1);
    G<short>(0x25f800f8) = 0x406;
    G<short>(0x25f800fa) = 0x604;
    G<short>(0x25f800fc) = 2;
    for (std::uint32_t p = 0x060e5280; p != 0x060e5180;) G<uint>(p -= 4) = 0;
    if (vs_lap_times()) f_0601bb5c(0x060358f8, kVsTimes, vs_time_tasks());
    f_0601bb5c(0x060352dc, 0x060e6500, 2);
    f_0601bb5c(0x060351a8, 0x060e6600, 2);
    f_0601bb5c(0x06035260, 0x060e6700, 1);
    f_06026510();
    G<uint>(0x060a882c) = 0xffac0014u;
    G<uint>(0x060a883c) = 0x00540014u;
    G<uint>(0x060e5180 + 32) = 0x00078000u;
    f_0602672c(0x060e5180);
    G<uint>(0x060e5580 + 32) = 0x00078000u;
    f_06026734(0x060e5580);
    G<short>(0x060e4180 + 68) = 0;
    G<short>(0x25f80110) = 0x7f;
    vs_offset(0xff);
    G<int>(kVsFade) = 0xff;
    G<short>(0x060b9048) = 0xe0;
    f_0600553c();
    G<byte>(kVsCount) = 0;
    G<ushort>(0x060aa994) = 0;
    G<byte>(kVsState) = 0;
    for (;;) {
        f_06017580();
        f_06018634();
        f_06017b90(0x0601864a);
        bool count = true;
        switch (G<byte>(kVsState)) {
        case 0: {
            std::int32_t v = G<int>(kVsFade) - 10;
            if (v < 0) {
                G<byte>(kVsState) = 1;
                v = 0;
            }
            vs_offset(v);
            G<int>(kVsFade) = v;
            if (G<short>(0x060aa860) == 6) {
                G<byte>(0x060aa810) = 0;
                G<byte>(0x060aa803) = byte(G<byte>(0x060aa803) | 2);
                count = false;
            }
            break;
        }
        case 1: {
            const std::uint32_t press = G<ushort>(0x060aa994);
            G<ushort>(0x060aa994) = 0;
            f_06018634();
            f_06017b90(0x0601864a);
            if ((press & 0xf00) != 0) {
                f_06016fbc(0x41);
                G<int>(kVsFade) = 0;
                G<byte>(kVsState) = 2;
                f_06016f3c(0, 0, 32);
            }
            break;
        }
        case 2: {
            std::int32_t v = 0;
            if ((G<ushort>(0x060aa994) & 0xf00) != 0 || (v = G<int>(kVsFade) + 20) >= 0xff) {
                G<byte>(0x060aa803) = byte(G<byte>(0x060aa803) | 2);
                G<byte>(0x060aa80d) = 1;
                f_06005560();
                f_0601d986(0, P<undefined2>(0x25e3840a), 0x000c000c);
                f_0601d986(0, P<undefined2>(0x25e3c42a), 0x00130013);
                v = 0;
            }
            vs_offset(v);
            G<int>(kVsFade) = v;
            count = false;
            break;
        }
        default: sat::fatal("0x0603539c: state out of range");
        }
        if (count) {
            G<byte>(kVsCount) = byte(G<byte>(kVsCount) + 1);
            if (vs_lap_times()) f_0601bb02(kVsTimes, vs_time_tasks());
        }
        f_06035110(0x060e4180);
        f_06023c70();
        f_06017b90(0x06023c70);
        f_0602674c();
        f_0601a750(-0x2000, 0, 0);
        f_0601bb02(0x060e6500, 2);
        f_0601bb02(0x060e6600, 2);
        f_0601bb02(0x060e6700, 1);
        f_06017bac();
        f_0601b284();
        f_0600521c(0x2e);
        if ((G<byte>(0x060aa803) & 2) != 0) {
            G<byte>(0x060aa803) = byte(G<byte>(0x060aa803) & 0xfd);
            return;
        }
    }
}

namespace {
// 0x060359d4: draw a lap time task's shown time (+60): player 1's laps (index < 0x060AA006) from 0x25E38510, player
// 2's from 0x25E3C53A, a row (0x100) a lap, two bytes left for ten minutes or more, one row lower with 3 laps.
void vs_time_draw(std::uint32_t block) {
    const std::int32_t laps = G<short>(0x060aa006);
    std::int32_t index = G<short>(block + 70);
    std::uint32_t dst = 0x25e38510;
    if (index >= laps) {
        dst = 0x25e3c53a;
        index -= laps;
    }
    dst += std::uint32_t(index) << 8;
    const std::uint32_t shown = G<uint>(block + 60);
    if ((shown & 0xf00000) != 0) dst -= 2;
    if (laps == 3) dst += 0x100;
    write_time(dst, shown, 0x0602cc44, 0, -1);
}
}  // namespace

// 0x060358f8: task, a lap time on the 2P result (block r14, index +70: player 1's laps, then player 2's from
// 0x060AA006 on; times 0x060B0510.. / 0x060B0B10..). A lap past the player's laps done (0x060B00C8 / 0x060B06C8) is
// 0xCCCCC with the mask full, unless that player won (0x060B00B6). Otherwise +56 the time, +60 shown from 0, +28 the
// digit mask 0xF; +24 the step 1, +32 a 20-frame delay; 0x060A8C38 = 0, then 0x06035988 from this frame.
void f_060358f8(uint, uint block) {
    std::int32_t index = G<short>(block + 70);
    const std::int32_t laps = G<short>(0x060aa006);
    std::uint32_t times = 0x060b0510;
    std::int32_t done = G<short>(0x060b00c8), player = 1;
    if (index >= laps) {
        times = 0x060b0b10;
        index -= laps;
        done = G<short>(0x060b06c8);
        player = 2;
    }
    if (G<std::int8_t>(0x060b00b6) != player && index >= done) {
        G<uint>(block + 28) = 0xffffff;
        G<uint>(block + 56) = 0xccccc;
        G<uint>(block + 60) = 0xccccc;
    } else {
        G<uint>(block + 56) = G<uint>(times + std::uint32_t(index) * 4) & 0xffffff;
        G<uint>(block + 60) = 0;
        G<uint>(block + 28) = 15;
    }
    G<int>(block + 24) = 1;
    G<int>(block + 32) = 20;
    G<byte>(kVsCount) = 0;
    G<uint>(block) = 0x06035988u;
    f_06035988(0, block);
}

// 0x06035988: task, a lap time's frame (see 0x060358f8): after the delay the shown time counts up digit by digit
// (the step +24 added on even counts of 0x060A8C38 until the masked digits +28 equal the time's, then the next digit:
// mask x 16 + 15, step x 16), then the time is drawn (0x060359d4).
void f_06035988(uint, uint block) {
    const std::int32_t delay = G<int>(block + 32) - 1;
    if (delay != 0) {
        G<int>(block + 32) = delay;
        vs_time_draw(block);
        return;
    }
    const std::uint32_t shown = G<uint>(block + 60);
    std::uint32_t step = G<uint>(block + 24);
    if (shown == (G<uint>(block + 28) & G<uint>(block + 56))) {
        if (G<uint>(block + 28) == 0xffffff) {
            vs_time_draw(block);
            return;
        }
        const std::uint32_t mask = G<uint>(block + 28) * 16 + 15;
        G<uint>(block + 28) = mask;
        step <<= 4;
        G<uint>(block + 24) = step;
        if (shown == (mask & G<uint>(block + 56))) {
            vs_time_draw(block);
            return;
        }
    }
    if ((G<byte>(kVsCount) & 1) == 0) G<uint>(block + 60) = shown + step;
    vs_time_draw(block);
}

}  // namespace stratos::game
