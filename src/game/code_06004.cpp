// Ported functions at 0x06004000-0x06004FFF: the entry point, boot helpers and the vblank-in interrupt with its
// state handlers.
#include "game/functions.h"
#include "game/hw.h"
#include "game/rate.h"

namespace stratos::game {

namespace {
constexpr std::uint32_t kVblankInState = 0x060aa800;  // byte the vblank-in handler dispatches on (r8 in its states)
constexpr std::uint32_t kWarmStartMagic = 0x70776f6e;  // "pwon" at 0x06040008: RAM already initialised
}  // namespace

// 0x06004000: entry point. A cold start initialises hardware, libraries and saved settings; a warm start (magic
// still in RAM) only clears the working areas. Then the display, input and sound are set up and the main loop runs.
void f_06004000() {
    if (G<int>(0x06040008) == int(kWarmStartMagic)) {
        f_06005580();
        f_060041d8();
        f_06017080();
        f_06004b14();
    } else {
        f_06005580();
        f_06005254();
        f_060041c0();
        f_06017080();
        f_060052a8();
        f_0600525c();
        f_0600ee8e();
        f_06004aec();
        f_06004b20();
        f_0602fbf8();
        f_0601f844();
        f_0602d4d4();
        G<undefined1>(0x060aa82b) = 1;
        G<int>(0x06040008) = int(kWarmStartMagic);
    }
    G<byte>(0x0604000d) = G<byte>(0x0604000d) | 1;
    f_060052a8();
    f_060052b4();
    f_060053ec();
    f_06016b74();
    f_0601a7f4();
    G<undefined4>(0x06001ffc) = 0x0fff0ff0;
    f_060051fc();
    f_060051fc();
    if ((G<byte>(0x06040007) & 1) == 0) {
        f_060058f0();
        G<byte>(0x06040007) = 1;
    }
    f_06004180();
    f_060a0000();
}

// 0x06004180: copy the main-loop stub (10 longwords at 0x06004158) to 0x060A0000.
undefined4 f_06004180() { return fill_copy_longs(0x06004158, 0x060a0000, 10); }

// 0x060041c0: cold start: clear 0x06040000-0x06047FFF and 0x060A0000-0x060EFFFF.
void f_060041c0() {
    fill_longs_down(0x06048000, 0, 0x2000);
    fill_longs_down(0x060f0000, 0, 0x14000);
}

// 0x060041d8: warm start: clear 0x060A6000-0x060EFFFF.
void f_060041d8() { fill_longs_down(0x060f0000, 0, 0x12800); }

// 0x060041e4: clear the VDP2 parameter buffer 0x060B8000-0x060B8FFF.
void f_060041e4() { fill_longs_down(0x060b9000, 0, 0x400); }

// 0x060041f0: load the race (the course load scene 0x060154ec ends here): bit 0 of 0x060AA825 cleared; unless
// 0x060AA810 is 2, 0x06004c90; for the mode 0x060AA860 == 10 0x0600436c, else the two lap records 0x060AA538 /
// 0x060AA658 cleared (not in a Championship past its first course); the race settings (0x0602c6c0(0)) and, unless
// 0x060AA810 is 2, 0x060AFE68 cleared. The course 0x060AA87E to 0x060D0089 and times 2, 4, 8 to 0x060AA880 /
// 882 / 884; the course background (0x06004770), the car graphics (0x0600438c), the copy list 0x06004274 (0x060042F0
// for mode 10; 0x06004754) and 0x0601ab6c.
void f_060041f0() {
    G<byte>(0x060aa825) = byte(G<byte>(0x060aa825) & 0xfe);
    if (G<char>(0x060aa810) != 2) f_06004c90();
    const short mode = G<short>(0x060aa860);
    bool settings = true;
    if (mode == 10) {
        f_0600436c();
    } else if (mode == 0 && G<short>(0x060aa87e) != 0) {
        settings = false;
    } else {
        G<uint>(0x060aa538) = 0u;
        G<uint>(0x060aa658) = 0u;
    }
    if (settings) {
        f_0602c6c0();
        if (G<char>(0x060aa810) != 2) G<uint>(0x060afe68) = 0u;
    }
    const short course = G<short>(0x060aa87e);
    G<byte>(0x060d0089) = byte(course);
    G<short>(0x060aa880) = short(course * 2);
    G<short>(0x060aa882) = short(course * 4);
    G<short>(0x060aa884) = short(course * 8);
    f_06004770();
    f_0600438c();
    f_06004754(P<int>(G<short>(0x060aa860) == 10 ? 0x060042f0u : 0x06004274u));
    f_0601ab6c();
}

// 0x0600436c: the 2P race's settings: 0x060AA810 = 6, 0x060AA815 = 8; without a head start choice (0x060AA826 = 0)
// both players' head starts (0x060AA8E2 / 0x060AA8E4) cleared.
void f_0600436c() {
    G<byte>(0x060aa810) = 6;
    G<byte>(0x060aa815) = 8;
    if (G<char>(0x060aa826) == 0) {
        G<undefined2>(0x060aa8e2) = 0;
        G<undefined2>(0x060aa8e4) = 0;
    }
}

// 0x0600438c: load the car graphics: CGDATA.DAT, or CGDATAUS.DAT with bit 0 of 0x0604000D (names in the image at
// 0x060043A4 / 0x060043B0).
void f_0600438c() { f_0600f354(P<char>((G<byte>(0x0604000d) & 1) != 0 ? 0x060043b0u : 0x060043a4u)); }

// 0x060043c0: the race display: VDP2 areas cleared (0x25E38000.. by 0x06005474, three 0x800-longword blocks below
// 0x25E3A000 / 0x25E3C000 / 0x25E3E000, a 4 x 4 cell block at 0x25E3D2A8 by 0x060130e4), 0x06004b74, 0x06004bc0, the
// scroll parameters (0x060046c0), 0x06015b80, the course's race file (0x0600445c) unless bit 0 of 0x060AA825, the
// parameter buffer 0x060B8000 copied by SCU DMA level 1 (as 0x0600460c), the VDP1 list ended (0x060C0000 and
// 0x25C00000 = 0x8000), then 0x060054b0.
void f_060043c0() {
    f_06005474(0);
    f_060056a0(0, 0x800, 0x25e3a000);
    f_060056a0(0, 0x800, 0x25e3c000);
    f_060056a0(0, 0x800, 0x25e3e000);
    f_060130e4(0);
    f_06004b74();
    f_06004bc0();
    f_060046c0();
    f_06015b80();
    if ((G<byte>(0x060aa825) & 1) == 0) f_0600445c();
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

// 0x0600445c: load the course's race file by mode (16-bit offsets at 0x06004468): Championship the name table
// 0x06004480, Practice 0x060044D0 (both by the course offset 0x060AA882), modes 4..8 the name at 0x060045D4, mode 10
// the name at 0x060045F0.
void f_0600445c() {
    const std::uint32_t at = 0x06004468 + std::uint32_t(std::int32_t(G<short>(0x06004468 + std::uint32_t(G<short>(0x060aa860)))));
    const std::uint32_t course = std::uint32_t(std::int32_t(G<short>(0x060aa882)));
    switch (at) {
    case 0x06004474: f_0600f354(G<Ptr<char>>(0x06004480 + course)); break;
    case 0x060044c4: f_0600f354(G<Ptr<char>>(0x060044d0 + course)); break;
    case 0x06004514: f_0600f354(P<char>(0x060045d4)); break;
    case 0x060045e4: f_0600f354(P<char>(0x060045f0)); break;
    default: unported(at);
    }
}

// 0x06004600: display set-up for a scene (0x0600460c), then 0x06005502 (frame wait, VDP1 FBCR = 0).
void f_06004600() {
    f_0600460c();
    f_06005502();
}

// 0x0600460c: display set-up for a scene: clear VDP2 VRAM areas, VDP1 and VDP2 registers, then the SCU DMA
// channels: level 1 copies the parameter buffer 0x060B8000 to VDP2 registers (run once now), level 2 copies
// 0x060B9000 (two 0x60-byte parameter blocks from PRGDATA) to the end of VDP2 VRAM, level 0 sends the VDP1 command
// list 0x060C0000 to VDP1 VRAM (set up, started by the vblank handlers). Ends in 0x060046c0.
undefined4 f_0600460c() {
    f_0600543c();
    f_060054b0();
    f_06005518();
    f_060041e4();
    G<undefined4>(0x25fe0020) = 0x060b8000;  // level 1: source, destination, count, add, mode
    G<undefined4>(0x25fe0024) = 0x25f00000;
    G<undefined4>(0x25fe0028) = 0;
    G<undefined4>(0x25fe002c) = 0x101;
    G<undefined4>(0x25fe0034) = 7;
    G<undefined4>(0x25fe0030) = 0x100;
    G<undefined4>(0x25fe0030) = 0x101;
    while ((G<undefined4>(0x25fe007c).get() >> 8) & 1) {
    }
    fill_copy_longs(0x0029813c, 0x060b9000, 0x18);
    fill_copy_longs(0x0029813c, 0x060b9060, 0x18);
    G<undefined4>(0x060aaa10) = 0x060b9000;
    G<undefined4>(0x25fe0040) = 0x060b9000;  // level 2
    G<undefined4>(0x25fe0044) = 0x25e7ff00;
    G<undefined4>(0x25fe0048) = 0x60;
    G<undefined4>(0x25fe004c) = 0x101;
    G<undefined4>(0x25fe0054) = 7;
    G<undefined4>(0x25fe0050) = 0x100;
    G<undefined4>(0x25fe0050) = 0x101;
    while ((G<undefined4>(0x25fe007c).get() >> 8) & 0x10) {
    }
    f_06004b9a();
    G<undefined2>(0x060c0000) = 0x8000;  // empty command lists (end code) in work RAM and in VDP1 VRAM
    G<undefined2>(0x25c00000) = 0x8000;
    G<undefined4>(0x25fe0000) = 0x060c0000;  // level 0
    G<undefined4>(0x25fe0004) = 0x25c00000;
    G<undefined4>(0x25fe0008) = 0xd000;
    G<undefined4>(0x25fe000c) = 0x101;
    G<undefined4>(0x25fe0014) = 7;
    G<undefined4>(0x25fe0010) = 0x100;
    return f_060046c0();
}

// 0x060046c0: reset the scroll/scale parameters at 0x060AA864 (two sets: 0x02000000, 0, 0x0200, 0).
undefined4 f_060046c0() {
    G<undefined4>(0x060aa864) = 0x2000000;
    G<undefined4>(0x060aa86c) = 0x2000000;
    G<undefined2>(0x060aa874) = 0x200;
    G<undefined2>(0x060aa878) = 0x200;
    G<undefined4>(0x060aa868) = 0;
    G<undefined4>(0x060aa870) = 0;
    G<undefined2>(0x060aa876) = 0;
    G<undefined2>(0x060aa87a) = 0;
    return 0;
}

// 0x06004754: copy lists of longword blocks: a count, then per block its source, destination and longword count.
// Returns the last longword copied.
undefined4 f_06004754(Ptr<int> param_1) {
    std::uint32_t p = param_1.addr;
    std::uint32_t blocks = G<std::uint32_t>(p);
    p += 4;
    std::uint32_t v = 0;
    do {
        v = fill_copy_longs(G<std::uint32_t>(p), G<std::uint32_t>(p + 4), G<std::uint32_t>(p + 8));
        p += 12;
    } while (--blocks != 0);
    return v;
}

// 0x06004770: load the course background file named by the table at 0x06004780 (byte offset 0x060AA882).
void f_06004770() { f_0600f354(G<Ptr<char>>(0x06004780 + std::uint32_t(std::int32_t(G<short>(0x060aa882))))); }

// 0x06004818: load the ending's background file named by the table at 0x06004824 (byte offset 0x060AA882).
void f_06004818() { f_0600f354(G<Ptr<char>>(0x06004824 + std::uint32_t(std::int32_t(G<short>(0x060aa882))))); }

// 0x06004844: set up the race state: the frame counters and race words cleared, 0x060AA01A (the start lights: 4
// in the high byte, or for a Championship past its first course the kept low byte); the hooks: 0x06005ec4, the car
// callbacks (0x06005ff4), the camera hook 0x0600FA5C in slot 0x060AA9B0 and the draw hook 0x06006BBC (0x06006BD4
// with 0x060AA810 == 2) in slot 0x060AA9F0 (mode 10: 0x06006014, two cameras 0x0600FAA8 and hooks 0x06006BBC /
// 0x06006BDC); the player car 0x060B0000: +8 = 0x060AA810, +0x500 = 0, +244 = the grip 0x060AA809, +245 = 0, its
// race state (0x06014270), +92 the model set from 0x060AA80A (2 becomes 10), +95 = 0x060AA811; the second car
// (0x06004948) and 0x06009938.
void f_06004844() {
    G<uint>(0x060aa168) = 0u;
    G<undefined2>(0x060aa004) = 0;
    G<uint>(0x060aa178) = 0u;
    G<uint>(0x060aa190) = 0u;
    G<uint>(0x060aa180) = 0u;
    G<byte>(0x060aa301) = byte(0);
    G<byte>(0x060aa302) = byte(0);
    G<byte>(0x060aa304) = byte(0);
    G<byte>(0x060aa305) = byte(0);
    G<undefined2>(0x060aa024) = 0;
    G<byte>(0x060aa821) = byte(0);
    G<uint>(0x060afe00) = 0u;
    G<uint>(0x060afe7c) = 0u;
    int lights = 4, kept = 0;
    if (G<short>(0x060aa860) == 0 && G<short>(0x060aa87e) != 0) {
        lights = 0;
        kept = G<char>(0x060aa01b);
    }
    G<short>(0x060aa01a) = short(kept + (lights << 8));
    if (G<short>(0x060aa860) == 10) {
        f_06005ec4();
        f_06006014();
        f_06005e44(P<code>(0x0600faa8), 0x060aa9b0);
        f_06005e44(P<code>(0x0600faa8), 0x060aaa64);
        f_06005e74(P<code>(0x06006bbc), 0x060aa9f0);
        f_06005e74(P<code>(0x06006bdc), 0x060aaaa4);
    } else {
        f_06005ec4();
        f_06005ff4();
        f_06005e44(P<code>(0x0600fa5c), 0x060aa9b0);
        f_06005e74(P<code>(G<char>(0x060aa810) == 2 ? 0x06006bd4u : 0x06006bbcu), 0x060aa9f0);
    }
    constexpr std::uint32_t kCar = 0x060b0000;
    G<short>(kCar + 8) = short(G<char>(0x060aa810));
    G<byte>(kCar + 0x500) = byte(0);
    G<byte>(kCar + 244) = G<byte>(0x060aa809).get();
    G<byte>(kCar + 245) = byte(0);
    f_06014270(kCar);
    const std::int32_t set = G<char>(0x060aa80a);
    G<byte>(kCar + 92) = byte(set == 2 ? 10 : set);
    G<byte>(kCar + 95) = G<byte>(0x060aa811).get();
    f_06004948();
    f_06009938();
}

namespace {
// The model set of a transmission byte (mode 10's cars): 0 -> 11, 1 -> 12, else 13.
std::uint8_t versus_set(std::int32_t transmission) { return transmission == 0 ? 11 : transmission == 1 ? 12 : 13; }
}  // namespace

// 0x06004948: in mode 10 (two players) set up the second car 0x060B0600 as the first: model sets 11..13 by the
// transmissions (0x060AA80A, 0x060AA813), 0x060AA01E = 0x400, +8 = 0x060AA815, +244 = 0x060AA812, its race state.
void f_06004948() {
    if (G<short>(0x060aa860) != 10) return;
    G<byte>(0x060b005c) = versus_set(G<char>(0x060aa80a));
    G<undefined2>(0x060aa01e) = 0x400;
    constexpr std::uint32_t kCar = 0x060b0600;
    G<short>(kCar + 8) = short(G<char>(0x060aa815));
    G<byte>(kCar + 0x500) = byte(0);
    G<byte>(kCar + 244) = G<byte>(0x060aa812).get();
    G<byte>(kCar + 245) = byte(0);
    f_06014270(kCar);
    G<byte>(0x060b065c) = versus_set(G<char>(0x060aa813));
    G<byte>(0x060b065f) = G<byte>(0x060aa816).get();
}

// 0x060049b8: the ghost car 0x060B0600: none with 0x060AA82E set (0x060AA815 = 0); with a ghost (0x060AA815 == 4)
// +8 = 4, its callbacks (0x0600600c), +244 = 0x060AA812, its data (0x060AAA60) and end at 0x060B0B74 / 0x060B0B78,
// the model set from 0x060AA813 (2 becomes 10), +95 = 0x060AA816.
void f_060049b8() {
    constexpr std::uint32_t kCar = 0x060b0600;
    if (G<char>(0x060aa82e) != 0) {
        G<byte>(0x060aa815) = byte(0);
        return;
    }
    if (G<char>(0x060aa815) != 4) return;
    G<short>(kCar + 8) = 4;
    f_0600600c();
    G<byte>(kCar + 244) = G<byte>(0x060aa812).get();
    G<byte>(kCar + 245) = byte(0);
    const std::uint32_t data = G<uint>(0x060aaa60);
    G<uint>(0x060b0b00 + 116) = data;
    G<uint>(0x060b0b00 + 120) = data + 0xf7fe;
    const std::int32_t set = G<char>(0x060aa813);
    G<byte>(0x060b065c) = byte(set == 2 ? 10 : set);
    G<byte>(0x060b065f) = G<byte>(0x060aa816).get();
}

// 0x060047c4: load the course background file named by the table at 0x060047D4 (byte offset 0x060AA882).
void f_060047c4() { f_0600f354(G<Ptr<char>>(0x060047d4 + std::uint32_t(std::int32_t(G<short>(0x060aa882))))); }

// 0x06004aec: load PRGDATA.DAT (its name is a string in the image at 0x06004b08).
void f_06004aec() {
    G<byte>(0x060aa803) = G<byte>(0x060aa803) | 0x10;
    f_0601f3ac();
    f_0600f354(P<char>(0x06004b08));
}

// 0x06004b14: set bit 4 of the flags at 0x060AA803.
uint f_06004b14() {
    const uint v = uint(G<byte>(0x060aa803)) | 0x10;
    G<byte>(0x060aa803) = byte(v);
    return v;
}

// 0x06004b20: copy 32 bytes of defaults (0x06004b3c) to 0x06040064.
undefined4 f_06004b20() {
    for (std::uint32_t i = 0; i < 0x20; ++i) G<byte>(0x06040064 + i) = G<byte>(0x06004b3c + i);
    G<undefined1>(0x0604000c) = 0xc0;
    return 0xffffffc0;
}

// 0x06004b74: 0x06015978(0x16), then clear the first 0x40 bytes of three VDP2 VRAM banks (0x25E00000,
// 0x25E18000, 0x25E20000).
void f_06004b74() {
    f_06015978(0x16);
    fill_longs_down(0x25e00040, 0, 0x10);
    fill_longs_down(0x25e18040, 0, 0x10);
    fill_longs_down(0x25e20040, 0, 0x10);
}

// 0x06004b9a: clear the first 0x40 bytes at 0x25E00000, 0x25E10000, 0x25E18000 and 0x25E20000 (VDP2 VRAM).
void f_06004b9a() {
    fill_longs_down(0x25e00040, 0, 0x10);
    fill_longs_down(0x25e10040, 0, 0x10);
    fill_longs_down(0x25e18040, 0, 0x10);
    fill_longs_down(0x25e20040, 0, 0x10);
}

// 0x06004bc0: two words of the VDP2 parameter buffer: 0x060B8002 = 0, 0x060B800A = 0x7FFF.
void f_06004bc0() {
    G<undefined2>(0x060b8002) = 0;
    G<undefined2>(0x060b800a) = 0x7fff;
}

// 0x06004bf0: load CGDATAAD.DAT (name at 0x06004C80), run 0x0603125a, copy its blocks (list at 0x06004C34), reset
// a few display values and run 0x06013e10.
undefined4 f_06004bf0() {
    f_0600f354(P<char>(0x06004c80));
    f_0603125a();
    f_06004754(P<int>(0x06004c34));
    G<undefined4>(0x060aaac4) = 0;
    G<undefined2>(0x25f800d2) = 0;
    f_06013e10();
    G<undefined2>(0x060aa864) = 0x200;
    G<undefined4>(0x060aa868) = 0x300;
    G<undefined2>(0x060aa876) = 0;
    return 0;
}

// 0x06004c90: when the flag at 0x060AA82C is set, load the packed PCMDATA.DAT (name at 0x06004CB0) and clear it.
undefined4 f_06004c90() {
    if (G<char>(0x060aa82c) != 0) {
        f_0600f354(P<char>(0x06004cb0));
        G<char>(0x060aa82c) = 0;
    }
    return 0;
}

// 0x06004ce4: vblank-in interrupt. Runs the handler of the state at 0x060AA800 (16-bit offsets from 0x06004D04 in
// the table at 0x06004D18, indexed by the state byte); the handlers set the next state.
undefined8 f_06004ce4() {
    const std::uint8_t state = G<std::uint8_t>(kVblankInState);
    if (state != 0) call(0x06004d04 + std::uint32_t(std::int32_t(G<short>(0x06004d18 + state))));
    hw::scu_ack_interrupts();
    return 0;
}

// The vblank-in states (entered with r8 = 0x060AA800, r0 = 0).

// 0x06004d4c: state done.
void f_06004d4c() { G<std::uint8_t>(kVblankInState) = 0; }

// 0x06004d50: read the pads and show the next VDP2 parameters (level-2 DMA from 0x060B9000), then let VDP1 draw.
undefined4 f_06004d50() {
    G<std::uint8_t>(kVblankInState) = 0;
    f_06015fec();
    f_06005934();
    hw::scu_dma2_from(0x060b9000);
    hw::vdp1_end_and_start_draw();
    return 0x101;
}

// 0x06004d94: as 0x06004d50, with a short delay and 0x06016044 instead of 0x06015fec.
undefined4 f_06004d94() {
    G<std::uint8_t>(kVblankInState) = 0;
    f_06005934();
    f_06016044();
    hw::scu_dma2_from(0x060b9000);
    hw::vdp1_end_and_start_draw();
    return 0x101;
}

// 0x06004db0: read the pads and let VDP1 draw.
undefined4 f_06004db0() {
    G<std::uint8_t>(kVblankInState) = 0;
    f_06005934();
    hw::vdp1_end_and_start_draw();
    return 0x101;
}

// 0x06004dd8: VDP2 parameters from 0x060B9060 (level-2 DMA), then let VDP1 draw.
undefined4 f_06004dd8() {
    G<std::uint8_t>(kVblankInState) = 0;
    f_060159bc();
    hw::scu_dma2_from(0x060b9060);
    hw::vdp1_end_and_start_draw();
    return 0x101;
}

namespace {
// The tail at 0x06004e02 shared by several states: VDP2 parameters from the buffer at *0x060AAA10, level-1 DMA,
// then BGON from its shadow.
void tail_06004e02() {
    f_060159dc();
    hw::scu_dma2_from(G<std::uint32_t>(0x060aaa10));
    hw::scu_dma_go(1);
    G<undefined2>(0x25f80020) = G<undefined2>(0x060aa8e6);
}
}  // namespace

// 0x06004e00: state done, then the 0x06004e02 tail.
void f_06004e00() {
    G<std::uint8_t>(kVblankInState) = 0;
    tail_06004e02();
}

// 0x06004e34: end of a VDP1 frame: unless a new frame is ready (bit 0 of 0x060AA806), stop drawing and wait
// (states 10 / 4); otherwise start drawing it and the level-0 DMA of its command list.
uint f_06004e34() {
    G<std::uint8_t>(kVblankInState) = 0;
    hw::vdp1_force_end_if_drawing();
    if ((G<byte>(0x060aa806) & 1) == 0) {
        G<undefined2>(0x25d00004) = 0;
        G<undefined1>(0x060aa800) = 10;
        G<undefined1>(0x060a0013) = 10;  // the main loop's wait value (immediate in the stub)
        G<undefined1>(0x060aa801) = 4;
        G<undefined1>(0x060a0001) = 4;  // the main loop's vblank-out state (immediate in the stub)
        return 4;
    }
    G<byte>(0x060aa806) = G<byte>(0x060aa806) & 0xfe;
    G<undefined2>(0x25d00004) = 2;
    hw::scu_dma_go(0);
    G<undefined1>(0x060aa801) = 4;
    G<undefined1>(0x060a0001) = 4;
    return 0;
}

// 0x06004e90: as 0x06004e34 without touching VDP1, waiting with state 10 / 2.
uint f_06004e90() {
    G<std::uint8_t>(kVblankInState) = 0;
    if ((G<byte>(0x060aa806) & 1) == 0) {
        G<std::uint8_t>(kVblankInState) = 10;
        G<undefined1>(0x060aa801) = 2;
        G<undefined1>(0x060a0000) = 2;
        return 2;
    }
    G<byte>(0x060aa806) = G<byte>(0x060aa806) & 0xfe;
    hw::scu_dma_go(0);
    G<undefined1>(0x060aa801) = 10;
    G<undefined1>(0x060a0000) = 10;
    return 0;
}

// 0x06004ecc: next states 0x0E / 0x02.
void f_06004ecc() { G<std::uint16_t>(kVblankInState) = 0x0e02; }

namespace {
// The selects' and the course intro's one-field loop (D0007, game/rate.h): after vblank-in state 0x0E or 0x28, the
// same vblank-in does the second field's work, the vblank-out state 6 (FBCR = 2, done; its pad read only in the debug
// full step, where a field stands for two) and state 4 (0x06004db0: the CD status, VDP1 draws).
void select_second_field() {
    if (!rate::one_field()) return;
    f_060051a8();
    if (!rate::halves() && (G<byte>(0x060aa803) & 1)) f_06005a18();
    f_06005934();
    hw::vdp1_end_and_start_draw();
}
}  // namespace

// 0x06004ed4: next state 0 / 6, then the 0x06004e02 tail.
void f_06004ed4() {
    G<std::uint16_t>(kVblankInState) = 6;
    tail_06004e02();
    select_second_field();
}

// 0x06004edc: next state 0 / 6; VDP2 parameters from 0x060B9060, level-1 DMA, BGON.
void f_06004edc() {
    G<std::uint16_t>(kVblankInState) = 6;
    f_060159bc();
    hw::scu_dma2_from(0x060b9060);
    hw::scu_dma_go(1);
    G<undefined2>(0x25f80020) = G<undefined2>(0x060aa8e6);
}

// 0x06004f10: next state 0 / 6, then 0x060159dc.
void f_06004f10() {
    G<std::uint16_t>(kVblankInState) = 6;
    f_060159dc();
    select_second_field();
}

// 0x06004f18: next state 0 / 6; 0x060159dc, 0x06015fec, VDP2 parameters from 0x060B9000, level-1 DMA, BGON.
// In the race's one-field loop (D0007, game/rate.h) the same vblank-in then does the second field's work: the
// vblank-out state 6 (FBCR = 2, done; its pad read only in the debug full step, where a field stands for two) and
// state 0x26 (0x06004d50; its sky average only in the full step: one average a field at tick 60).
void f_06004f18() {
    G<std::uint16_t>(kVblankInState) = 6;
    f_060159dc();
    f_06015fec();
    hw::scu_dma2_from(0x060b9000);
    hw::scu_dma_go(1);
    G<undefined2>(0x25f80020) = G<undefined2>(0x060aa8e6);
    if (!rate::one_field()) return;
    f_060051a8();
    const bool full_step = !rate::halves();
    if (full_step && (G<byte>(0x060aa803) & 1)) f_06005a18();
    if (full_step) f_06015fec();
    f_06005934();
    hw::scu_dma2_from(0x060b9000);
    hw::vdp1_end_and_start_draw();
}

// 0x06004f54: as 0x06004f18 with 0x06016044 instead of 0x06015fec.
// In the two-player race's one-field loop (D0007 step 6, game/rate.h) the same vblank-in then does the second field's
// work, as 0x06004f18 does for the one-player race: the vblank-out state 6 (FBCR = 2, done; its pad read only in the
// debug full step) and state 0x32 (0x06004d94, in its order; its two sky averages only in the full step: one average
// a field at tick 60).
void f_06004f54() {
    G<std::uint16_t>(kVblankInState) = 6;
    f_060159dc();
    f_06016044();
    hw::scu_dma2_from(0x060b9000);
    hw::scu_dma_go(1);
    G<undefined2>(0x25f80020) = G<undefined2>(0x060aa8e6);
    if (!rate::one_field()) return;
    f_060051a8();
    const bool full_step = !rate::halves();
    if (full_step && (G<byte>(0x060aa803) & 1)) f_06005a18();
    f_06005934();
    if (full_step) f_06016044();
    hw::scu_dma2_from(0x060b9000);
    hw::vdp1_end_and_start_draw();
}

// 0x06004f6c: next states 0x12 / 0x04, then let VDP1 draw (tail 0x06004dbc).
undefined4 f_06004f6c() {
    G<std::uint16_t>(kVblankInState) = 0x1204;
    hw::vdp1_end_and_start_draw();
    return 0x101;
}

// 0x06004f74: next states 0 / 2.
void f_06004f74() { G<std::uint16_t>(kVblankInState) = 2; }

// 0x06004f7c: next states 0 / 4, then let VDP1 draw.
undefined4 f_06004f7c() {
    G<std::uint16_t>(kVblankInState) = 4;
    hw::vdp1_end_and_start_draw();
    return 0x101;
}

// 0x06004f84: next states 0x18 / 0x02.
void f_06004f84() { G<std::uint16_t>(kVblankInState) = 0x1802; }

// 0x06004f8c: next states 0x1A / 0x06, then the 0x06004e02 tail.
void f_06004f8c() {
    G<std::uint16_t>(kVblankInState) = 0x1a06;
    tail_06004e02();
}

// 0x06004f94: end of a VDP1 frame for states 0x16 / 0x1C (see 0x06004e34).
uint f_06004f94() {
    G<std::uint16_t>(kVblankInState) = 0x1604;
    hw::vdp1_force_end_if_drawing();
    if ((G<byte>(0x060aa806) & 1) == 0) {
        G<undefined2>(0x25d00004) = 0;
        G<undefined1>(0x060aa800) = 0x1c;
        return 0x1c;
    }
    G<byte>(0x060aa806) = G<byte>(0x060aa806) & 0xfe;
    G<undefined2>(0x25d00004) = 2;
    hw::scu_dma_go(0);
    return 0;
}

// 0x06004fd8: wait for a new frame (state 0x1C / 0x02) or start it (0x16 / 0x0A).
Ptr<undefined> f_06004fd8() {
    if ((G<byte>(0x060aa806) & 1) == 0) {
        G<std::uint16_t>(kVblankInState) = 0x1c02;
        return P<undefined>(0x1c02);
    }
    G<byte>(0x060aa806) = G<byte>(0x060aa806) & 0xfe;
    G<std::uint16_t>(kVblankInState) = 0x160a;
    hw::scu_dma_go(0);
    return P<undefined>(0);
}

}  // namespace stratos::game
