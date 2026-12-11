// Ported functions at 0x06011000-0x06011FFF: the race scene and its frame, the race screen set-up (scroll screen
// pattern names).
#include "game/functions.h"
#include "game/game.h"
#include "game/rate.h"

namespace stratos::game {

namespace {
// The race frame by the mode byte 0x060AA807 (16-bit offsets at `table`, from `base`, the bsrf's return address).
void race_mode_frame(std::uint32_t table, std::uint32_t base) {
    const std::int32_t mode = G<std::int8_t>(0x060aa807);
    const std::uint32_t at = base + std::uint32_t(std::int32_t(G<short>(table + std::uint32_t(mode))));
    switch (at) {
    case 0x060112b4: f_060112b4(); break;
    case 0x0601132c: f_0601132c(); break;
    case 0x060113dc: f_060113dc(); break;
    case 0x0601149c: f_0601149c(); break;
    case 0x060114b4: f_060114b4(); break;
    case 0x060114d4: f_060114d4(); break;
    default: unported(at);
    }
}

void race_end();

// The race frame's path by the mode 0x060AA860 (0x06005b78's 16-bit offsets at 0x06005B84).
std::uint32_t race_work_path() {
    const std::int32_t mode = G<short>(0x060aa860);
    return 0x06005b84 + std::uint32_t(std::int32_t(G<short>(0x06005b84 + std::uint32_t(mode))));
}

// The rule by mode for a race scene's rate (D0007): the paths it converts. 0x06005b90 (modes 0 / 2) and 0x06005c30
// (modes 4-8: time attack with its ghost or record car, a ghost watched from the records), with the player car driven
// by a pad or replayed (+8 2 or 4: step 4's odd pad words), in the race scene 0x06011170; 0x06005cb8 (mode 10, 2 Player
// Battle: both cars on pads, step 6) in the two-player race scene 0x06011108.
bool live_race() {
    const std::uint32_t at = race_work_path();
    return at == 0x06005b90 || at == 0x06005c30 || at == 0x06005cb8;
}
}  // namespace

// 0x06011108: the two-player race (scene): as 0x06011170 with state 0x3004, the frame (offsets at 0x06011164) before
// 0x06017580, and the frame wait with state 50; the same end (0x060111a8).
// At tick 60 (D0007 step 6) the loop takes one field a step, as 0x06011170's: the frame, then one wait in which
// vblank-in state 0x30 also does state 0x32's work (0x06004f54). The fade runs every step (half moves), the sound fade
// on the even sub-step. No frame point is set: snapshots resume only the one-player race scene.
void f_06011108() {
    rate::enter_scene(live_race());
    do {
        G<undefined2>(0x060aa800) = 0x3004;
        race_mode_frame(0x06011164, 0x06011120);
        f_06017580();
        if (rate::one_field()) {
            f_060225dc();  // (every step: half its moves)
            if (rate::full()) f_06017374();
            rate::end_step();
            while (G<std::uint8_t>(0x060aa800) != 0) wait_field();
        } else {
            f_060225dc();
            f_06017374();
            f_0600521c(50);
        }
    } while ((G<byte>(0x060aa803) & 2) == 0);
    rate::leave_scene();
    race_end();
}

// 0x06011170: the race (scene): state 0x2404, 0x06017580, the frame by the mode byte 0x060AA807 (16-bit offsets at
// 0x060112A8: 0 race 0x060112b4, 2 pause 0x0601132c, ...), the fade step (0x060225dc), 0x06017374 and the frame wait
// with state 38, until bit 1 of 0x060AA803. Then: mode 0 goes to 0x06017548 and 0x06006a18; otherwise the next
// scene (0x0602FF84 unless the mode 0x060AA860 (offsets at 0x06011200) and the pause menu's choice 0x060AA821
// choose another), then
// 0x0601753c, 0x06017514 and 0x06006ba8. (The SH-2 code first enables interrupts: SR = 0.)
// `resumed`: a snapshot taken at the frame wait was restored (sat/snapshot.h), so the first pass starts after it.
// At tick 60 (D0007, game/rate.h) the loop takes one field a step: the frame, then one wait in which vblank-in state
// 0x24 also does state 0x26's work (0x06004f18); that wait is the frame point. The fade runs every step (half moves);
// the sound fade on the even sub-step (its counts are in 30 Hz frames).
static void race_scene(bool resumed) {
    if (!resumed) rate::enter_scene(live_race());
    // A resume goes on after the frame wait, which would have cleared the frame point (restored with the snapshot);
    // left set, the next mid-frame wait would read as a frame point.
    if (resumed) sat::machine().frame_point = 0;
    do {
        if (!resumed && rate::one_field()) {
            G<undefined2>(0x060aa800) = 0x2404;
            f_06017580();
            race_mode_frame(0x060112a8, 0x0601118e);
            f_060225dc();  // (every step: half its moves, 0x060225dc)
            if (rate::full()) f_06017374();
            rate::end_step();
            sat::machine().frame_point = 0x06011170;
            while (G<std::uint8_t>(0x060aa800) != 0) wait_field();
            sat::machine().frame_point = 0;
        } else if (!resumed) {
            G<undefined2>(0x060aa800) = 0x2404;
            f_06017580();
            race_mode_frame(0x060112a8, 0x0601118e);
            f_060225dc();
            f_06017374();
            // 0x0600521c(38): wait for the vblank-in handler to be idle, then run state 38 to its end. That second
            // wait is the frame point snapshots are taken at.
            while (G<std::uint8_t>(0x060aa800) != 0) wait_field();
            sat::machine().frame_point = 0x06011170;
            f_0600520c(38);
            sat::machine().frame_point = 0;
        }
        resumed = false;
    } while ((G<byte>(0x060aa803) & 2) == 0);
    rate::leave_scene();
    race_end();
}

namespace {
// 0x060111a8: the end of both race scenes.
void race_end() {
    f_06017080();
    G<byte>(0x060aa803) = byte(G<byte>(0x060aa803) & 0xfd);
    G<byte>(0x060aa80d) = byte(G<byte>(0x060aa80d) | 1);
    G<byte>(0x060aa825) = byte(G<byte>(0x060aa825) & 0xfe);
    if (G<std::int8_t>(0x060aa807) == 0) {
        f_06017548();
        f_06006a18();
        return;
    }
    constexpr std::uint32_t kScene = 0x060a001c;
    G<uint>(kScene) = 0x0602ff84u;
    const std::int32_t choice = G<std::int8_t>(0x060aa821);
    if (choice == 2) G<byte>(0x060aa825) = byte(G<byte>(0x060aa825) | 1);
    const bool two = G<char>(0x060aa810) == 2;
    const std::uint32_t at = 0x06011200 + std::uint32_t(std::int32_t(G<short>(0x06011200 + std::uint32_t(G<short>(0x060aa860)))));
    switch (at) {
    case 0x0601120c:
        G<uint>(kScene) = choice == 2 ? 0x06010f0cu : 0x0602b7e4u;
        break;
    case 0x0601121c:
        if (!two) G<uint>(kScene) = choice == 2 ? 0x06010f0cu : 0x0601f978u;
        break;
    case 0x06011234:
        if (two && choice == 2) G<uint>(kScene) = 0x06010f0cu;
        break;
    case 0x0601124c:
        G<byte>(0x060aa825) = byte(G<byte>(0x060aa825) & 0xfe);
        if (!two) {
            if (G<short>(0x060aa87e) != 3) {
                G<short>(0x060aa87e) = 0;
                G<uint>(kScene) = choice == 1 ? 0x0601f978u : 0x06015408u;
            }
            G<byte>(0x060aa82a) = byte(G<byte>(0x060aa82a) | 1);
        } else if (choice == 2) {
            G<uint>(kScene) = 0x06015408u;
            G<short>(0x060aa87e) = 0;
        }
        break;
    default: unported(at);
    }
    f_0601753c();
    f_06017514();
    f_06006ba8();
}
}  // namespace

void f_06011170() { race_scene(false); }
void resume_race_scene() { race_scene(true); }

// 0x060112b4: the race frame: CCR = 0x11, the frame's work (0x060123f8), the frame counters 0x060AA168 (longword)
// and 0x060AA004 (word), CCR = 0x11, 0x06005b78; when bit 6 of 0x060AA803 is set, the pads' presses (0x060AA994,
// 0x060AA99A) to 0x060AA00A / 0x060AA00C (0x060085ec / 0x060085f4): Start on pad 1 pauses (mode 2, 0x060AA829 = 0),
// Start on pad 2 too in mode 10 (0x060AA829 = 1). The presses are then cleared.
// At tick 60 (D0007) the race screen's parts (VDP2 cells: timers, speed, messages, the finish sequence) and the
// frame counters run on the even sub-step: they count 30 Hz frames; the odd one shows the speed (race_screen_odd_step).
// The cars' frame and the pads run every step.
void f_060112b4() {
    G<undefined1>(0xfffffe92) = 0x11;
    if (rate::full()) {
        f_060123f8();
        G<uint>(0x060aa168) = G<uint>(0x060aa168) + 1;
        G<ushort>(0x060aa004) = ushort(G<ushort>(0x060aa004) + 1);
    } else {
        race_screen_odd_step();
    }
    G<undefined1>(0xfffffe92) = 0x11;
    f_06005b78();
    constexpr std::uint32_t kPads = 0x060aa990;
    constexpr ushort kStart = 0x0800;
    if ((G<byte>(0x060aa803) & 0x40) != 0) {
        const ushort pad1 = G<ushort>(kPads + 4);
        f_060085ec(pad1);
        if (pad1 & kStart) {
            G<byte>(0x060aa807) = 2;
            G<byte>(0x060aa829) = 0;
        }
        const ushort pad2 = G<ushort>(kPads + 10);
        f_060085f4(pad2);
        if ((pad2 & kStart) && G<short>(0x060aa860) == 10) {
            G<byte>(0x060aa807) = 2;
            G<byte>(0x060aa829) = 1;
        }
    }
    G<ushort>(kPads + 4) = 0;
    G<ushort>(kPads + 10) = 0;
}

// 0x0601132c: the pause: stop the sound (0x06017474), the pause screen (0x06013ba4), mode 4.
void f_0601132c() {
    f_06017474();
    f_06013ba4();
    G<byte>(0x060aa807) = 4;
}

namespace {
constexpr std::uint32_t kPausePads = 0x060aa990;    // pad 1 held / pressed at +0 / +4, pad 2 at +6 / +10
constexpr std::uint32_t kPauseChoice = 0x060aa821;  // the pause menu's choice (0..2); +3 its panel flags

void clear_pause_presses() {
    G<ushort>(kPausePads + 4) = 0;
    G<ushort>(kPausePads + 10) = 0;
}
}  // namespace

// 0x060113dc: the pause menu (mode 4), read from the pad that paused (0x060AA829: 0 pad 1, else pad 2). Holding
// exactly 0x0070 (A+B+C) hides the panel (flags 0x060AA824 bits 0 and 1 set, 0x06013bc0) or, when it is hidden
// and the latch bit 0 is clear, shows it again (0x06013bb0); bit 0 latches until the buttons change. While hidden,
// any press shows it again. Otherwise the presses move the choice 0x060AA821 (bit 13 down to at most 2, bit 12
// up to 0; either clears the blink 0x060AA823), Start (bit 11) sets the mode from the bytes at 0x06011498 by the
// choice; the presses are then cleared and the cursor drawn (0x06013bcc).
void f_060113dc() {
    constexpr std::uint32_t kFlags = kPauseChoice + 3;
    const bool second = G<std::int8_t>(0x060aa829) != 0;
    const std::uint32_t press = kPausePads + (second ? 10 : 4);
    auto show = [&](byte flags) {
        G<byte>(kFlags) = byte((flags | 1) & 0xfd);
        clear_pause_presses();
        f_06013bb0();
    };
    const byte flags = G<byte>(kFlags);
    if (G<short>(kPausePads + (second ? 6 : 0)) == 0x70) {
        if (flags & 1) {
            if (flags & 2) return;
        } else if (flags & 2) {
            show(flags);
            return;
        } else {
            G<byte>(kFlags) = byte(flags | 3);
            clear_pause_presses();
            f_06013bc0();
            return;
        }
    } else {
        const byte now = byte(flags & 0xfe);
        G<byte>(kFlags) = now;
        if (now & 2) {
            if (G<short>(press) != 0) show(G<byte>(kFlags));
            return;
        }
    }
    const ushort keys = G<ushort>(press);
    if (keys & 0x2000) {
        const std::int32_t choice = G<std::int8_t>(kPauseChoice);
        if (choice < 2) {
            G<std::int8_t>(kPauseChoice) = std::int8_t(choice + 1);
            G<byte>(kPauseChoice + 2) = 0;
        }
    }
    if (keys & 0x1000) {
        const std::int32_t choice = G<std::int8_t>(kPauseChoice);
        if (0 < choice) {
            G<std::int8_t>(kPauseChoice) = std::int8_t(choice - 1);
            G<byte>(kPauseChoice + 2) = 0;
        }
    }
    if (keys & 0x0800) {
        const std::int32_t choice = G<std::int8_t>(kPauseChoice);
        G<byte>(0x060aa807) = G<byte>(0x06011498 + std::uint32_t(choice));
    }
    clear_pause_presses();
    f_06013bcc();
}

// 0x0601149c: resume (mode 6): restart the sound (0x060174ec), clear the pause panel (0x06013bc0), mode 0.
void f_0601149c() {
    f_060174ec();
    f_06013bc0();
    G<byte>(0x060aa807) = 0;
}

// 0x060114b4: quit from the pause (mode 8): clear the presses and the panel, mode 10, fade 1 (0x0600585c).
void f_060114b4() {
    clear_pause_presses();
    f_06013bc0();
    G<byte>(0x060aa807) = 10;
    f_0600585c(1);
}

// 0x060114d4: wait for the fade (mode 10): clear the presses; once bit 5 of 0x060AA803 is clear, set bit 1 (the
// race scene's loop ends).
void f_060114d4() {
    clear_pause_presses();
    if ((G<byte>(0x060aa803) & 0x20) == 0) G<byte>(0x060aa803) = byte(G<byte>(0x060aa803) | 2);
}

// 0x0601151c: the race screen: load the file list at 0x06011540 (0x0600f550), then by the mode 0x060AA860 (16-bit
// offsets at 0x06011534). Mode 0: the screen parts 0x060117dc, 0x06011c18, 0x06011c98, 0x06011de8, 0x0601187c,
// 0x06011bd8 and 0x06011e60, then the course's pattern blocks (the list for course 0x060AA882 in the table at
// 0x002981FC: a count, then entries of source r4, destination r5, columns r6, rows r7 (16-bit), add r9 and a
// routine offset into 0x060115AC), BGON 0x25F80020 and its copy 0x060AA8E6 = 0x1C.
void f_0601151c() {
    f_0600f550(0x06011540);
    const std::uint32_t at =
        0x06011532 + std::uint32_t(std::int32_t(G<short>(0x06011534 + std::uint32_t(std::int32_t(G<short>(0x060aa860))))));
    switch (at) {
    case 0x0601155c: {
        f_060117dc();
        f_06011c18();
        f_06011c98();
        f_06011de8();
        f_0601187c();
        f_06011bd8();
        f_06011e60();
        std::uint32_t rec = G<uint>(0x002981fc + std::uint32_t(std::int32_t(G<short>(0x060aa882))));
        std::uint32_t count = G<uint>(rec);
        rec += 4;
        do {
            const std::uint32_t r4 = G<uint>(rec), r5 = G<uint>(rec + 4);
            const int r6 = G<short>(rec + 8), r7 = G<short>(rec + 10);
            const int r9 = G<int>(rec + 12);
            const std::uint32_t r10 = G<uint>(rec + 16);
            rec += 20;
            const std::uint32_t fn = G<uint>(0x060115ac + r10);
            switch (fn) {
            case 0x060056b4: f_060056b4(P<short>(r4), P<int>(r5), r6, r7, r9); break;
            case 0x060056bc: f_060056bc(P<byte>(r4), P<int>(r5), r6, r7, r9); break;
            case 0x060056c4: f_060056c4(P<byte>(r4), P<int>(r5), r6, r7, r9); break;
            case 0x06005704: f_06005704(int(r4), P<int>(r5), r6, r7, r9); break;
            default: unported(fn);
            }
        } while (--count != 0);
        G<undefined2>(0x25f80020) = 0x1c;
        G<undefined2>(0x060aa8e6) = 0x1c;
        break;
    }
    case 0x060115bc: {  // Practice (mode 2)
        f_060117dc();
        f_06011c18();
        f_06011c98();
        f_06011de8();
        f_0601187c();
        f_06011bd8();
        f_06011e60();
        f_060056bc(P<byte>(0x0020060c), P<int>(0x25e2a534), 7, 5, 0x00100062);
        f_060056bc(P<byte>(0x0020060c), P<int>(0x25e2e534), 7, 5, 0x00100062);
        f_06005704(0, P<int>(0x25e2a234), 18, 3, 0x0010031a);
        // The lap boxes: for `laps` (0x060AA006) the list at 0x00298598 + (laps - 1) * 4 of source / destination
        // pairs, 15 x 2 names each; then the lap numbers (0x0029855C by laps) and the course's name (0x0029853C by
        // 0x060AA884: source and add) at 0x25E2E210.
        const int laps = G<short>(0x060aa006);
        const std::uint32_t by_laps = std::uint32_t(laps - 1) * 4;
        std::uint32_t pair = G<uint>(0x00298598 + by_laps);
        for (int n = laps; n != 0; --n, pair += 8)
            f_060056bc(P<byte>(G<uint>(pair)), P<int>(G<uint>(pair + 4)), 15, 2, 0x001003be);
        f_06005704(0, P<int>(G<uint>(0x0029855c + by_laps)), 16, 2, 0x0010042a);
        const std::uint32_t name = 0x0029853c + std::uint32_t(std::int32_t(G<short>(0x060aa884)));
        f_060056bc(P<byte>(G<uint>(name)), P<int>(0x25e2e210), 36, 3, G<int>(name + 4));
        G<undefined2>(0x25f80020) = 0x1c;
        G<undefined2>(0x060aa8e6) = 0x1c;
        break;
    }
    case 0x06011660:  // Time Attack (modes 4 and 8)
        f_060117dc();
        f_06011cbc();
        f_06011de8();
        f_060118b4();
        f_06011bd8();
        f_060056bc(P<byte>(0x002000f8), P<int>(0x25e2cc14), 34, 4, 0x00600a1e);
        G<undefined2>(0x25f80020) = 0x1d;
        G<undefined2>(0x060aa8e6) = 0x1d;
        break;
    case 0x06011694:  // the ghost run (mode 6)
        f_060117dc();
        f_06012354(0x060b0530, 0x25e3a2c2);
        f_06011cf8();
        f_06011988();
        f_06011bd8();
        G<undefined2>(0x25f80020) = 0x1d;
        G<undefined2>(0x060aa8e6) = 0x1d;
        break;
    case 0x060116c0: {  // 2 Player Battle (mode 10): both halves
        f_06011818();
        f_060119c0();
        f_06011bf8();
        f_06011bd8();
        // 0x06011714 / 0x06011720: the 20 x 3 block from 0x002000BC and the 22 x 3 block from 0x00200078.
        const auto block20 = [](std::uint32_t dst) { f_060056c4(P<byte>(0x002000bc), P<int>(dst), 20, 3, 0x00600822); };
        const auto block22 = [](std::uint32_t dst) { f_060056c4(P<byte>(0x00200078), P<int>(dst), 22, 3, 0x00600822); };
        block20(0x25e2a630);
        block22(0x25e2b42c);
        block20(0x25e31430);
        block22(0x25e3062c);
        G<uint>(0x060b05cc) = 0x25e3a106u;
        G<uint>(0x060b0bcc) = 0x25e3a806u;
        G<uint>(0x060b05c8) = 0x25e3c0a0u;
        G<uint>(0x060b0bc8) = 0x25e3c7a0u;
        G<undefined2>(0x25f80020) = 0x1d;
        G<undefined2>(0x060aa8e6) = 0x1d;
        break;
    }
    default: unported(at);
    }
}

// 0x060117dc: unless 0x060AA810 == 2, a block of pattern names at 0x25E3C4A4 from the bytes at 0x00200048 (12 x 4,
// plus 0x4002), or numbered ones at 0x25E3C498 (20 x 3) when bit 0 of 0x0604000D is set; then 0x060AA87A = 0x100.
void f_060117dc() {
    if (G<std::int8_t>(0x060aa810) == 2) return;
    if ((G<byte>(0x0604000d) & 1) != 0) {
        f_0600571c(0, P<undefined2>(0x25e3c498), 20, 3, 0x4002);
    } else {
        f_060056f4(P<byte>(0x00200048), P<undefined2>(0x25e3c4a4), 12, 4, 0x4002);
    }
    G<undefined2>(0x060aa87a) = 0x100;
}

// 0x06011818: the two-player panels of 0x060117dc on both halves: numbered 20 x 3 blocks (0x4002) at 0x25E3D118,
// 0x25E3E818, 0x25E3F118 and 0x25E3F818 when bit 0 of 0x0604000D is set, else the 12 x 4 block from 0x00200048 at
// 0x25E3D124, 0x25E3E824, 0x25E3F124 and 0x25E3F824; then 0x060AA87A = 0.
void f_06011818() {
    if ((G<byte>(0x0604000d) & 1) != 0) {
        for (const std::uint32_t dst : {0x25e3d118u, 0x25e3e818u, 0x25e3f118u, 0x25e3f818u})
            f_0600571c(0, P<undefined2>(dst), 20, 3, 0x4002);
    } else {
        for (const std::uint32_t dst : {0x25e3d124u, 0x25e3e824u, 0x25e3f124u, 0x25e3f824u})
            f_060056f4(P<byte>(0x00200048), P<undefined2>(dst), 12, 4, 0x4002);
    }
    G<undefined2>(0x060aa87a) = 0;
}

// 0x0601187c: pattern name runs at 0x25E3A208 (6 from 0x32E8) and 0x25E3A088 (7 from 0x3300), a 7 x 2 block at
// 0x25E3A2C4 (from 0x32CC), then a run at 0x25E3A0C4 (6 from 0x32F4).
void f_0601187c() {
    f_060118a4(0x25e3a208, 6, 0x32e8);
    f_060118a4(0x25e3a088, 7, 0x3300);
    f_06005714(0, P<undefined2>(0x25e3a2c4), 7, 2, 0x32cc);
    f_060118a4(0x25e3a0c4, 6, 0x32f4);
}

// 0x060118a4: `count` (r6) 16-bit pattern names at `dst` (r5): `value` (r9), stepping by 2.
void f_060118a4(uint dst, int count, int value) {
    do {
        G<undefined2>(dst) = undefined2(value);
        value += 2;
        dst += 2;
    } while (--count != 0);
}

// 0x060118b4: the Time Attack panel: name runs at 0x25E3A208 (6 from 0x32E8) and 0x25E3A088 (7 from 0x3300), a
// numbered 7 x 2 block at 0x25E3A342 (0x32CC), an 8 x 2 block from 0x3004A0 at 0x25E28384 and 0x25E2C384, the
// gear and transmission cells (0x0601192c) and the record kind cells (0x060118fc) at 0x25E28984 and 0x25E2C984.
void f_060118b4() {
    f_060118a4(0x25e3a208, 6, 0x32e8);
    f_060118a4(0x25e3a088, 7, 0x3300);
    f_06005714(0, P<undefined2>(0x25e3a342), 7, 2, 0x32cc);
    f_06005704(0, P<int>(0x25e28384), 8, 2, 0x003004a0);
    f_06005704(0, P<int>(0x25e2c384), 8, 2, 0x003004a0);
    f_0601192c();
    f_060118fc(0x25e28984);
    f_060118fc(0x25e2c984);
}

// 0x060118fc: the record kind cells at `dst` (r5) by the byte 0x060B0570 (the player's +0x570): 0 a 10 x 2 numbered
// block from 0x300478; 64 the 10 x 2 bytes at 0x0029877C, else the 8 x 2 bytes at 0x00298790 (plus 0x30046A).
void f_060118fc(uint dst) {
    const std::int8_t kind = G<std::int8_t>(0x060b0570);
    if (kind == 0) {
        f_06005704(0, P<int>(dst), 10, 2, 0x00300478);
    } else if (kind == 64) {
        f_060056c4(P<byte>(0x0029877c), P<int>(dst), 10, 2, 0x0030046a);
    } else {
        f_060056c4(P<byte>(0x00298790), P<int>(dst), 8, 2, 0x0030046a);
    }
}

// 0x0601192c: the player's (r13 = 0x060B005C) cells: 0x06011960 at 0x25E28198 and 0x25E2C198, 0x06011946 at
// 0x25E28188 and 0x25E2C188.
void f_0601192c() {
    f_06011960(0x25e28198);
    f_06011960(0x25e2c198);
    f_06011946(0x25e28188);
    f_06011946(0x25e2c188);
}

// 0x06011946: a numbered 3 x 2 block at `dst` (r5) from 0x70052E, first 0, 12 or 24 by the byte 0x060B005C (0, 1,
// other).
void f_06011946(uint dst) {
    const std::int8_t v = G<std::int8_t>(0x060b005c);
    const int first = v == 0 ? 0 : (v == 1 ? 12 : 24);
    f_06005704(first, P<int>(dst), 3, 2, 0x0070052e);
}

// 0x06011960: a numbered 3 x 2 block at `dst` (r5) from 0x2004FE, first by the bytes 0x060B005F (24 when set) and
// 0x060B00F4 (+12 when set).
void f_06011960(uint dst) {
    const int first = (G<std::int8_t>(0x060b005f) != 0 ? 24 : 0) + (G<std::int8_t>(0x060b00f4) != 0 ? 12 : 0);
    f_06005704(first, P<int>(dst), 3, 2, 0x002004fe);
}

// 0x06011988: the ghost run's panel: a name run at 0x25E3A088 (6 from 0x32E8), a 7 x 1 block from 0x30046A at
// 0x25E28410, the cells of 0x0601192c, and an 8 x 2 block from 0x3004A0 at 0x25E28384 and 0x25E2C384.
void f_06011988() {
    f_060118a4(0x25e3a088, 6, 0x32e8);
    f_06005704(0, P<int>(0x25e28410), 7, 1, 0x0030046a);
    f_0601192c();
    f_06005704(0, P<int>(0x25e28384), 8, 2, 0x003004a0);
    f_06005704(0, P<int>(0x25e2c384), 8, 2, 0x003004a0);
}

// 0x060119c0: the two-player race panels on both halves (player 1 at the top, player 2 0x700 bytes on). Without
// the win count (0x060AA80E 0): the lap labels (0x06011c54 at 0x25E3A3CE / 0x25E3A450), a run of 3 from 0x3326 at
// 0x25E3A34A and runs of 6 from 0x32E8 at 0x25E3A088; with it: runs of 7 from 0x333C at 0x25E3A3C6, 4 x 2 blocks
// from 0x332C at 0x25E3A44A, the wins of 0x060AA827 (0x06012098 at 0x25E3A444 / 0x25E3A4C4) and runs of 7 from
// 0x3300 at 0x25E3A088. Then the 7 x 2 block from 0x06011D70 (0x2090) at 0x25E3A108, a 6 x 2 block from 0x330E at
// 0x25E3A546 and the best times +0x530 of both cars (0x06012354) at 0x25E3A644.
void f_060119c0() {
    if (G<std::int8_t>(0x060aa80e) == 0) {
        f_06011c54(0x25e3a3ce, 0x25e3a450);
        f_06011c54(0x25e3aace, 0x25e3ab50);
        f_060118a4(0x25e3a34a, 3, 0x3326);
        f_060118a4(0x25e3aa4a, 3, 0x3326);
        f_060118a4(0x25e3a088, 6, 0x32e8);
        f_060118a4(0x25e3a788, 6, 0x32e8);
    } else {
        f_060118a4(0x25e3a3c6, 7, 0x333c);
        f_060118a4(0x25e3aac6, 7, 0x333c);
        f_06005714(0, P<undefined2>(0x25e3a44a), 4, 2, 0x332c);
        f_06005714(0, P<undefined2>(0x25e3ab4a), 4, 2, 0x332c);
        const int wins = G<std::int8_t>(0x060aa827);
        f_06012098(wins, 0x25e3a444, 0x25e3a4c4);
        f_06012098(wins, 0x25e3ab44, 0x25e3abc4);
        f_060118a4(0x25e3a088, 7, 0x3300);
        f_060118a4(0x25e3a788, 7, 0x3300);
    }
    f_060056e4(P<byte>(0x06011d70), P<undefined2>(0x25e3a108), 7, 2, 0x2090);
    f_060056e4(P<byte>(0x06011d70), P<undefined2>(0x25e3a808), 7, 2, 0x2090);
    f_06005714(0, P<undefined2>(0x25e3a546), 6, 2, 0x330e);
    f_06005714(0, P<undefined2>(0x25e3ac46), 6, 2, 0x330e);
    f_06012354(0x060b0530, 0x25e3a644);
    f_06012354(0x060b0b30, 0x25e3ad44);
}

// 0x06011bd8: a 9 x 8 block of pattern names at 0x25E3A984 from the bytes at 0x00200000 (plus 0x3132), then a
// numbered 4 x 2 block at 0x25E3AC9E (plus 0x2080).
void f_06011bd8() {
    f_060056e4(P<byte>(0x00200000), P<undefined2>(0x25e3a984), 9, 8, 0x3132);
    f_06005714(0, P<undefined2>(0x25e3ac9e), 4, 2, 0x2080);
}

// 0x06011bf8: as 0x06011bd8 one row higher: the 9 x 8 block at 0x25E3A284 and the 4 x 2 block at 0x25E3A59E.
void f_06011bf8() {
    f_060056e4(P<byte>(0x00200000), P<undefined2>(0x25e3a284), 9, 8, 0x3132);
    f_06005714(0, P<undefined2>(0x25e3a59e), 4, 2, 0x2080);
}

// 0x06011c18: a column of three pattern names at 0x25E3A14C (0x207A.., rows 0x80 bytes apart), then at 0x25E3A1CE
// the bytes at 0x06011C50 (2 x 2; mode 0) or 0x06011C4C (1 x 2; other modes) plus 0x2090.
void f_06011c18() {
    std::uint32_t p = 0x25e3a14c;
    int value = 0x207a;
    G<undefined2>(p) = undefined2(value);
    value += 2;
    p += 0x80;
    G<undefined2>(p) = undefined2(value);
    value += 2;
    p += 0x80;
    G<undefined2>(p) = undefined2(value);
    if (G<short>(0x060aa860) == 0) {
        f_060056e4(P<byte>(0x06011c50), P<undefined2>(0x25e3a1ce), 2, 2, 0x2090);
    } else {
        f_060056e4(P<byte>(0x06011c4c), P<undefined2>(0x25e3a1ce), 1, 2, 0x2090);
    }
}

// 0x06011c54: a two-player lap label, with laps (0x060AA006 not 0): a column of three pattern names at `dst` (r5;
// 0x207A.., rows 0x80 bytes apart), then at `digits` (r11) the bytes at 0x06011C94 (5 laps) or 0x06011C90 (1 x 2,
// plus 0x2090).
void f_06011c54(uint dst, uint digits) {
    const short laps = G<short>(0x060aa006);
    if (laps == 0) return;
    G<undefined2>(dst) = 0x207a;
    G<undefined2>(dst + 0x80) = 0x207c;
    G<undefined2>(dst + 0x100) = 0x207e;
    f_060056e4(P<byte>(laps == 5 ? 0x06011c94u : 0x06011c90u), P<undefined2>(digits), 1, 2, 0x2090);
}

// 0x06011c98: three rows (0x80 bytes apart from 0x25E3A3C2): a label pattern name (0x3336, 0x3338, 0x333A), then
// the time digits from the records at 0x060B0524 (4 bytes each, 0x06012354).
void f_06011c98() {
    int value = 0x3336;
    std::uint32_t row = 0x25e3a3c2;
    std::uint32_t digits = 0x060b0524;
    for (int i = 0; i < 3; ++i) {
        G<undefined2>(row) = undefined2(value);
        value += 2;
        digits = f_06012354(digits, row + 2);
        row += 0x80;
    }
}

// 0x06011cbc: the player's records (0x060B0500) as times: the best +0x530 at 0x25E3A2C2, +0x524 at 0x25E3A442 and
// +0x570 at 0x25E3A5C2 (0x06012354).
void f_06011cbc() {
    f_06012354(0x060b0530, 0x25e3a2c2);
    f_06012354(0x060b0524, 0x25e3a442);
    f_06012354(0x060b0570, 0x25e3a5c2);
}

// 0x06011cdc: a new best lap of the race state `rec` (r3, car + 0x500): 0x06011cde with the flags 0x060AA301.
void f_06011cdc(uint rec) { f_06011cde(rec, 0x060aa301); }

// 0x06011cde (no Ghidra function): with the top byte of the best +0x530 of `rec` (r3) set, the byte `flags` (r12) = 2
// and bit 0 of the next byte set (0x060AA301 for player 1, 0x060AA304 for player 2).
void f_06011cde(uint rec, uint flags) {
    if (G<std::int8_t>(rec + 48) == 0) return;
    G<byte>(flags) = 2;
    G<byte>(flags + 1) = byte(G<byte>(flags + 1) | 1);
}

// 0x06011cf8: the bytes at 0x06011D70 (7 x 2, plus 0x2090) at 0x25E3A108, and once per lap (0x060AA006) from
// 0x25E3A288 down (0x100 bytes apart); then per lap a numbered 2 x 2 block from 0x330E (numbers running on) at
// 0x25E3A284 down.
void f_06011cf8() {
    f_060056e4(P<byte>(0x06011d70), P<undefined2>(0x25e3a108), 7, 2, 0x2090);
    std::uint32_t count = std::uint32_t(std::int32_t(G<short>(0x060aa006)));
    std::uint32_t dst = 0x25e3a288;
    do {
        f_060056e4(P<byte>(0x06011d70), P<undefined2>(dst), 7, 2, 0x2090);
        dst += 2 * 0x80;  // 0x06005740 leaves r5 rows x stride on
    } while (--count != 0);
    count = std::uint32_t(std::int32_t(G<short>(0x060aa006)));
    std::uint32_t number = 0x330e;
    std::uint32_t row = 0x25e3a284;
    do {
        for (int r = 0; r < 2; ++r) {
            std::uint32_t p = row;
            for (int c = 0; c < 2; ++c) {
                G<undefined2>(p) = undefined2(number);
                number += 2;
                p += 2;
            }
            row += 0x80;
        }
    } while (--count != 0);
}

// 0x06011d4c: the lap time rows again for a restarted ghost run: laps (0x060AA006) - 1 blocks of 7 x 2 from the
// bytes at 0x06011D70 (0x060056e4, base 0x2090) from 0x25E3A388 down (0x100 bytes apart).
void f_06011d4c() {
    std::uint32_t count = std::uint32_t(std::int32_t(G<short>(0x060aa006))) - 1;
    std::uint32_t dst = 0x25e3a388;
    do {
        f_060056e4(P<byte>(0x06011d70), P<undefined2>(dst), 7, 2, 0x2090);
        dst += 2 * 0x80;  // 0x06005740 leaves r5 rows x stride on
    } while (--count != 0);
}

// 0x06011de8: 0x06011cf8; with 0x060AA810 == 2 also the time digits (0x06012304) and the lap times (0x0601220a, at
// the screen pointer pairs from 0x00298570) of the record at 0x060B0580 (mode 4: digits +12, laps +16..) or at
// 0x060AFE00 (digits +20, laps +24 + 5 x course 0x060AA882..). Leaves r14 = that record.
void f_06011de8() {
    f_06011cf8();
    if (G<std::int8_t>(0x060aa810) != 2) return;
    std::uint32_t laps;
    if (G<short>(0x060aa860) == 4) {
        constexpr std::uint32_t record = 0x060b0580;
        f_06012304(record + 12);
        laps = record + 16;
    } else {
        constexpr std::uint32_t record = 0x060afe00;
        f_06012304(record + 20);
        laps = 24 + std::uint32_t(std::int32_t(G<short>(0x060aa882))) * 5 + record;
    }
    std::uint32_t count = std::uint32_t(std::int32_t(G<short>(0x060aa006)));
    std::uint32_t screen = 0x00298570;
    do {
        const std::uint32_t a = G<uint>(screen), b = G<uint>(screen + 4);
        screen += 8;
        f_0601220a(G<std::int8_t>(laps + 1), laps, 0x2090, 0xf0, a, b);
        laps += 4;
    } while (--count != 0);
}

// 0x06011e60: unless 0x060AA810 == 2, pattern names at 0x25E28C18 from the bytes at 0x00200180 (31 x 4, plus
// 0x600938) and a numbered 18 x 3 block at 0x25E2A234 (plus 0x10031A); then 0x25E30C0C from 0x002001FC (37 x 4,
// doubled, plus 0x600822) and 0x25E2CC14 from 0x002000F8 (34 x 4, plus 0x600A1E); longword names, rows 0x100 bytes.
void f_06011e60() {
    if (G<std::int8_t>(0x060aa810) != 2) {
        f_060056bc(P<byte>(0x00200180), P<int>(0x25e28c18), 31, 4, 0x00600938);
        f_06005704(0, P<int>(0x25e2a234), 18, 3, 0x0010031a);
    }
    f_060056c4(P<byte>(0x002001fc), P<int>(0x25e30c0c), 37, 4, 0x00600822);
    f_060056bc(P<byte>(0x002000f8), P<int>(0x25e2cc14), 34, 4, 0x00600a1e);
}

// 0x06011ea4: the game-over picture: GMGOVER.DAT (file name at 0x06011EC0, 0x0600f354), then 0x25E30C0C from
// 0x002001FC (37 x 4, plus 0x600822) as in 0x06011e60.
void f_06011ea4() {
    f_0600f354(P<char>(0x06011ec0));
    f_060056c4(P<byte>(0x002001fc), P<int>(0x25e30c0c), 37, 4, 0x00600822);
}

// The race screen's digits: 0x060A1000 holds the BCD value of each number (16-bit), 0x06011F90 the cell offset of
// each digit (bytes).
namespace {
constexpr std::uint32_t kBcd = 0x060a1000, kDigitCells = 0x06011f90;
std::int32_t bcd(std::int32_t n) { return G<short>(kBcd + std::uint32_t(n * 2)); }
std::int32_t digit_cell(std::uint32_t d) { return G<std::int8_t>(kDigitCells + d); }
}  // namespace

// 0x06011ecc: the car `car` (GBR): while +197 is not 0, 0x060AA87A = 0x100; else every 32 frames (0x060AA168 & 31
// == 31) it toggles between 0x100 and 0, the sound byte 0x060AAA45 = 30 when it goes to 0.
void f_06011ecc(uint car) {
    constexpr std::uint32_t kBlink = 0x060aa87a;
    if (G<char>(car + 197) != 0) {
        G<short>(kBlink) = 0x100;
        return;
    }
    if ((G<uint>(0x060aa168) & 0x1f) != 0x1f) return;
    if (G<short>(kBlink) == 0) {
        G<short>(kBlink) = 0x100;
    } else {
        G<byte>(0x060aaa45) = 30;
        G<short>(kBlink) = 0;
    }
}

// 0x06011ef8: the 3 x 3 cells at 0x25E3AC10 (rows 0x80 apart): 0x30D8 plus 18 x the word +176 of the car `car`
// (GBR), stepping by 2.
void f_06011ef8(uint car) { f_06011efa(car, 0x25e3ac10); }

// 0x06011efa: as 0x06011ef8 at `dst` (r2).
void f_06011efa(uint car, uint dst) {
    std::int32_t v = std::int32_t(G<short>(car + 176)) * 18 + 0x30d8;
    std::uint32_t row = dst;
    for (int r = 0; r < 3; ++r, row += 0x80) {
        for (std::uint32_t c = 0; c < 6; c += 2, v += 2) G<undefined2>(row + c) = undefined2(v);
    }
}

// 0x06011f2c: the two-digit number of the byte +182 of the car `car` (GBR) (its BCD value) in the 2 x 3 cell
// columns at 0x25E3A144 / 0x25E3A1C4 / 0x25E3A244 (base 0x2002): under 0x10 the first column is cleared, and the
// value 1 is drawn as the cell 0x20CC.
void f_06011f2c(uint car) {
    const std::uint32_t top = 0x25e3a144, middle = 0x25e3a1c4, bottom = 0x25e3a244;
    const std::int32_t v = bcd(G<std::int8_t>(car + 182));
    std::int32_t base = 0x2002, cell;
    if (v >= 16) {
        f_06011f76(12, top, base, middle, bottom);
        cell = digit_cell(std::uint32_t(v) & 0xf);
    } else {
        for (std::uint32_t a : {top, middle, bottom}) {
            G<undefined2>(a) = 0;
            G<undefined2>(a + 2) = 0;
        }
        if (v == 1) {
            base = 0x20cc;
            cell = 0;
        } else {
            cell = digit_cell(std::uint32_t(v) & 0xf);
        }
    }
    f_06011f76(cell, top + 4, base, middle + 4, bottom + 4);
}

// 0x06011f76: a digit `cell` (r0) plus `base` (r4) as six cells, two each at `top` (r3), `middle` (r5) and
// `bottom` (r7), stepping by 2.
void f_06011f76(int cell, uint top, int base, uint middle, uint bottom) {
    std::int32_t v = cell + base;
    for (std::uint32_t a : {top, middle, bottom}) {
        G<undefined2>(a) = undefined2(v);
        G<undefined2>(a + 2) = undefined2(v + 2);
        v += 4;
    }
}

// 0x06011f9c: the two-player lap number (+200 + 1, as BCD) in the 2 x 3 cell columns at `top` / `middle` / `bottom`
// (r3 / r5 / r7; base 0x2002): under 0x10 the first column is cleared, else the cell 12; then the low digit.
void f_06011f9c(uint car, uint top, uint middle, uint bottom) {
    constexpr std::int32_t base = 0x2002;
    const std::int32_t v = bcd(G<short>(car + 200) + 1);
    if (v >= 16) {
        f_06011f76(12, top, base, middle, bottom);
    } else {
        for (std::uint32_t a : {top, middle, bottom}) {
            G<undefined2>(a) = 0;
            G<undefined2>(a + 2) = 0;
        }
    }
    f_06011f76(digit_cell(std::uint32_t(v) & 0xf), top + 4, base, middle + 4, bottom + 4);
}

}  // namespace stratos::game
