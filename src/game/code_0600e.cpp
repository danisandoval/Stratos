// Ported functions at 0x0600E000-0x0600EFFF: the mode handlers of the logo, title and menus, the attract replay
// data load, the photo run after a Practice race won, file-system set-up and the plain file load.
#include "game/attract_drive.h"
#include "game/fixed.h"
#include "game/functions.h"
#include "game/hw.h"
#include "game/rate.h"

namespace stratos::game {

namespace {
constexpr std::uint32_t kMode = 0x060aa807;      // the dispatcher's mode byte (0x0600d710)
constexpr std::uint32_t kFlags = 0x060aa803;     // bit 5: a colour offset fade is running (0x060225dc)
constexpr std::uint32_t kModeTimer = 0x060b2800; // frames in the current mode
constexpr std::uint32_t kEffect = 0x060aaac4;    // screen effect run by 0x06013c64

bool fading() { return (G<byte>(kFlags) & 0x20) != 0; }

// The loader keeps a status line at 0x0603D9AC: two progress characters (+1, +2), the file name (+4), and the
// current transfer (+0x1C size, +0x20 destination, +0x24 length). The progress characters come in pairs from the
// table at 0x0603D9DB.
constexpr std::uint32_t kLoaderStatus = 0x0603d9ac;
void loader_mark(std::uint32_t pair) {
    G<char>(kLoaderStatus + 1) = G<char>(0x0603d9db + pair);
    G<char>(kLoaderStatus + 2) = G<char>(0x0603d9db + pair + 1);
}
}  // namespace

// 0x0600e088: load the attract replay data of the course (0x060AA87E): from the disc, the packed file named in the
// table at 0x0600E0B4; on a development set-up (bit 4 of 0x060AA803 clear) copied from the cartridge area
// (0x02F00000 / 0x02F30000 + course * 0x60000 to 0x00248000 / 0x002CF800, and 0x02F2F000 to 0x00277000).
// At tick 60 (D0007) the course's collision is loaded first, for the cars' physics (attract_drive.h).
void f_0600e088() {
    const int course = G<short>(0x060aa87e);
    if ((G<byte>(kFlags) & 0x10) != 0) {
        if (attract::sixty()) attract::load_collision();
        f_0600f354(G<Ptr<char>>(0x0600e0b4 + std::uint32_t(course) * 4));
        return;
    }
    const std::uint32_t offset = std::uint32_t(course) * 0x60000;
    f_0600dbf4(P<undefined4>(0x02f00000 + offset), P<undefined4>(0x00248000), 0xc000);
    f_0600dbf4(P<undefined4>(0x02f30000 + offset), P<undefined4>(0x002cf800), 0xc000);
    f_0600dbf4(P<undefined4>(0x02f2f000), P<undefined4>(0x00277000), 0x400);
}

// 0x0600e368: mode 0x0C: screen effect 6, go to mode 0x0E, clear the scene's sprites (0x0602e5f0), sound set for
// scene 3 (0x4C), fade the colour offset from 255 to 0 by -3, then run the effect (r4 is still 1 from the fade).
void f_0600e368() {
    G<undefined4>(kModeTimer) = 0;
    G<undefined1>(kEffect) = 6;
    G<undefined1>(kMode) = 0x0e;
    f_0602e5f0();
    f_060173ac(3, 0x4c);
    f_0602253c(0xff, 0, -3);
    f_06013c64(1);
}

// 0x0600e3b8: mode 0x0E, the title screen. Without the button (0x0600e4dc) count frames and after 240 go on to
// mode 0x10 with fade 3. With it: while a fade runs, restart it from 0 to 255 by 51 and the count; else sound
// request 0x4B, flush the sound queue, PCMDATA when pending, go to mode 0x1E (the race), fade 3 after 30 frames.
void f_0600e3b8() {
    if (!f_0600e4dc()) {
        const int t = G<int>(kModeTimer) + 1;
        G<int>(kModeTimer) = t;
        if (t >= 0xf0) {
            G<undefined1>(kMode) = 0x10;
            f_0600585c(3);
        }
        return;
    }
    G<undefined2>(0x060aa994) = 0;
    if (fading()) {
        f_0602253c(0, 0xff, 51);
        G<byte>(kFlags) = byte(G<byte>(kFlags) & 0xdf);
        G<undefined4>(kModeTimer) = 0;
        return;
    }
    f_06016fbc(0x4b);
    f_06017580();
    f_06004c90();
    G<undefined1>(kMode) = 0x1e;
    if (G<int>(kModeTimer) > 30) f_0600585c(3);
}

// 0x0600e47c: mode 0x1E, Start pressed on the title: count frames; at 60 fade 3; after that, once no fade runs, end
// the dispatcher (bit 1 of 0x060AA803) with the next scene 0x0602F64E, clear 0x060AA82B and clear VDP2 VRAM
// 0x25E28000-0x25E37FFF (0x06005474(0)).
void f_0600e47c() {
    const int t = G<int>(kModeTimer) + 1;
    G<int>(kModeTimer) = t;
    if (t <= 60) {
        if (t == 60) f_0600585c(3);
        return;
    }
    if (fading()) return;
    G<byte>(kFlags) = byte(G<byte>(kFlags) | 2);
    G<undefined4>(0x060a001c) = 0x0602f64eu;  // next scene
    G<undefined1>(0x060aa82b) = 0;
    f_06005474(0);
}

// 0x0600e4dc: the title's button test: when 0x060AA9A9 is set, record pad 1's presses (0x060AA994) with 0x060085ec
// and report whether bit 11 (Start) is among them. The SH-2 code reports it in T (clear when pressed).
bool f_0600e4dc() {
    if (G<char>(0x060aa9a9) == 0) return false;
    const ushort pressed = G<ushort>(0x060aa994);
    f_060085ec(pressed);
    return (pressed & 0x0800) != 0;
}

// 0x0600e504: mode 0x10: when the fade is over, go to mode 0x12.
void f_0600e504() {
    if (!fading()) G<undefined1>(kMode) = 0x12;
}

// 0x0600e520: mode 0x12: screen effect 8, go to mode 0x14, fade 0, stop the CD audio (0x0600f7be), run the effect
// (its argument, whatever r4 holds, is only used by effect 0).
void f_0600e520() {
    G<undefined4>(kModeTimer) = 0;
    G<undefined1>(kEffect) = 8;
    G<undefined1>(kMode) = 0x14;
    f_0600585c(0);
    f_0600f7be();
    f_06013c64(0);
}

// 0x0600e560: mode 0x14: when the fade is over, both vblank states 2, the soft-reset scene set-up (0x0600d3b4), go
// to mode 0x16 and fade from 0 to -255 by -48.
void f_0600e560() {
    if (fading()) return;
    G<undefined2>(0x060aa800) = 0x202;
    f_0600d3b4();
    G<undefined1>(kMode) = 0x16;
    f_0602253c(0, short(-255), -48);
}

// 0x0600e5a4: mode 0x16: when the fade is over, go to mode 0x18 (the logo).
void f_0600e5a4() {
    if (!fading()) G<undefined1>(kMode) = 0x18;
}

// 0x0600e5c0: mode 0x18, the first after the boot: clear 0x060B2800, start screen effect 10, go to mode 0x1A, fade
// the colour offset in from -255 to 0 in steps of 48, then run the effect (0x06013c64; r4 is still 1 from the fade).
void f_0600e5c0() {
    G<undefined4>(kModeTimer) = 0;
    G<undefined1>(kEffect) = 10;
    G<undefined1>(kMode) = 0x1a;
    f_0602253c(short(-255), 0, 48);
    f_06013c64(1);
}

// 0x0600e5fc: mode 0x1A, the Sega Sports logo: when the fade-in is over, both vblank states 2, set up the attract
// race (0x0600d2b2), go to mode 0x1C, fade 3 and seek the CD to track 13.
void f_0600e5fc() {
    if (fading()) return;
    G<undefined2>(0x060aa800) = 0x202;
    f_0600d2b2();
    G<undefined1>(kMode) = 0x1c;
    f_0600585c(3);
    f_0600f804(13);
}

// 0x0600e644: mode 0x1C: wait while the CD reports status 4 (seeking) or the fade runs; then no screen effect, mode
// 0 (the attract race), play track 13, wait one frame and fade 0.
void f_0600e644() {
    if (f_0600f866() == 4) return;
    if (fading()) return;
    G<undefined1>(kEffect) = 0;
    G<undefined1>(kMode) = 0;
    f_0600f756(13, 0);
    f_060051fc();
    f_0600585c(0);
}

// The photo run: after a Practice race won (0x0602ff84: mode 2, place 0x060B00B6 = 1), the course seen from a camera
// path read from PHOTOTBL.DAT (at 0x00248000; 0x02F5F000 without bit 4 of 0x060AA803). The table: per course (byte
// offset 0x060AA882 * 2) the offsets of its step list and of its 5 segments (4 bytes each: the frame the segment
// ends at, the index of its step); a step (4 bytes): kind (0 a fixed point, 2 a move from point p1 to point p2),
// p1, p2; the points (offset at +0x20; 16 bytes each): X, Y, Z (16.16) and two angle words.
namespace {
constexpr std::uint32_t kScene = 0x060a001c;
constexpr std::uint32_t kPadsHeld = 0x060aa990;   // pad 1 held; +4 its presses
constexpr std::uint32_t kPath = 0x060b2800;       // +0 frames, +4 segment, +6 frames, +8 segment, +12 step,
                                                  // +16 / +20 points p1 / p2, +24 the move 0..1.0, +28..+36 position,
                                                  // +40 / +44 angles
constexpr std::uint32_t kMasterMatrix = 0x060d1000;

std::uint32_t photo_table() { return (G<byte>(kFlags) & 0x10) != 0 ? 0x00248000u : 0x02f5f000u; }

void clear_presses() { G<ushort>(kPadsHeld + 4) = 0; }
}  // namespace

// 0x0600e6a4: set up the photo run (scene; its loop is 0x0600e8f4): display off, sound 0x06016f24(0), 0x06017580,
// 0x06005310, 0x0600460c; PHOTOTBL.DAT (file list 0x0600E770) with bit 4 of 0x060AA803; the staff data (0x0601f32a)
// and 0x0601f3f0(0x5BE); the course (0x0600e7b8), the race counters and hooks (0x0600e8a0), the screen (0x0600ec38),
// the path (0x0600ecf0), 0x060059b0; mode 0, bit 6 of 0x060AA803 cleared, VDP1 PTMR 2, main loop states 2 / 2; the
// fade (0x0600e7a8), the master's projection (0x06018418) and the slave's (job 0x0600e78c), the light at (-0x400,
// -0x400, 0), NBG3 and RBG0 on, the course's sky (0x0601bc94), sound set 0x060173ac(4, 0x50). (The SH-2 code first
// masks interrupts: SR = 0xF0.)
void f_0600e6a4() {
    f_06005560();
    f_06016f24(0);
    f_06017580();
    f_06005310();
    f_0600460c();
    if ((G<byte>(kFlags) & 0x10) != 0) f_0600f550(0x0600e770);
    f_0601f32a();
    f_0601f3f0(0x5be);
    f_0600e7b8();
    f_0600e8a0();
    f_0600ec38();
    f_0600ecf0();
    f_060059b0();
    G<byte>(kMode) = byte(0);
    G<byte>(kFlags) = byte(G<byte>(kFlags) & 0xbf);
    G<undefined2>(0x25d00004) = 2;  // VDP1 PTMR: draw at each frame change
    G<uint>(kScene) = 0x0600e8f4u;  // next scene
    G<byte>(0x060aa806) = byte(G<byte>(0x060aa806) & 0xfe);
    G<undefined1>(0x060a0001) = 2;  // main loop: vblank-out state 2, wait with vblank-in state 2
    G<undefined1>(0x060a0013) = 2;
    f_0600e7a8();
    f_06018418();
    f_0601a750(-0x400, -0x400, 0);
    f_06017b90(0x0600e78c);
    G<undefined2>(0x25f80020) = 0x18;  // BGON
    G<undefined2>(0x060aa8e6) = 0x18;
    f_0601bc94(G<short>(0x060aa87e));
    f_060173ac(4, 0x50);
    f_0600553c();
}

// 0x0600e78c (slave job): CCR = 0x11, the slave's projection (0x06018408) and its light at (-0x400, -0x400, 0).
void f_0600e78c() {
    hw::AsSlave slave;
    G<undefined1>(0xfffffe92) = 0x11;
    f_06018408();
    f_0601a750(-0x400, -0x400, 0);
}

// 0x0600e7a8: run the camera hook (0x06005e20), then fade 0 (0x0600585c).
void f_0600e7a8() {
    f_06005e20();
    f_0600585c(0);
}

// 0x0600e7b8: the photo run's course: 0x060AA808 = 0x060AA80C = 1, 0x060AA8E0 = 0, the course data pointers
// 0x060AAA5C = 0x002CF800 and 0x060AAA60 = 0x002DF000, the course words 0x060AA880 / 82 / 84 = 2 / 4 / 8 times the
// course 0x060AA87E; the course (0x060047c4) and its graphics (0x0601ab6c).
void f_0600e7b8() {
    G<byte>(0x060aa808) = byte(1);
    G<byte>(0x060aa80c) = byte(1);
    G<undefined2>(0x060aa8e0) = 0;
    G<uint>(0x060aaa5c) = 0x002cf800u;
    G<uint>(0x060aaa60) = 0x002df000u;
    const short course = G<short>(0x060aa87e);
    G<short>(0x060aa880) = short(course * 2);
    G<short>(0x060aa882) = short(course * 4);
    G<short>(0x060aa884) = short(course * 8);
    f_060047c4();
    f_0601ab6c();
}

// 0x0600e8a0: the race counters 0x060AA168, 0x060AA004, 0x060AA178, 0x060AA180, 0x060AA301, 0x060AA302 cleared;
// 0x06005ec4; the camera hook 0x0600ebc8 in slot 0x060AA9B0 and the hook 0x06006bd4 in slot 0x060AA9F0, its byte
// +0x500 cleared; the race state byte +245 of GBR cleared (GBR is the player car 0x060B0000 here: assumed, as left
// by the race; the SH-2 code does not set it).
void f_0600e8a0() {
    G<uint>(0x060aa168) = 0u;
    G<undefined2>(0x060aa004) = 0;
    G<uint>(0x060aa178) = 0u;
    G<uint>(0x060aa180) = 0u;
    G<byte>(0x060aa301) = byte(0);
    G<byte>(0x060aa302) = byte(0);
    f_06005ec4();
    f_06005e44(P<code>(0x0600ebc8), 0x060aa9b0);
    f_06005e74(P<code>(0x06006bd4), 0x060aa9f0);
    G<byte>(0x060aa9f0 + 0x500) = byte(0);
    G<byte>(0x060b0000 + 245) = byte(0);
}

// 0x0600e8f4: the photo run's loop (scene): state 0x2404, the frame by the mode byte 0x060AA807 (16-bit offsets at
// 0x0600E950 from 0x0600E90C: 0 the path, 2 pause, 4 pause menu, 6 resume, 8 the end, 10 wait for the fade),
// 0x06017580, the fade step (0x060225dc), 0x0601f404 and the frame wait with state 38, until bit 1 of 0x060AA803.
// Then 0x06017080, bit 1 cleared, bit 0 of 0x060AA80D set and the next scene 0x0602ffd0 (the race result).
// (The SH-2 code first enables interrupts: SR = 0.)
// At tick 60 (D0007) the loop takes one field a step, as the race's (code_06011.cpp): in mode 0 the frame counters
// and the path's frame count (0x0600ee00) on the even sub-step, the move along the path (0x0600ed08) in half steps,
// the frame's work every step; 0x0601f404 (its count in 30 Hz frames) on the even sub-step; one wait, in which
// vblank-in state 0x24 also does state 0x26's work.
void f_0600e8f4() {
    rate::enter_scene(true);
    const bool one_field = rate::one_field();
    do {
        G<undefined2>(0x060aa800) = 0x2404;
        const std::uint32_t at = 0x0600e90c + std::uint32_t(std::int32_t(G<short>(0x0600e950 + std::uint32_t(G<std::int8_t>(kMode)))));
        switch (at) {
        case 0x0600e974: f_0600e974(); break;
        case 0x0600e9c8: f_0600e9c8(); break;
        case 0x0600e9e0: f_0600e9e0(); break;
        case 0x0600ea08: f_0600ea08(); break;
        case 0x0600ea20: f_0600ea20(); break;
        case 0x0600ea40: f_0600ea40(); break;
        default: unported(at);
        }
        f_06017580();
        f_060225dc();
        if (rate::full()) f_0601f404();
        if (one_field) {
            rate::end_step();
            while (G<std::uint8_t>(0x060aa800) != 0) wait_field();
        } else {
            f_0600521c(0x26);
        }
    } while ((G<byte>(kFlags) & 2) == 0);
    rate::leave_scene();
    f_06017080();
    G<byte>(kFlags) = byte(G<byte>(kFlags) & 0xfd);
    G<byte>(0x060aa80d) = byte(G<byte>(0x060aa80d) | 1);
    G<uint>(kScene) = 0x0602ffd0u;  // next scene
}

// 0x0600e974: the photo run's frame (mode 0): CCR = 0x11, the frame counters 0x060AA168 / 0x060AA004, the path
// (0x0600ee00), the frame's work (0x0600eaf8), 0x0601d756, the VDP1 list (0x0601b284); unless a fade runs (bit 5 of
// 0x060AA803), pad 1's presses to 0x060AA00A (0x060085ec) and Start (0x0800) ends the run (mode 8). The presses are
// then cleared.
void f_0600e974() {
    G<undefined1>(0xfffffe92) = 0x11;
    if (rate::full()) {
        G<uint>(0x060aa168) = G<uint>(0x060aa168) + 1;
        G<ushort>(0x060aa004) = ushort(G<ushort>(0x060aa004) + 1);
        f_0600ee00();
    }
    f_0600eaf8();
    f_0601d756();
    f_0601b284();
    if ((G<byte>(kFlags) & 0x20) == 0) {
        const ushort pressed = G<ushort>(kPadsHeld + 4);
        f_060085ec(pressed);
        if (pressed & 0x0800) G<byte>(kMode) = byte(8);
    }
    clear_presses();
}

// 0x0600e9c8: pause (mode 2): stop the sound (0x06017474), the pause screen (0x06013ba4), mode 4. (No mode sets 2
// in this scene.)
void f_0600e9c8() {
    f_06017474();
    f_06013ba4();
    G<byte>(kMode) = byte(4);
}

// 0x0600e9e0: the pause (mode 4): a press of bit 5 (0x20) resumes (mode 6); the presses are cleared; holding all of
// 0x0700 (A, B, C) ends the run (mode 8).
void f_0600e9e0() {
    if (G<ushort>(kPadsHeld + 4) & 0x20) G<byte>(kMode) = byte(6);
    clear_presses();
    if ((G<ushort>(kPadsHeld) & 0x0700) == 0x0700) G<byte>(kMode) = byte(8);
}

// 0x0600ea08: resume (mode 6): restart the sound (0x060174ec), clear the pause panel (0x06013bc0), mode 0.
void f_0600ea08() {
    f_060174ec();
    f_06013bc0();
    G<byte>(kMode) = byte(0);
}

// 0x0600ea20: the end (mode 8): sound 0x06016f3c(0, 0, 64), the presses cleared, mode 10, fade 1 (0x0600585c).
void f_0600ea20() {
    f_06016f3c(0, 0, 64);
    clear_presses();
    G<byte>(kMode) = byte(10);
    f_0600585c(1);
}

// 0x0600ea40: wait for the fade (mode 10): the presses cleared; once bit 5 of 0x060AA803 is clear, set bit 1 (the
// loop ends).
void f_0600ea40() {
    clear_presses();
    if ((G<byte>(kFlags) & 0x20) == 0) G<byte>(kFlags) = byte(G<byte>(kFlags) | 2);
}

// 0x0600eaf8: the photo run's frame work: the slave's job 0x06005f18 with the master's 0x06005ef8, the camera hook
// (0x06005e20), the slave's frame (job 0x0601864a) and the master's (0x06018634), CCR = 0x11, the slave's job
// 0x06005f70 with the master's 0x06005f50, CCR = 0x11, 0x060067a4, the object list 0x060AA140 (count 0x060AA002;
// 0x0601bcb8), 0x0601d410, the models 0x060AA104 (count 0x060AA000) with the master's view matrix (0x060187c0), the
// hook in slot 0x060AA9F0 (0x06005e54), and the slave's wait (0x06017bac) to 0x060D0040.
void f_0600eaf8() {
    f_06017b90(0x06005f18);
    f_06005ef8();
    f_06005e20();
    f_06017b90(0x0601864a);
    f_06018634();
    G<undefined1>(0xfffffe92) = 0x11;
    f_06017b90(0x06005f70);
    f_06005f50();
    G<undefined1>(0xfffffe92) = 0x11;
    f_060067a4();
    f_0601bcb8(P<byte>(0x060aa140), G<short>(0x060aa002));
    f_0601d410();
    const std::int32_t models = G<short>(0x060aa000);
    if (models != 0) f_060187c0(P<int>(kMasterMatrix), 0x060aa104, models);
    f_06005e54();
    G<undefined2>(0x060d0040) = undefined2(f_06017bac());
}

// 0x0600ebc8 (hook, slot r14 = 0x060AA9B0): the camera: the master's view matrix 0x060D1000 from the identity, set
// from the path (0x0600ed08), the ground under the camera (0x0600ebe4), copied to the slave's (0x060D1800).
void f_0600ebc8(undefined4, uint slot) {
    const Ptr<int> m = P<int>(kMasterMatrix);
    f_06017d24(m);
    f_0600ed08(m, slot);
    f_0600ebe4(slot);
    f_06017d88(m, P<int>(0x060d1800));
}

// 0x0600ebe4: the ground under the camera (slot r14): its X and Z (+8, +16) to the probe block 0x060B2600 (+24,
// +32), then with GBR = the block 0x06007eac, 0x06007d68 and 0x060081b8.
void f_0600ebe4(uint slot) {
    constexpr std::uint32_t kProbe = 0x060b2600;
    G<int>(kProbe + 24) = G<int>(slot + 8).get();
    G<int>(kProbe + 32) = G<int>(slot + 16).get();
    f_06007eac(kProbe);
    f_06007d68(kProbe);
    f_060081b8(kProbe);
}

// 0x0600ec38: the photo run's screen: VDP2 0x25E34000..0x25E38000 cleared (0x1000 longwords), 0x25E3A000.. cleared
// (0x06005480), 0x06004b74, 0x06004bc0, the scroll parameters (0x060046c0), 0x06015b80, the parameter buffer
// 0x060B8000 copied by SCU DMA level 0 to colour RAM (as 0x060043c0), the VDP1 list ended (0x060C0000 and 0x25C00000
// = 0x8000), then 0x060054b0.
void f_0600ec38() {
    f_060056a0(0, 0x1000, 0x25e38000);
    f_06005480(0);
    f_06004b74();
    f_06004bc0();
    f_060046c0();
    f_06015b80();
    G<undefined4>(0x25fe0020) = 0x060b8000;
    G<undefined4>(0x25fe0024) = 0x25f00000;
    G<undefined4>(0x25fe0028) = 0;
    G<undefined4>(0x25fe002c) = 0x101;
    G<undefined4>(0x25fe0034) = 7;
    G<undefined4>(0x25fe0030) = 0x100;
    G<undefined4>(0x25fe0030) = 0x101;
    while ((G<undefined4>(0x25fe007c).get() >> 8) & 1) {
    }
    G<undefined2>(0x060c0000) = 0x8000;
    G<undefined2>(0x25c00000) = 0x8000;
    f_060054b0();
}

// 0x0600ecf0: start the path: frames and segment cleared, the camera slot pointer 0x060AA9AC = the path block, the
// segment and step pointers (0x0600ee30).
void f_0600ecf0() {
    G<uint>(kPath) = 0u;
    G<undefined2>(kPath + 4) = 0;
    G<undefined2>(kPath + 6) = 0;
    G<uint>(0x060aa9ac) = kPath;
    f_0600ee30();
}

// 0x0600ed08: the camera from the path's step (`m` the matrix r4, slot r14), by its kind (16-bit offsets at
// 0x0600ED26 from there): 0 the point p1 as it is (p2 = -1); 2 the move from p1 to p2, its fraction +24 stepped by
// 0x83 up to 1.0, each of X, Y, Z and the two angle words p1 + (p2 - p1) * fraction. Then the matrix turned by
// minus the first angle (0x06017f76) and minus the second (0x06017fc2; also to the slot's word +22), the position to
// the slot's +8 and +16 (X, Z) and the matrix moved by minus it (0x06017dbc).
void f_0600ed08(Ptr<int> m, uint slot) {
    const std::uint32_t table = photo_table();
    const std::uint32_t points = table + G<uint>(table + 0x20);
    const std::uint32_t step = G<uint>(kPath + 12);
    const std::int32_t kind = G<std::int8_t>(step);
    const std::uint32_t at = 0x0600ed26 + std::uint32_t(std::int32_t(G<short>(0x0600ed26 + std::uint32_t(kind))));
    switch (at) {
    case 0x0600eda8: {
        const std::uint32_t p = points + std::uint32_t(G<std::int8_t>(step + 1) << 4);
        G<uint>(kPath + 16) = p;
        G<int>(kPath + 20) = -1;
        for (std::uint32_t i = 0; i < 3; ++i) G<int>(kPath + 28 + i * 4) = G<int>(p + i * 4).get();
        for (std::uint32_t i = 0; i < 2; ++i) G<int>(kPath + 40 + i * 4) = G<short>(p + 12 + i * 2).get();
        break;
    }
    case 0x0600ed2a: {
        const std::uint32_t p1 = points + std::uint32_t(G<std::int8_t>(step + 1) << 4);
        const std::uint32_t p2 = points + std::uint32_t(G<std::int8_t>(step + 2) << 4);
        G<uint>(kPath + 16) = p1;
        G<uint>(kPath + 20) = p2;
        std::int32_t t = G<int>(kPath + 24) + rate::half(0x83);  // (half steps at tick 60; D0007)
        if (!(0x10000 >= t)) t = 0x10000;
        G<int>(kPath + 24) = t;
        for (std::uint32_t i = 0; i < 3; ++i) {
            const std::int32_t a = G<int>(p1 + i * 4), b = G<int>(p2 + i * 4);
            G<int>(kPath + 28 + i * 4) = a + sh2::fixmul(b - a, t);
        }
        for (std::uint32_t i = 0; i < 2; ++i) {
            const std::int32_t a = G<short>(p1 + 12 + i * 2), b = G<short>(p2 + 12 + i * 2);
            G<int>(kPath + 40 + i * 4) = a + sh2::fixmul(b - a, t);
        }
        break;
    }
    default: unported(at);
    }
    f_06017f76(m, -G<int>(kPath + 40));
    const std::int32_t turn = -G<int>(kPath + 44);
    G<short>(slot + 22) = short(turn);
    f_06017fc2(m, turn);
    const std::int32_t x = G<int>(kPath + 28), y = G<int>(kPath + 32), z = G<int>(kPath + 36);
    G<int>(slot + 8) = x;
    G<int>(slot + 16) = z;
    f_06017dbc(m, -x, -y, -z);
}

// 0x0600ee00: the path's frame: +0 and +6 counted; while +0 is under the segment's end frame, only the pointers
// (0x0600ee30). Else 0x06015fbc and the next segment (the move restarts at 0) with its pointers; after the fifth
// the run ends (mode 8).
void f_0600ee00() {
    const std::int32_t frames = G<int>(kPath) + 1;
    G<int>(kPath) = frames;
    G<short>(kPath + 6) = short(G<short>(kPath + 6) + 1);
    if (G<short>(G<uint>(kPath + 8)) > frames) return f_0600ee30();
    f_06015fbc();
    const std::int32_t segment = G<short>(kPath + 4) + 1;
    if (segment > 4) {
        G<byte>(kMode) = byte(8);
        return;
    }
    G<short>(kPath + 4) = short(segment);
    G<int>(kPath + 24) = 0;
    f_0600ee30();
}

// 0x0600ee30: the path's pointers for the course (0x060AA882 * 2 into the table): the segment +8 (its entry in the
// course's segment list) and its step +12 (the step list entry by the segment's index).
void f_0600ee30() {
    const std::uint32_t table = photo_table();
    const std::uint32_t course = table + std::uint32_t(std::int32_t(G<short>(0x060aa882)) * 2);
    const std::uint32_t steps = table + G<uint>(course);
    const std::uint32_t segment = table + G<uint>(course + 4) + std::uint32_t(std::int32_t(G<short>(kPath + 4)) << 2);
    G<uint>(kPath + 8) = segment;
    G<uint>(kPath + 12) = steps + std::uint32_t(std::int32_t(G<short>(segment + 2)) << 2);
}

// 0x0600ee8e: initialise the file system (GFS): CD block mode, the directory work area (0x002A4100, 0xFF entries
// at 0x002A4E08), the error handler 0x0600EE88, and the retry count.
void f_0600ee8e() {
    f_06038c4c(0, 0, 5, 0xf);
    G<undefined4>(0x0603d9fc) = 1;
    G<undefined4>(0x0603da00) = 0xff;
    G<undefined4>(0x0603da04) = 0x002a4e08;
    loader_mark(2);
    f_06037094(1, 0x002a4100, P<int>(0x0603d9fc));
    f_06037e74(Ptr<code>(0x0600ee88), 0);
    G<undefined4>(0x0603da0c) = 3;
}

// 0x0600ef00: load the file `name` into `buf` whole (read mode `mode`, at most 3). Returns its size in bytes, the
// negative file id when the name is not found, or -1 when it cannot be opened.
int f_0600ef00(Ptr<char> name, Ptr<undefined1> buf, short mode) {
    SatStack frame;
    const Ptr<int> size = frame.alloc<int>();
    loader_mark(8);
    const int fid = f_06037274(name);
    if (fid < 0) return fid;
    loader_mark(4);
    const int h = f_060373ee(fid);
    if (h == 0) return -1;
    loader_mark(10);
    f_06037c74(h, mode > 3 ? 3 : mode);
    loader_mark(16);
    f_06037680(h, Ptr<int>(), Ptr<int>(), size, Ptr<uint>());
    const int sectors = f_060375d2(h, *size);
    loader_mark(18);
    G<undefined4>(kLoaderStatus + 0x20) = buf.addr;
    G<int>(kLoaderStatus + 0x24) = *size;
    G<int>(kLoaderStatus + 0x1c) = *size;
    f_060377b0(h, sectors, buf, *size);
    loader_mark(6);
    f_06037488(h);
    loader_mark(0);
    return *size;
}

}  // namespace stratos::game
