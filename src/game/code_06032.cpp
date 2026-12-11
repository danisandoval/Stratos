// Ported functions at 0x06032000-0x06032FFF.
#include "game/functions.h"
#include "game/records.h"

namespace stratos::game {

// 0x06032378: the closing picture after the best times (scene; the next one is the game select 0x0601f978). Set-up:
// 0x06005560, sound 0x0600f756(9, 0), 0x06004600, the picture's VDP2 blocks from the list at 0x06032508 (bias 0),
// colour offsets (enable 0x7F, select 1, all 0xFF, so it starts white), scroll words cleared, 0x060AA864/868 = 0x200,
// 0x060A8C30 = 0xFF, then 0x0600553c. Each frame steps 0x060A8C61 (jump table at 0x06032458): 0 fades the B offsets
// in by 20 a frame; 1 holds for 360 frames or until a confirm button; 2 fades out by 5 to 255 (or at once on a
// confirm), then sets 0x060AA87E = 0, 0x060AA80D = 1, ends the loop (bit 1 of 0x060AA803) and calls 0x06005560.
void f_06032378() {
    G<uint>(0x060a001c) = 0x0601f978u;  // next scene
    f_06005560();
    f_0600f756(9, 0);
    f_06004600();
    f_0602d330(0x06032508, 0);
    G<undefined2>(0x25f80110) = 0x7f;
    G<undefined2>(0x25f80112) = 1;
    for (uint reg = 0x25f80114; reg <= 0x25f8011e; reg += 2) G<undefined2>(reg) = 0xff;
    G<uint>(0x060aa8a0) = 0;
    G<uint>(0x060aa8a4) = 0;
    G<uint>(0x060aa8b0) = 0;
    G<undefined2>(0x060aa864) = 0x200;
    G<undefined2>(0x060aa868) = 0x200;
    G<int>(0x060a8c30) = 0xff;
    f_0600553c();
    G<byte>(0x060a8c61) = byte(0);
    auto set_b = [](int v) {
        G<short>(0x25f8011a) = short(v);
        G<short>(0x25f8011c) = short(v);
        G<short>(0x25f8011e) = short(v);
    };
    do {
        int level = G<int>(0x060a8c30);
        const bool confirm = (G<ushort>(0x060aa994) & 0x0e00) != 0;
        switch (G<byte>(0x060a8c61)) {
        case 0:
            level -= 20;
            if (level < 0) {
                G<byte>(0x060a8c61) = byte(1);
                level = 0;
            }
            set_b(level);
            G<int>(0x060a8c30) = level;
            break;
        case 1:
            ++level;
            if (confirm || level == 0x168) {
                G<byte>(0x060a8c61) = byte(2);
                level = 0;
            }
            G<int>(0x060a8c30) = level;
            break;
        case 2:
            level += 5;
            if (confirm || level >= 0xff) {
                G<undefined2>(0x060aa87e) = 0;
                G<byte>(0x060aa80d) = byte(1);
                G<byte>(0x060aa803) = byte(G<byte>(0x060aa803) | 2);
                f_06005560();
                level = 0;
            }
            set_b(level);
            G<int>(0x060a8c30) = level;
            break;
        default: break;  // the table has three entries
        }
        G<ushort>(0x060aa994) = 0;
        f_0600521c(0x2e);
    } while ((G<byte>(0x060aa803) & 2) == 0);
    G<byte>(0x060aa803) = byte(G<byte>(0x060aa803) & 0xfd);
}

namespace {
constexpr std::uint32_t kTaState = 0x060a8ca0;   // byte: the Time Attack result's state (table at 0x060328C0)
constexpr std::uint32_t kTaFade = 0x060a8c30;    // longword: colour offset level
constexpr std::uint32_t kTaFlash = 0x060a8c38;   // byte: frame count (r13 of the time tasks), the rank's flash
constexpr std::uint32_t kTaNoGo = 0x060a8ca4;    // byte: 1 when the REPLAY choice is not offered
constexpr std::uint32_t kTaTasks = 0x060e6000;   // 4 task blocks: the total and the three lap times (0x06032bb8)
constexpr std::uint32_t kTaBanner = 0x060e4180;  // the banner sprite object (0x06035110)
constexpr std::uint32_t kTaCar = 0x060e5180;     // the preview car object (0x060266fc)
constexpr std::uint32_t kWriter = 0x0602cc44, kWriterLit = 0x0602cc5c;  // digit writers: plain and highlighted

void ta_offset(std::int32_t v) {
    G<short>(0x25f80114) = short(v);
    G<short>(0x25f80116) = short(v);
    G<short>(0x25f80118) = short(v);
}
}  // namespace

// 0x06032514: the screen after a Time Attack race (scene; modes 4, 5, 7). The next scene is 0x060262a4 (the Time
// Attack menu), or 0x06015408 with 0x060AA810 = 2 when REPLAY YES is chosen. Set-up (interrupts masked on the SH-2):
// 0x060A88EA = 1, sound set 2 with request 60, the menu set (0x0601add8), the light (0x0601a750), the VDP2
// registers 0x25F80050 from 0x0603263C; the car state 0x060B00F5 = 8 after a replay; 0x060A8CA4 = 1 (no REPLAY)
// with 0x060B00F5 >= 10, for a total over 10 minutes or with 0x060A8C17 = 1. The RESULT set (disc list 0x06032620 with the bias
// 0x038B0000, or the cartridge) unpacked from the list 0x06032AB8, two colour blocks to 0x060EE800 / 0x060EEA00,
// the course's files (0x06026162); the palette cycle 0x060E4000 (0x060B8400 / 0x060EE800 / 0x060EEA00 into
// 0x060B8E00, 32 colours); the screen's pattern names; the time tasks (0x06032bb8, 4 blocks at 0x060E6000); the
// banner (0x060E4180, state 0); the preview car (0x060E5180, 0x06026510 / 0x0602672c, at 0x060A882C = 0xFFC50014);
// colour offsets from white (0xFF). Then once a frame, state 0x060A8CA0 (table at 0x060328C0):
// 0 fade in by 10; 1 Left / Right (0xC000) toggle REPLAY YES / NO (sound 0x3D), a confirm (0x0E00) sound 0x41, sound
//   command 6 (0, 0, 32) and state 2; 2 fade out by 20 (at once on a confirm), clear two blocks and end the scene.
// States 0 and 1 also draw the best and record times (0x06032b10) and run the time tasks; all draw the banner
// (0x06035110) and the car (0x060266fc, turning by 0x80), then 0x0601b284, the palette cycle (0x0602ef68) and the
// frame wait (state 0x2E), until bit 1 of 0x060AA803.
void f_06032514() {
    G<uint>(0x060a001c) = 0x060262a4u;
    G<short>(0x060a88ea) = 1;
    G<byte>(0x060aa825) = 0;
    G<byte>(0x060aa80d) = 1;
    f_060173ac(2, 60);
    f_06004600();
    f_06015e40();
    f_0601add8();
    f_060183d4();
    f_0601a750(0xa000, 0, 0);
    G<short>(0x25f80038) = 0;
    for (std::uint32_t i = 0; i < 8; ++i) G<ushort>(0x25f80050 + i * 2) = G<ushort>(0x0603263c + i * 2).get();
    if (G<char>(0x060aa810) == 2) G<byte>(0x060b00f5) = 8;
    G<byte>(kTaNoGo) = 0;
    if (G<std::int8_t>(0x060b00f5) >= 10 || G<int>(0x060b058c) > 0x100000 || G<char>(0x060a8c17) == 1)
        G<byte>(kTaNoGo) = 1;
    std::uint32_t bias = 0x038b0000;
    if ((G<byte>(0x060aa803) & 0x10) != 0) {
        f_0600f550(0x06032620);
    } else {
        bias = 0;
    }
    f_0602d370(f_0602d330(f_0602d2b8(0x06032ab8, bias), bias));
    f_0601d694(P<undefined4>(bias + 0x0283837c), P<undefined4>(0x060ee800), 0x10);
    f_0601d694(P<undefined4>(bias + 0x028383bc), P<undefined4>(0x060eea00), 0x10);
    f_06026162();
    G<short>(0x060aa8b0) = 0;
    G<short>(0x060aa8b2) = 0;
    for (std::uint32_t p = 0x060e4280; p != 0x060e4000;) G<uint>(p -= 4) = 0;
    constexpr std::uint32_t cycle = 0x060e4000;
    G<uint>(cycle + 4) = 0x060b8400u;
    G<uint>(cycle + 8) = 0x060ee800u;
    G<uint>(cycle + 12) = 0x060b8e00u;
    G<int>(cycle + 16) = 32;
    G<int>(cycle + 20) = 0;
    G<uint>(cycle + 24) = 0x060eea00u;
    G<int>(cycle + 28) = 0;
    f_0602ef2e(0x20a6, P<short>(0x25e38492), 9, 2);
    f_0602ef2e(0x203a, P<short>(0x25e38694), 7, 2);
    f_0602ef2e(0x203a, P<short>(0x25e3c4b2), 8, 2);
    f_0602ef2e(0x208a, P<short>(0x25e3c6b2), 9, 2);
    f_0602ef2e(0x205a, P<short>(0x25e3c8b2), 12, 2);
    if (G<char>(kTaNoGo) != 1) {
        f_0602ef2e(0x20da, P<short>(0x25e3cc2a), 8, 2);
        f_0602ef2e(0x20fa, P<short>(0x25e3cc3c), 4, 2);
        f_0602ef2e(0x70ca, P<short>(0x25e3cc46), 4, 2);
    }
    G<short>(0x25f800f8) = 0x406;
    G<short>(0x25f800fa) = 0x604;
    G<short>(0x25f800fc) = 2;
    f_0601bb5c(0x06032bb8, kTaTasks, 4);
    G<short>(kTaBanner + 68) = 0;
    for (std::uint32_t p = 0x060e5280; p != kTaCar;) G<uint>(p -= 4) = 0;
    f_06026510();
    G<uint>(kTaCar + 32) = 0x00078000u;
    f_0602672c(kTaCar);
    G<uint>(0x060a882c) = 0xffc50014u;
    G<byte>(0x060a8ca1) = 0;
    G<short>(0x25f80110) = 0x7f;
    ta_offset(0xff);
    G<int>(kTaFade) = 0xff;
    G<short>(0x060b9048) = 0xe0;
    f_0600553c();
    G<ushort>(0x060aa994) = 0;
    G<byte>(kTaState) = 0;
    G<byte>(0x060a8ca5) = 2;
    for (;;) {
        f_06017580();
        f_06018634();
        bool times = true;
        switch (G<byte>(kTaState)) {
        case 0: {
            std::int32_t v = G<int>(kTaFade) - 10;
            if (v < 0) {
                G<byte>(kTaState) = 1;
                v = 0;
            }
            ta_offset(v);
            G<int>(kTaFade) = v;
            break;
        }
        case 1: {
            const std::uint32_t press = G<ushort>(0x060aa994);
            G<ushort>(0x060aa994) = 0;
            f_06018634();
            if (G<char>(kTaNoGo) != 1 && (press & 0xc000) != 0) {
                f_06016fbc(0x3d);
                if (G<char>(0x060a8ca1) == 0) {
                    G<byte>(0x060a8ca1) = 1;
                    G<uint>(0x060a001c) = 0x06015408u;
                    G<byte>(0x060aa810) = 2;
                    f_0602ef2e(0x70fa, P<short>(0x25e3cc3c), 4, 2);
                    f_0602ef2e(0x20ca, P<short>(0x25e3cc46), 4, 2);
                } else {
                    G<byte>(0x060a8ca1) = 0;
                    G<uint>(0x060a001c) = 0x060262a4u;
                    G<byte>(0x060aa810) = 0;
                    f_0602ef2e(0x20fa, P<short>(0x25e3cc3c), 4, 2);
                    f_0602ef2e(0x70ca, P<short>(0x25e3cc46), 4, 2);
                }
            }
            if ((press & 0xe00) != 0) {
                f_06016fbc(0x41);
                G<byte>(kTaState) = 2;
                G<int>(kTaFade) = 0;
                f_06016f3c(0, 0, 32);
            }
            break;
        }
        case 2: {
            std::int32_t v = 0;
            if ((G<ushort>(0x060aa994) & 0xe00) != 0 || (v = G<int>(kTaFade) + 20) >= 0xff) {
                G<byte>(0x060aa803) = byte(G<byte>(0x060aa803) | 2);
                G<byte>(0x060aa80d) = 1;
                f_06005560();
                f_0601d986(0, P<undefined2>(0x25e3848a), 0x000d000c);
                f_0601d986(0, P<undefined2>(0x25e3c4aa), 0x00120011);
                v = 0;
            }
            ta_offset(v);
            G<int>(kTaFade) = v;
            times = false;
            break;
        }
        default: sat::fatal("0x06032514: state out of range");
        }
        if (times) {
            f_06032b10();
            G<byte>(kTaFlash) = byte(G<byte>(kTaFlash) + 1);
            f_0601bb02(kTaTasks, 4);
        }
        f_06035110(kTaBanner);
        f_060266fc(kTaCar, 0x80, 0x060a882c);
        f_0601b284();
        f_0602ef68(cycle);
        f_0600521c(0x2e);
        if ((G<byte>(0x060aa803) & 2) != 0) {
            G<byte>(0x060aa803) = byte(G<byte>(0x060aa803) & 0xfd);
            return;
        }
    }
}

// 0x06032b10: the Time Attack result's best and record times: the ghost's best (0x0602c9e8 with 1) at 0x25E3C9B4 and
// the course's best (0x0602c9e8 with 0) at 0x25E3C5B4, each highlighted (0x0602cc5c, and 0x060A8CA3 = 1) when it is
// this race's total 0x060B058C (unless 0x060AA82E is 1); the course's best lap (+40) at 0x25E3C7B4, highlighted when
// 0x060A8C63 is not 1.
void f_06032b10() {
    G<byte>(0x060a8ca3) = 0;
    const auto best = [](std::uint32_t list, std::uint32_t dst) {
        const std::uint32_t time = G<uint>(list);
        std::uint32_t writer = kWriter;
        if (time == G<uint>(0x060b058c) && G<char>(0x060aa82e) != 1) {
            writer = kWriterLit;
            G<byte>(0x060a8ca3) = 1;
        }
        write_time(dst, time, writer, 0, -1);
    };
    best(std::uint32_t(f_0602c9e8(1)), 0x25e3c9b4);
    const std::uint32_t list = std::uint32_t(f_0602c9e8(0));
    best(list, 0x25e3c5b4);
    write_time(0x25e3c7b4, G<uint>(list + 40), G<char>(0x060a8c63) == 1 ? kWriter : kWriterLit, 0, -1);
}

namespace {
// 0x06032cce: draw a time task's shown time (+60) on its row: the total (index 0) at 0x25E38594, lap n at 0x100 x
// (n + 1) further, two bytes left for ten minutes or more; highlighted (0x0602cc5c) for the total when 0x060A8CA3 is
// 1, for a lap when it is the best lap 0x060B0530 (neither when 0x060AA82E is 1).
void ta_time_draw(std::uint32_t block) {
    std::uint32_t dst = 0x25e38594;
    const std::uint32_t shown = G<uint>(block + 60);
    if ((shown & 0xf00000) != 0) dst -= 2;
    std::uint32_t writer = kWriter;
    const std::int32_t index = G<short>(block + 70);
    if (index == 0) {
        if (G<char>(0x060a8ca3) == 1 && G<char>(0x060aa82e) != 1) writer = kWriterLit;
    } else {
        dst += std::uint32_t(index + 1) << 8;
        if (G<uint>(block + 56) == G<uint>(0x060b0530) && G<char>(0x060aa82e) != 1) writer = kWriterLit;
    }
    write_time(dst, shown, writer, 0, -1);
}
}  // namespace

// 0x06032bb8: task, a time on the Time Attack result (block r14, index +70: 0 the total, 1-3 the laps from
// 0x060B058C): +56 the time (BCD, 24 bits), +60 the shown time from 0, +24 the step 1, +28 the digit mask 0xF, +32 a
// 20-frame delay. When the car did not finish (car state 0x060B00F5 != 8), the total (index 0) and laps past those
// done (0x060B00C8) are not shown: 0xCCCCC with the mask full; after a replay (0x060AA810 = 2) the time shows at once. 0x060A8C38 = 0, then 0x06032c24 from this frame.
void f_06032bb8(uint, uint block) {
    const std::int32_t index = G<short>(block + 70);
    const std::uint32_t time = G<uint>(0x060b058c + std::uint32_t(index) * 4) & 0xffffff;
    G<uint>(block + 56) = time;
    G<uint>(block + 60) = 0;
    G<int>(block + 24) = 1;
    G<uint>(block + 28) = 15;
    G<int>(block + 32) = 20;
    if (G<char>(0x060b00f5) != 8) {
        if (index == 0 || index > G<short>(0x060b00c8)) {
            G<uint>(block + 28) = 0xffffff;
            G<uint>(block + 56) = 0xccccc;
            G<uint>(block + 60) = 0xccccc;
        }
    }
    if (G<char>(0x060aa810) == 2) {
        G<uint>(block + 28) = 0xffffff;
        G<uint>(block + 60) = G<uint>(block + 56).get();
    }
    G<byte>(kTaFlash) = 0;
    G<uint>(block) = 0x06032c24u;
    f_06032c24(0, block);
}

// 0x06032c24: task, a time's frame (see 0x06032bb8): after the delay the shown time counts up digit by digit (the
// step +24 added every other frame by 0x060A8C38 until the masked digits +28 equal the time's, then the next digit:
// mask x 16 + 15, step x 16). Once all are shown (mask 0xFFFFFF), the total's task flashes the new record's rank
// 0x060A8C62 (ties share it) at 0x25E3858A / 0x25E3860A for 16 frames and clears it for 16 (0x060A8C38 reset).
// Then the time is drawn (0x06032cce).
void f_06032c24(uint, uint block) {
    const std::int32_t delay = G<int>(block + 32) - 1;
    if (delay != 0) {
        G<int>(block + 32) = delay;
        ta_time_draw(block);
        return;
    }
    const std::uint32_t shown = G<uint>(block + 60);
    std::uint32_t step = G<uint>(block + 24);
    if (shown == (G<uint>(block + 28) & G<uint>(block + 56))) {
        if (G<uint>(block + 28) == 0xffffff) {
            const std::uint32_t phase = std::uint32_t(std::int32_t(G<std::int8_t>(kTaFlash))) >> 4;
            if (phase == 0) {
                const std::int32_t place = G<std::int8_t>(0x060a8c62);
                if (place != -1) {
                    std::uint32_t at = G<uint>(0x060a8c74) - 4;
                    const std::uint32_t time = G<uint>(at);
                    std::int32_t rank = place + 1;
                    do {
                        --rank;
                        at -= 8;
                    } while (G<uint>(at) == time);
                    f_0602ef2e(short(0x2056 + rank * 8), P<short>(0x25e3858a), 4, 1);
                    f_0602ef2e(short(0x207e + rank * 8), P<short>(0x25e3860a), 4, 1);
                }
            } else {
                if (phase != 1) G<byte>(kTaFlash) = 0;
                f_0601d986(0, P<undefined2>(0x25e3858a), 0x00040002);
            }
            ta_time_draw(block);
            return;
        }
        const std::uint32_t mask = G<uint>(block + 28) * 16 + 15;
        G<uint>(block + 28) = mask;
        step <<= 4;
        G<uint>(block + 24) = step;
        if (shown == (mask & G<uint>(block + 56))) {
            ta_time_draw(block);
            return;
        }
    }
    if ((G<byte>(kTaFlash) & 1) == 0) G<uint>(block + 60) = shown + step;
    ta_time_draw(block);
}

// 0x06032d84: draw the Records screen's choice signs: clear the sign area (0x25E32500), then the sign list for the
// page (0x06032F08 page 5, 0x06032ED8 page 4 with laps 5, else 0x06032EA0): a longword group count, then per group
// four bytes (sign count, the choice it shows (low nibble: the value at +n of 0x06040040; the state at +n - 8),
// kind, option mask) and per sign two words (pattern name, cell offset). The first group is 16-bit names at
// 0x25E3C000 + offset (0x0602ef2e), the others 32-bit at 0x25E30000 (0x0602ef4a, the bank shifted by 8). A sign
// uses bank 0x5000, 0x4000 when its value is chosen, 0x7000 when chosen while its choice is being changed (state
// not 0, 2, 8 or 9). Kind 1 signs need their option bit; kind 3 drops signs 1 and 3 (counted down) with car 7;
// kind 2 needs the option bit for its sign 1.
void f_06032d84() {
    constexpr std::uint32_t kRec = 0x06040040;
    const auto rec = [](int i) { return int(G<std::int8_t>(kRec + std::uint32_t(i))); };
    f_0601d9a6(0, 0x25e32500, 0x00400008);
    std::uint32_t p = 0x06032ea0;
    if (rec(8) != 4)
        p = 0x06032f08;
    else if (rec(9) != 4)
        p = 0x06032ed8;
    std::uint32_t groups = G<uint>(p);
    p += 4;
    for (bool first = true; groups != 0; --groups, first = false) {
        const int count = G<std::int8_t>(p);
        const int choice = G<std::int8_t>(p + 1);
        const int kind = G<std::int8_t>(p + 2);
        const int mask = G<std::int8_t>(p + 3);
        p += 4;
        for (int n = count; n != 0; --n, p += 4) {
            if (kind == 3 && rec(12) == 7 && (n == 1 || n == 3)) continue;
            const bool needs_bit = kind == 1 || (kind == 2 && n == 1);
            if (needs_bit && (G<byte>(0x06040062) & std::uint32_t(mask)) == 0) continue;
            int bank = 0x5000;
            if (rec(choice & 15) - 4 == count - n) {
                bank = 0x4000;
                const int state = rec((choice & 15) - 8);
                if (state != 0 && state != 2 && state != 8 && state != 9) bank = 0x7000;
            }
            const int name = G<short>(p);
            const int offset = G<short>(p + 2);
            if (first)
                f_0602ef2e(short(name + bank), P<short>(0x25e3c000 + std::uint32_t(offset)), 12, 2);
            else
                f_0602ef4a(name + (bank << 8), P<int>(0x25e30000 + std::uint32_t(offset)), 12, 2);
        }
    }
}

// 0x06032f60: the Options screen (menu choice 5, set up by 0x06033970; scene). The next scene is the menus
// (0x06022894). Set-up: display wait (0x06005310), the VDP2 registers from the list at 0x06033958, the window and
// colour offsets cleared (offset enable 0x7F), the line scroll tables from 0x25E7FE6C / 0x25E7FC6C down (22 entries
// of 0xFF000000, then 0 below the first), the palette cycle block 0x060E4000 (0x060EE800, 0x060B8800, 0x060B8E00, 48
// colours, 0x060B8400), priorities, 0x060AA8E6 = 0x1F, the screen's state 0x060A8CC0 (word) 0, 0x060A8C30 = 1 and the
// pad repeat (0x0602d504). Then each frame (the loop at 0x06033030): the VDP1 list, the palette cycle, the frame
// wait (state 0x2E); bit 1 of 0x060AA803 ends it (cleared); else 0x06017580, the master's projection block, the pad
// with repeat (0x0602d524) and the step of the state byte 0x060A8CC0 (jump table at 0x060330E4).
void f_06032f60() {
    G<uint>(0x060a001c) = 0x06022894u;
    f_06005310();
    f_0602d370(0x06033958);
    G<uint>(0x060aa8a0) = 0;
    G<uint>(0x060aa8a4) = 0;
    G<uint>(0x060aa8b0) = 0;
    G<undefined2>(0x060aa870) = 0;
    G<undefined2>(0x060aa87a) = 0;
    G<undefined2>(0x25f80110) = 0x7f;
    G<undefined2>(0x25f80114) = 0;
    G<undefined2>(0x25f80116) = 0;
    G<undefined2>(0x25f80118) = 0;
    G<undefined2>(0x060b9044) = 0x200;
    std::uint32_t a = 0x25e7fe6c, b = 0x25e7fc6c;
    for (int n = 22; n != 0; --n) {
        a -= 4;
        b -= 4;
        G<uint>(a) = 0xff000000u;
        G<uint>(b) = 0xff000000u;
    }
    G<uint>(a - 4) = 0;
    constexpr std::uint32_t c = 0x060e4000;
    G<uint>(c + 4) = 0x060ee800u;
    G<uint>(c + 8) = 0x060b8800u;
    G<uint>(c + 12) = 0x060b8e00u;
    G<uint>(c + 16) = 48;
    G<uint>(c + 20) = 0;
    G<uint>(c + 24) = 0x060b8400u;
    G<uint>(c + 28) = 0;
    G<undefined2>(0x25f800f8) = 0x606;
    G<undefined2>(0x25f800fa) = 0x604;
    G<undefined2>(0x25f800fc) = 2;
    G<undefined2>(0x060aa8e6) = 0x1f;
    G<undefined2>(0x060a8cc0) = 0;
    G<uint>(0x060a8c30) = 1;
    f_0602d504();
    for (;;) {
        f_0601b284();
        f_0602ef68(0x060e4000);
        f_0600521c(0x2e);
        if ((G<byte>(0x060aa803) & 2) != 0) {
            G<byte>(0x060aa803) = byte(G<byte>(0x060aa803) & 0xfd);
            return;
        }
        f_06017580();
        f_06018634();
        const std::uint32_t pad = std::uint32_t(f_0602d524(0));
        G<undefined2>(0x060aa994) = 0;
        switch (G<byte>(0x060a8cc0)) {
        case 0: f_06033110(); break;
        case 1: f_0603312c(pad); break;
        case 2: f_060332ec(pad); break;
        case 3: f_060334aa(pad); break;
        case 4: f_060334f8(pad); break;
        case 5: f_060335da(); break;
        case 6: f_060336e4(pad); break;
        case 7: f_0603379a(pad); break;
        case 8: f_060337da(pad); break;
        case 9: f_06033894(pad); break;
        case 10: f_060338c4(pad); break;
        default: unported(G<uint>(0x060330e4 + std::uint32_t(G<byte>(0x060a8cc0)) * 4));
        }
    }
}

}  // namespace stratos::game
