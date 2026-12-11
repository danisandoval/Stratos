// Ported functions at 0x0600D000-0x0600DFFF: the boot (init) scene, the mode dispatcher it hands over to, the
// pause-menu mode handlers, the attract race set-up and the attract camera.
#include <utility>

#include "game/attract_drive.h"
#include "game/fixed.h"
#include "game/functions.h"
#include "game/hw.h"
#include "game/rate.h"

namespace stratos::game {

namespace {
constexpr std::uint32_t kMode = 0x060aa807;  // game mode byte: 12 after a cold start, 24 after a soft reset
constexpr std::uint32_t kFlags = 0x060aa803;
constexpr std::uint32_t kPadPressed = 0x060aa994;  // pad 1: buttons pressed since last cleared
constexpr std::uint32_t kCar0 = 0x060b0000, kCar1 = 0x060b0600;  // the car objects (0x600 bytes each)
constexpr std::uint32_t kMatrix = 0x060d1000;      // the master's view matrix; the slave's copy is at 0x060D1800
// The attract camera director at 0x060B2800: +0 frames in the shot, +4 shot length, +8 / +9 the cars' draw flags,
// +10 zoom on, +11 free camera, +16 the current shot (32-byte events from the course's list), +28 total length,
// +32 the spline camera's position, +44 its view vector.
constexpr std::uint32_t kDirector = 0x060b2800;
constexpr std::uint32_t kCameraStops = 0x00277020;  // fixed camera points: 16 bytes each (x, y, z, zoom factor)
}  // namespace

// 0x0600d214: the init scene (first scene of the main loop): display off, sound and pads set up, the scene display
// state (DMA, VRAM, parameters), CGDATAAD loaded; then the main loop runs 0x0600d710 with states 2 / 2.
undefined4 f_0600d214() {
    G<char>(kMode) = G<char>(0x060aa82b) != 0 ? 24 : 12;
    G<char>(0x060aa82b) = 1;
    f_06005560();
    G<char>(0x060aa82b) = 1;
    f_060173ac(3, 0);
    G<undefined4>(0x060aa9ac) = 0x060b2800;
    G<undefined1>(0x060aa80d) = 2;
    f_06016fa4(0xc0);
    f_06017580();
    f_06005310();
    f_0600460c();
    f_0600d490();
    f_06004bf0();
    G<undefined2>(0x25d00004) = 2;      // VDP1 PTMR: draw at each frame change
    G<undefined4>(0x060a001c) = 0x0600d710;  // next scene
    G<byte>(0x060aa806) = G<byte>(0x060aa806) & 0xfe;
    G<undefined1>(0x060a0001) = 2;      // main loop: vblank-out state 2, wait with vblank-in state 2
    G<undefined1>(0x060a0013) = 2;
    G<undefined2>(0x25f80020) = 0x11;   // BGON: NBG0 and RBG0
    G<undefined2>(0x060aa8e6) = 0x11;
    if (G<char>(kMode) == 24) f_0600d3b4();
    f_0600553c();
    return 0;
}

// 0x0600d2b2: set up the attract race (the SH-2 code masks interrupts meanwhile): VDP2 scene set-up, empty VDP1
// command lists, the race state and cars (0x0600d3f0), the course's replay data (0x0600e088), the camera director
// (0x0600df0c), the pads, two steps of the cars and the camera (0x0600d398), the projection, the 0x0602e638
// animation reset, a cache purge on the slave (job 0x0600d38c) and the pads read twice.
undefined4 f_0600d2b2() {
    f_06015b80();
    G<undefined2>(0x060c0000) = 0x8000;
    G<undefined2>(0x25c00000) = 0x8000;
    f_0600d3f0();
    f_0600e088();
    f_0600df0c();
    f_060059b0();
    G<byte>(kFlags) = byte(G<byte>(kFlags) & 0xbf);
    f_0600d398();
    f_060183d4();
    f_0602e5f0();
    f_06017b90(0x0600d38c);
    f_06005310();
    return 0;
}

// 0x0600d38c (slave job posted by 0x0600d2b2): purge the cache (CCR = 0x11).
void f_0600d38c() { G<undefined1>(0xfffffe92) = 0x11; }

// 0x0600d398: two steps of both cars (0x06005ee4), then the camera hook (0x06005e20).
void f_0600d398() {
    f_06005ee4();
    f_06005ee4();
    f_06005e20();
}

// 0x0600d3b4: after a soft reset: set the flags, the work RAM-L pointers and the derived course offsets, load the
// course background (0x060047c4) and run 0x0601ab6c.
void f_0600d3b4() {
    G<undefined1>(0x060aa808) = 1;
    G<undefined1>(0x060aa80c) = 1;
    G<undefined2>(0x060aa8e0) = 0;
    G<undefined4>(0x060aaa5c) = 0x002cf800;
    G<undefined4>(0x060aaa60) = 0x002df000;
    const short course = G<short>(0x060aa87e);
    G<short>(0x060aa880) = short(course * 2);
    G<short>(0x060aa882) = short(course * 4);
    G<short>(0x060aa884) = short(course * 8);
    f_060047c4();
    f_0601ab6c();
}

// 0x0600d3f0: reset the race state: counters, the car objects and their areas (0x06005ec4); both cars replay the
// attract data (callbacks 0x0600D5FC, then 0x0600D5D4 / 0x0600D5E9 (bit 0: on the slave), replay data at
// 0x00248000 / 0x002CF800, draw flags 0 / 1), the camera hook 0x0600d9d8 (slot 0x060AA9B0) and the hook 0x06006BD4
// (slot 0x060AA9F0), car 0's state from 0x060AA810, then the cars' set-up tables (0x06009938).
void f_0600d3f0() {
    G<undefined4>(0x060aa168) = 0;
    G<undefined2>(0x060aa004) = 0;
    G<undefined4>(0x060aa178) = 0;
    G<undefined4>(0x060aa180) = 0;
    G<undefined1>(0x060aa301) = 0;
    G<undefined1>(0x060aa302) = 0;
    G<undefined2>(0x060aa01a) = 0;
    f_06005ec4();
    G<undefined4>(kCar0 + 0) = 0x0600d5fc;
    G<undefined4>(kCar0 + 4) = 0x0600d5d4;
    G<undefined1>(kCar0 + 92) = 0;
    G<undefined4>(kCar0 + 0x508) = 0x00248000;
    G<undefined1>(kCar1 + 92) = 1;
    G<undefined4>(kCar1 + 0) = 0x0600d5fc;
    G<undefined4>(kCar1 + 4) = 0x0600d5e9;
    G<undefined4>(kCar1 + 0x508) = 0x002cf800;
    f_06005e44(Ptr<code>(0x0600d9d8), 0x060aa9b0);
    f_06005e74(Ptr<code>(0x06006bd4), 0x060aa9f0);
    G<short>(kCar0 + 8) = short(G<std::int8_t>(0x060aa810).get());
    G<undefined1>(kCar0 + 0x500) = 0;
    G<undefined1>(kCar0 + 244) = 0;
    G<undefined1>(kCar0 + 245) = 0;
    G<undefined1>(kCar0 + 95) = 0;
    f_06009938();
}

// 0x0600d490: reset the scene display: VDP2 VRAM areas, the scroll parameters, 0x06015b80, the VDP2 registers
// from the parameter buffer (level-1 DMA), empty VDP1 command lists and VDP1 set-up.
void f_0600d490() {
    f_06005474(0);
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

// 0x0600d5d4: car 0's draw callback in the attract race (master; the matrix `m`, r4; the car `object`, r14 and
// GBR): draw the car (0x060101e8, kind 0) when bit 0 of the current shot's byte +1 (0x060B2810) is set.
void f_0600d5d4(uint m, uint object) {
    const std::uint32_t shot = G<std::uint32_t>(kDirector + 16);
    if (G<byte>(shot + 1) & 1) f_060101e8(Ptr<int>(m), 0, object);
}

// 0x0600d5e8: car 1's draw callback (posted at the odd address 0x0600D5E9: it runs on the slave): as 0x0600d5d4,
// with bit 1 of the shot's byte +1.
void f_0600d5e8(uint m, uint object) {
    const std::uint32_t shot = G<std::uint32_t>(kDirector + 16);
    if (G<byte>(shot + 1) & 2) f_060101e8(Ptr<int>(m), 0, object);
}

// 0x0600d5fc: a car's attract replay callback (the car `object`, r14 and GBR), a state machine on the word at +8.
// State 0: go to state 2 and take the first replay record, take the race's control (bit 6 of 0x060AA803, press 8
// cleared), the car's view sector (0x06007d2c) and ground (0x060081b8), the course's set-up (0x0601bc94) and the
// shadow lists (0x0601d074). State 2: the next replay record (0x0600d684).
// At tick 60 (D0007 decision 5) the car runs the player physics, steered towards its records (attract_drive.h): set up
// in state 0 from the first record, a physics step in state 2.
void f_0600d5fc(uint m, uint object) {
    switch (G<short>(object + 8)) {
    case 0:
        G<short>(object + 8) = 2;
        f_0600d684(object);
        if (attract::driven()) attract::start_car(object);
        G<byte>(kFlags) = byte(G<byte>(kFlags) | 0x40);
        G<byte>(kPadPressed + 0) = byte(G<byte>(kPadPressed + 0) & 0xf7);
        f_06007d2c(object);
        f_060081b8(object);
        f_0601bc94(G<short>(0x060aa87e));
        f_0601d074(0x01010101);
        break;
    case 2:
        if (attract::driven()) attract::step_car(object);
        else f_0600d684(object);
        break;
    }
}

// 0x0600d684: the car `object`'s next replay record (read pointer at +0x508; the car's r14 and GBR): six longwords
// to +12 (position and angles), two to +48 / +56, nine to +60, then a longword whose low half goes to +180, one to
// +236 and two words shifted up 4 bits to +36 / +44.
void f_0600d684(uint object) {
    std::uint32_t src = G<std::uint32_t>(object + 0x508);
    src = f_0600d700(src, object + 12, 6);
    G<undefined4>(object + 48) = G<undefined4>(src).get();
    G<undefined4>(object + 56) = G<undefined4>(src + 4).get();
    src = f_0600d700(src + 8, object + 60, 9);
    G<undefined2>(object + 180) = undefined2(G<std::uint32_t>(src).get());
    G<undefined4>(object + 236) = G<undefined4>(src + 4).get();
    G<int>(object + 36) = std::int32_t(G<short>(src + 8)) << 4;
    G<int>(object + 44) = std::int32_t(G<short>(src + 10)) << 4;
    G<undefined4>(object + 0x508) = src + 12;
}

// 0x0600d700: copy `count` (r7) longwords from `src` (r8) to `dst` (r12); returns the advanced source (r8).
uint f_0600d700(uint src, uint dst, int count) {
    for (std::int32_t i = 0; i < count; ++i, src += 4, dst += 4) G<undefined4>(dst) = G<undefined4>(src).get();
    return src;
}

// 0x0600d710: the mode dispatcher. Each frame: states 0x24 / 0x04, 0x060225dc, 0x06013c64, then the handler of the
// mode (16-bit offsets from 0x0600D734 in the table at 0x0600D76C, indexed by the mode byte), and the frame wait
// with state 0x26; until bit 1 of 0x060AA803 is set. Then back to mode 12 and 0x0600dc02.
// At tick 60 (D0007) the title and logo modes (0x0C and up) take one field a step: the screen effect and the mode's
// handler (their counts in 30 Hz frames) on the even sub-step, the fade in half moves every step; one wait, in which
// vblank-in state 0x24 also does state 0x26's work. The rate is chosen on each even step, so a mode set there keeps
// it for the odd one. The attract race (mode 0x00, D0007 decision 5) runs its handler every step: its cars are driven
// by physics (attract_drive.h) and its scene drawn every field; its pause and quit modes (0x02-0x0A) on the even step.
void f_0600d710() {
    const bool tick60 = rate::state().tick == 60;
    do {
        // (the debug full step keeps the attract race on its 30 Hz loop, as before: check 2's script timing)
        if (!rate::one_field() || rate::full())
            rate::enter_scene(tick60 && (G<char>(kMode) >= 12 || !rate::state().full_step));
        const bool one_field = rate::one_field();
        G<std::uint16_t>(0x060aa800) = 0x2404;
        f_060225dc();
        const bool full = rate::full();
        if (full || G<char>(kMode) == 0) {
            if (full) f_06013c64(0);
            call(0x0600d734 + std::uint32_t(std::int32_t(G<short>(0x0600d76c + std::uint32_t(std::int32_t(G<char>(kMode)))))));
        }
        if (one_field) {
            // A handler that sets its own states (0x0202 before a scene set-up) gets the 30 Hz wait after them.
            const bool replaced = G<std::uint16_t>(0x060aa800) != 0x2404;
            rate::end_step();
            while (G<std::uint8_t>(0x060aa800) != 0) wait_field();
            if (replaced) f_0600521c(0x26);
        } else {
            f_0600521c(0x26);
        }
    } while ((G<byte>(0x060aa803) & 2) == 0);
    rate::leave_scene();
    f_06017080();
    G<byte>(0x060aa803) = G<byte>(0x060aa803) & 0xfd;
    G<byte>(0x060aa80d) = G<byte>(0x060aa80d) | 1;
    G<char>(kMode) = 12;
    G<byte>(0x060aa80d) = G<byte>(0x060aa80d) | 2;
    f_0600dc02();
}

// 0x0600d7bc: mode 0x00, the attract race, one frame: cache purge, the frame counters (0x060AA168 / 0x060AA004),
// the director (0x0600df6c), the scene (0x0600d908), the polygon counts (0x0601d756) and the VDP1 command list
// (0x0601b284). Once the race has control (bit 6 of 0x060AA803) and no fade runs, a press of button 0x800 ends the
// demo (mode 0x08, sound 0x0600585c(1), 0x0600f7be). The presses are cleared.
// At tick 60 (D0007) it runs every step: the frame counters and the director (its shots, cuts and fades in 30 Hz
// frames, so the demo keeps its length) on the even sub-step, the scene and its lists every step.
undefined4 f_0600d7bc() {
    G<undefined1>(0xfffffe92) = 0x11;
    if (rate::full()) {
        G<int>(0x060aa168) = G<int>(0x060aa168) + 1;
        G<short>(0x060aa004) = short(G<short>(0x060aa004) + 1);
        f_0600df6c();
    }
    f_0600d908();
    f_0601d756();
    f_0601b284();
    if ((G<byte>(kFlags) & 0x20) == 0 && (G<byte>(kFlags) & 0x40) != 0) {
        const ushort pressed = G<ushort>(kPadPressed);
        f_060085ec(pressed);
        if (pressed & 0x800) {
            G<undefined1>(kMode) = 8;
            f_0600585c(1);
            f_0600f7be();
        }
    }
    G<undefined2>(kPadPressed) = 0;
    return 0;
}

// 0x0600d828: mode 0x02, pause: pause the sound, draw the pause panel, go to mode 0x04.
void f_0600d828() {
    f_06017474();
    f_06013ba4();
    G<undefined1>(kMode) = 4;
}

// 0x0600d840: mode 0x04, paused: a press of button 0x20 resumes (mode 0x06); the three buttons 0x700 held together
// quit (mode 0x08). The presses are cleared.
void f_0600d840() {
    if (G<ushort>(kPadPressed) & 0x20) G<undefined1>(kMode) = 6;
    G<undefined2>(kPadPressed) = 0;
    if ((G<ushort>(0x060aa990) & 0x700) == 0x700) G<undefined1>(kMode) = 8;
}

// 0x0600d868: mode 0x06: resume the sound, clear the pause panel, back to mode 0 (the race).
void f_0600d868() {
    f_060174ec();
    f_06013bc0();
    G<undefined1>(kMode) = 0;
}

// 0x0600d880: mode 0x08: clear the presses, go to mode 0x0A.
void f_0600d880() {
    G<undefined2>(kPadPressed) = 0;
    G<undefined1>(kMode) = 10;
}

// 0x0600d890: mode 0x0A: clear the presses; when no fade runs, end the dispatcher (bit 1 of 0x060AA803).
void f_0600d890() {
    G<undefined2>(kPadPressed) = 0;
    if ((G<byte>(kFlags) & 0x20) == 0) G<byte>(kFlags) = byte(G<byte>(kFlags) | 2);
}

// 0x0600d908: draw the attract race's frame: the cars' slave (job 0x06005f18) and master callbacks, the camera hook,
// both projection blocks reset (slave job 0x0601864a, 0x06018634), the cars' draw callbacks (slave job 0x06005f70,
// then the master's), car 1's switch to its race callbacks (0x060067a4), the course (0x0601bcb8), the dust
// (0x0601d410), the objects at 0x060AA104 when there are any (0x060187c0), the hook in slot 0x060AA9F0; then wait
// for the slave (its result to 0x060D0040).
void f_0600d908() {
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
    const short objects = G<short>(0x060aa000);
    if (objects != 0) f_060187c0(P<int>(0x060d1000), 0x060aa104, objects);
    f_06005e54();
    G<undefined2>(0x060d0040) = undefined2(f_06017bac());
}

// 0x0600d9d8: the attract camera hook (slot `slot`, r14 and GBR; 0x060AA9B0): the view matrix starts as the
// identity; the director's shot (0x0600dc28) or, with the free camera (+11), a camera behind car 0 (0x0600da3c);
// the course around it (0x0600db94); the matrix is copied for the slave (0x060D1800).
void f_0600d9d8(undefined4, uint slot) {
    f_06017d24(P<int>(kMatrix));
    if (G<char>(kDirector + 11) == 0) {
        f_0600dc28(P<int>(kMatrix), slot);
        f_0600db94(slot);
        const std::uint32_t shot = G<std::uint32_t>(kDirector + 16);
        G<short>(0x060aa000) = short(G<short>(0x060aa000) - G<std::int8_t>(shot + 8));
    } else {
        f_0600da3c(P<int>(kMatrix), slot, kCar0);
        f_0600db94(slot);
        f_0600da6c(P<int>(kMatrix), slot, kCar0);
    }
    f_06017d88(P<int>(kMatrix), P<int>(0x060d1800));
}

// 0x0600da3c: a camera on the car `car` (r13): the slot's angles (+20 / +22 / +24, 16-bit) from the car's (+12 / +16
// / +20, radians in 16.16), its offset (+32..+40) zero and its eye offset (+44..+52) (0, 0.75, 0); then 0x0600da6c.
void f_0600da3c(Ptr<int> m, uint slot, uint car) {
    constexpr std::int32_t kRadiansToAngle = 0x28be60db;  // 0x10000 / 2pi as a 0.32 fraction
    G<short>(slot + 20) = short(-sh2::mul_high(G<int>(car + 12), kRadiansToAngle));
    G<short>(slot + 22) = short(-sh2::mul_high(G<int>(car + 16), kRadiansToAngle));
    G<short>(slot + 24) = short(-sh2::mul_high(G<int>(car + 20), kRadiansToAngle));
    G<int>(slot + 44) = 0;
    G<int>(slot + 48) = 0xc000;
    G<int>(slot + 52) = 0;
    G<int>(slot + 32) = 0;
    G<int>(slot + 36) = 0;
    G<int>(slot + 40) = 0;
    f_0600da6c(m, slot, car);
}

// 0x0600da6c: the car camera's matrix `m`: scaled by the three factors at 0x0600DAD0, the slot's offset as the
// translation, rotated by the slot's angles plus its extra angles (+26 / +28 / +30; Z, then X, then Y), then moved to
// the car's position (+24..+32) plus the eye offset.
void f_0600da6c(Ptr<int> m, uint slot, uint car) {
    f_06017ebc(m, G<int>(0x0600dad0), G<int>(0x0600dad4), G<int>(0x0600dad8));
    m[3] = -G<int>(slot + 32);
    m[7] = -G<int>(slot + 36);
    m[11] = -G<int>(slot + 40);
    f_06018012(m, G<short>(slot + 30) + G<short>(slot + 24));
    f_06017f76(m, G<short>(slot + 26) + G<short>(slot + 20));
    f_06017fc2(m, G<short>(slot + 28) + G<short>(slot + 22));
    f_06017dbc(m, -(G<int>(car + 24) + G<int>(slot + 44)), -(G<int>(car + 28) + G<int>(slot + 48)) + G<int>(slot + 52),
               -G<int>(car + 32));
}

// 0x0600db94: the course around the camera (slot `slot`, r14): its X / Z (fixed for shot type 12) into the
// course block 0x060B2600, then the ground under it (0x06007eac), the view sector (0x06007d68) and the draw list
// (0x060081b8). GBR is the slot again on return.
void f_0600db94(uint slot) {
    constexpr std::uint32_t kCourse = 0x060b2600;
    const std::uint32_t shot = G<std::uint32_t>(kDirector + 16);
    if (G<std::int8_t>(shot) == 12) {
        G<undefined4>(kCourse + 24) = 0xffa60000;
        G<undefined4>(kCourse + 32) = 0xfdeedf70;
    } else {
        G<undefined4>(kCourse + 24) = G<undefined4>(slot + 8).get();
        G<undefined4>(kCourse + 32) = G<undefined4>(slot + 16).get();
    }
    f_06007eac(kCourse);
    f_06007d68(kCourse);
    f_060081b8(kCourse);
}

// 0x0600dbf4: copy `count` longwords from `src` to `dst`; returns the last one.
undefined4 f_0600dbf4(Ptr<undefined4> src, Ptr<undefined4> dst, int count) {
    undefined4 v = 0;
    do {
        v = *src;
        ++src;
        *dst = v;
        ++dst;
    } while (--count != 0);
    return v;
}

// 0x0600dc02: step the course number at 0x060AA87E: 0, 1 (and 2 when bit 4 of 0x060AA803 is set), then wrap to 0.
void f_0600dc02() {
    const std::uint16_t last = (G<byte>(0x060aa803) & 0x10) ? 2 : 1;
    const std::uint16_t course = G<std::uint16_t>(0x060aa87e);
    G<std::uint16_t>(0x060aa87e) = course >= last ? 0 : std::uint16_t(course + 1);
}

// 0x0600dc28: the director's camera for the current shot (`slot`, r14; the matrix `m`, r4). A shot (32 bytes): +0
// type, +1 flags (bit 7: swap the cars' draw flags), +2 fixed camera point, +8 a byte taken from 0x060AA000 per
// frame, +12..+20 a position or direction. The camera position goes to the slot (+8 / +12 / +16), the matrix looks
// at the target, and the slot's heading (+22) faces it (+28 cleared).
//   0: behind car 0 (0x0600da3c).        2 / 4: from the shot's position at car 0 / 1.
//   6: from the shot's position at the fixed point.
//   8 / 0x12: along the shot's direction, from car 0 / 1.
//   0x0C: moving along the spline at 0x0600E058 (t = frames * 0x13E, until 1.0; at tick 60 the odd step's t is half
//   a frame on), looking at the point
//   (-0x4E9C22, 0xF77AE, -0x2134A8C).
//   0x0E / 0x10: from the shot's position at car 0 / 1, zoomed in by the fixed point's factors with distance.
//   0x0A, 0x14, 0x16: no change.
// The SH-2 code jumps through a table of 16-bit offsets at 0x0600DC54 indexed by the type.
void f_0600dc28(Ptr<int> m, uint slot) {
    const std::uint32_t shot = G<std::uint32_t>(kDirector + 16);
    std::int8_t draw0 = G<std::int8_t>(kDirector + 8), draw1 = G<std::int8_t>(kDirector + 9);
    if (G<byte>(shot + 1) & 0x80) std::swap(draw0, draw1);
    G<std::int8_t>(kCar0 + 92) = draw0;
    G<std::int8_t>(kCar1 + 92) = draw1;
    const std::int32_t sx = G<int>(shot + 12), sy = G<int>(shot + 16), sz = G<int>(shot + 20);
    SatStack frame;
    const Ptr<int> delta = frame.alloc<int>(3);
    auto look_from_shot = [&](std::uint32_t target) {  // types 2, 4, 6
        delta[0] = G<int>(target) - sx;
        delta[1] = G<int>(target + 4) - sy;
        delta[2] = G<int>(target + 8) - sz;
        G<int>(slot + 8) = sx;
        G<int>(slot + 16) = sz;
        f_0600bd0c(m, delta);
        f_06017dbc(m, -sx, -(sy + 0x10000), -sz);
    };
    std::uint32_t target = 0;  // the point the slot's heading faces
    switch (G<std::int8_t>(shot)) {
    case 0:
        f_0600da3c(m, slot, kCar0);
        return;
    case 2:
    case 4:
        target = (G<std::int8_t>(shot) == 4 ? kCar1 : kCar0) + 24;
        look_from_shot(target);
        break;
    case 6:
        target = kCameraStops + std::uint32_t(std::int32_t(G<short>(shot + 2))) * 16;
        look_from_shot(target);
        break;
    case 8:
    case 0x12: {
        const std::uint32_t car = G<std::int8_t>(shot) == 0x12 ? kCar1 : kCar0;
        f_0600bd0c(m, P<int>(shot + 12));
        const std::int32_t dx = G<int>(car + 24) - sx, dy = G<int>(car + 28) - sy, dz = G<int>(car + 32) - sz;
        G<int>(slot + 8) = dx;
        G<int>(slot + 16) = dz;
        f_06017dbc(m, -dx, -(dy + 0x10000), -dz);
        target = car + 24;
        break;
    }
    case 0x0c: {
        // (at tick 60 the odd step is half a frame on: D0007)
        const std::int32_t t = std::int32_t(std::uint32_t(G<int>(kDirector)) * 0x13eu + (rate::sub() != 0 ? 0x9fu : 0u));
        if (t < 0x10000) {
            f_06007ddc(t, P<int>(0x0600e058), P<int>(kDirector + 32));
            G<int>(kDirector + 44) = std::int32_t(0xffb163de) - G<int>(kDirector + 32);
            G<int>(kDirector + 48) = 0x000f77ae - G<int>(kDirector + 36);
            G<int>(kDirector + 52) = std::int32_t(0xfdecb574) - G<int>(kDirector + 40);
        }
        f_0600bd0c(m, P<int>(kDirector + 44));
        const std::int32_t x = G<int>(kDirector + 32), y = G<int>(kDirector + 36), z = G<int>(kDirector + 40);
        G<int>(slot + 8) = x;
        G<int>(slot + 16) = z;
        f_06017dbc(m, -x, -y, -z);
        target = kDirector + 32;
        break;
    }
    case 0x0e:
    case 0x10: {
        const std::uint32_t car = G<std::int8_t>(shot) == 0x10 ? kCar1 : kCar0;
        G<int>(slot + 8) = sx;
        G<int>(slot + 12) = sy;
        G<int>(slot + 16) = sz;
        delta[0] = G<int>(car + 24) - sx;
        delta[1] = G<int>(car + 28) - sy;
        delta[2] = G<int>(car + 32) - sz;
        const std::int64_t dx = delta[0], dy = delta[1], dz = delta[2];
        const std::int32_t distance = sh2::sqrt_of_sum(dx * dx + dy * dy + dz * dz, 0);
        std::int32_t zoom = 0;
        const short stop = G<short>(shot + 2);
        if (stop >= 0) {
            const std::uint32_t e = kCameraStops + std::uint32_t(std::int32_t(stop)) * 16;
            const std::int32_t reach = G<int>(e);
            if (reach <= distance) zoom = reach - sh2::fixmul(distance, G<int>(e + 4));
            if (G<char>(kDirector + 10) == 0) zoom = 0;
        }
        f_0600dea8(m, delta, zoom >> 1, P<int>(slot + 8));
        target = car + 24;
        break;
    }
    default:  // 0x0A, 0x14, 0x16
        return;
    }
    G<undefined2>(slot + 28) = 0;
    SatStack heading_frame;
    const Ptr<int> heading = heading_frame.alloc<int>();
    f_0601e970(P<int>(slot + 8), P<int>(target), heading);
    G<short>(slot + 22) = short(-*heading);
}

// 0x0600dea8: look along `delta` (0x0600bd0c on the matrix `m`), move the camera position `pos` back along it by
// `amount` (the unit vector from 0x0600c118), and translate the matrix to the new position.
void f_0600dea8(Ptr<int> m, Ptr<int> delta, int amount, Ptr<int> pos) {
    f_0600bd0c(m, delta);
    SatStack frame;
    const Ptr<int> unit = frame.alloc<int>(3);
    f_0600c118(delta, unit);
    pos[0] = pos[0] - sh2::fixmul(unit[0], amount);
    pos[1] = pos[1] - sh2::fixmul(unit[1], amount);
    pos[2] = pos[2] - sh2::fixmul(unit[2], amount);
    f_06017dbc(m, -pos[0], -(pos[1] + 0x10000), -pos[2]);
}

// 0x0600df0c: start the camera director (0x060B2800) on the course's shot list (pointer table 0x00277000 by
// 0x060AA882; on the disc image 0x2CB8000 lower): first shot, its length (+6 of the shot) at +4, draw flags 0 / 1,
// zoom on, the total length of the list (shots until a negative type) at +28; 0x060AA9AC points at the director.
void f_0600df0c() {
    G<undefined4>(kDirector + 0) = 0;
    G<undefined4>(kDirector + 24) = 0;
    G<undefined1>(kDirector + 10) = 1;
    G<undefined1>(kDirector + 12) = 1;
    std::uint32_t shot = G<std::uint32_t>(0x00277000 + std::uint32_t(std::int32_t(G<short>(0x060aa882))));
    if (G<byte>(kFlags) & 0x10) shot += 0xfd348000;
    G<int>(kDirector + 4) = G<short>(shot + 4);
    G<undefined4>(kDirector + 16) = shot;
    G<undefined1>(kDirector + 8) = 0;
    G<undefined1>(kDirector + 9) = 1;
    int total = 0;
    do {
        total += G<short>(shot + 6);
        shot += 32;
    } while (G<std::int8_t>(shot) >= 0);
    G<int>(kDirector + 28) = total;
    G<undefined4>(0x060aa9ac) = kDirector;
}

// 0x0600df6c: one frame of the director: the shot's first longword to +20, the background reset (0x06015fbc) the
// frame after a shot change (+13), the shot's frame counters (+4, +24); at the end of a shot (+6 of the shot) with
// shots on (+12) the next one (32 bytes on; a negative type ends the demo: mode 0x08), its replay frame from its +4.
// Both cars' replay pointers (+0x508) follow the replay frame: the total frame (+0) less the shot's +4 for type 12,
// else the total or, with shots on, the shot's counter (80-byte records from 0x00248000 / 0x002CF800). Seven frames
// before the end a fade to black starts (0x0602253c); at frame 450 the screen effect 12, at 900 effect 2 (0x060AAAC4).
undefined4 f_0600df6c() {
    std::uint32_t shot = G<std::uint32_t>(kDirector + 16);
    G<undefined4>(kDirector + 20) = G<undefined4>(shot).get();
    if (G<byte>(kDirector + 13) != 0) {
        f_06015fbc();
        G<undefined1>(kDirector + 13) = 0;
    }
    int counter = G<int>(kDirector + 4) + 1;
    int in_shot = G<int>(kDirector + 24) + 1;
    if (in_shot > G<short>(shot + 6) && G<byte>(kDirector + 12) != 0) {
        G<undefined1>(kDirector + 13) = 1;
        in_shot = 0;
        shot += 32;
        if (G<std::int8_t>(shot) < 0) {
            G<undefined1>(kMode) = 8;
            return 8;
        }
        G<undefined4>(kDirector + 16) = shot;
        counter = G<short>(shot + 4);
    }
    G<int>(kDirector + 4) = counter;
    G<int>(kDirector + 24) = in_shot;
    int frame;
    if (G<byte>(shot) == 12) {
        frame = G<int>(kDirector + 0) - G<short>(shot + 4);
        if (frame < 0) frame = 0;
    } else {
        frame = G<byte>(kDirector + 12) != 0 ? G<int>(kDirector + 4) : G<int>(kDirector + 0);
    }
    G<undefined4>(kCar0 + 0x508) = 0x00248000u + std::uint32_t(frame * 80);
    G<undefined4>(kCar1 + 0x508) = 0x002cf800u + std::uint32_t(frame * 80);
    const int total = G<int>(kDirector + 0) + 1;
    G<int>(kDirector + 0) = total;
    if (total == G<int>(kDirector + 28) - 7) {
        f_0602253c(0, 0xff, 12);  // leaves r0 = 12: neither test below matches
        return 0;
    }
    if (total == 0x1c2) G<undefined1>(0x060aaac4) = 12;
    else if (total == 0x384) G<undefined1>(0x060aaac4) = 2;
    return 0;
}

}  // namespace stratos::game
