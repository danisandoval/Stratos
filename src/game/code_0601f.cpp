// Ported functions at 0x0601F000-0x0601FFFF: camera data load and the default game settings.
#include "game/fixed.h"
#include "game/functions.h"
#include "game/lib.h"
#include "game/rate.h"
#include "game/select_rate.h"

namespace stratos::game {

namespace {
constexpr std::uint32_t kHook = 0x060d0020;
constexpr std::uint32_t kCount = 0x060d009c;
constexpr std::uint32_t kRoll = 0x060d01c0;  // the staff roll: +0 the page, +4 fields left on it, +8 fields a page
constexpr std::uint32_t kZoom = 0x060d008a;  // the staff roll camera's focal value
}  // namespace

// 0x0601f048: the staff roll's cars and camera: the player car's slave callback 0x060066F8, the cars' callbacks
// (0x06005e84), the objects (0x06006214), the camera hook (0x06005e20), the positions (0x060067d0); the camera hook
// 0x0601f4ae in slot 0x060AA9B0, then again 0x06005e84, 0x06005e20, 0x06006668, 0x060067d0, 0x0600cad0,
// 0x0600602c and the sound 0x0600585c(0).
void f_0601f048() {
    G<undefined1>(0xfffffe92) = 0x11;
    G<uint>(0x060b0000 + 4) = 0x060066f8u;
    f_06005e84();
    f_06006214();
    f_06005e20();
    f_060067d0();
    G<uint>(0x060aa9b0) = 0x0601f4aeu;
    f_06005e84();
    f_06005e20();
    f_06006668();
    f_060067d0();
    f_0600cad0();
    f_0600602c();
    f_0600585c(0);
}

// 0x0601f0a0: the staff roll's loop (scene): state 0x2404, 0x06017580, the frame counters (0x060AA168, 0x060AA004),
// 0x060225dc, the sound fade (0x06017374), the hook (0x0601dbe4), CCR = 0x11, the frame (0x06005b78), the pads'
// presses cleared and the frame wait with state 0x26; until bit 1 of 0x060AA803 is set. Then 0x060AA80D bit 0 set,
// 0x060AA825 bit 0 cleared, 0x060AA810 = 0 and the next scene from 0x060D0024.
// At tick 60 (D0007) the loop takes one field a step, as the race's (code_06011.cpp): the frame counters, the sound
// fade and the hook (the roll's pages and counts, in 30 Hz frames) on the even sub-step, the colour fade (half moves)
// and the frame every step; one wait, in which vblank-in state 0x24 also does state 0x26's work.
// The roll replays the player's own extra stage (its pad words from 0x060AFE0C), so it takes the rate that race was
// recorded at, whatever the GAME LOGIC setting is now: with the odd steps' words (game/lib.h, odd_pad_*) the one-field
// loop, which plays the race again step for step; a recording made at 30 keeps the 30 Hz loop. Either other way
// leaves the line within a few seconds (its even words alone through 60 Hz physics; a 60 Hz recording's even words
// through 30 Hz physics: 1 unit off after 145 fields, median 459 units). A recording at 30 clears the odd words of
// each word it writes (0x06008568), so none are left from an earlier extra stage.
void f_0601f0a0() {
    bool odd_words = false;
    for (std::uint32_t k = 0; k < 4 && !odd_words; ++k) {
        OddPad side;
        odd_words = odd_pad_find(G<uint>(0x060afe00 + 12) + 2 * k, side);
    }
    rate::enter_recorded_scene(odd_words);
    if (rate::one_field()) {
        do {
            G<undefined2>(0x060aa800) = 0x2404;
            f_06017580();
            if (rate::full()) {
                G<uint>(0x060aa168) = G<uint>(0x060aa168) + 1;
                G<ushort>(0x060aa004) = ushort(G<ushort>(0x060aa004) + 1);
            }
            f_060225dc();
            if (rate::full()) {
                f_06017374();
                f_0601dbe4();
            }
            G<undefined1>(0xfffffe92) = 0x11;
            {
                // The replay's start countdown 0x06013e50 runs in the car's draw callback 0x060066f8 and counts
                // calls (its wait and zooms are in 30 Hz frames), so on the odd step the car draws through
                // 0x06006848, the same callback without it: the car starts on the race's step.
                constexpr std::uint32_t kDraw = 0x060b0000 + 4;
                const std::uint32_t draw = G<uint>(kDraw);
                const bool swap = !rate::full() && (draw & ~1u) == 0x060066f8u;
                if (swap) G<uint>(kDraw) = 0x06006848u | (draw & 1u);
                f_06005b78();
                if (swap && G<uint>(kDraw) == (0x06006848u | (draw & 1u))) G<uint>(kDraw) = draw;
            }
            G<undefined2>(0x060aa994) = 0;
            G<undefined2>(0x060aa99a) = 0;
            rate::end_step();
            while (G<std::uint8_t>(0x060aa800) != 0) wait_field();
        } while ((G<byte>(0x060aa803) & 2) == 0);
    } else {
        do {
            G<undefined2>(0x060aa800) = 0x2404;
            f_06017580();
            G<uint>(0x060aa168) = G<uint>(0x060aa168) + 1;
            G<ushort>(0x060aa004) = ushort(G<ushort>(0x060aa004) + 1);
            f_060225dc();
            f_06017374();
            f_0601dbe4();
            G<undefined1>(0xfffffe92) = 0x11;
            f_06005b78();
            G<undefined2>(0x060aa994) = 0;
            G<undefined2>(0x060aa99a) = 0;
            f_0600521c(0x26);
        } while ((G<byte>(0x060aa803) & 2) == 0);
    }
    rate::leave_scene();
    G<byte>(0x060aa803) = byte(G<byte>(0x060aa803) & 0xfd);
    G<byte>(0x060aa80d) = byte(G<byte>(0x060aa80d) | 1);
    G<byte>(0x060aa825) = byte(G<byte>(0x060aa825) & 0xfe);
    G<byte>(0x060aa810) = byte(0);
    G<uint>(0x060a001c) = G<uint>(0x060d0024).get();  // next scene
}

// 0x0601f230 (hook): the staff roll's start. The SH-2 code compares the count's address (always above 60) where it
// means the count, so on the first call: count 0, the roll's page time from the race time (0x0601f2e8, 0x0601f3f0),
// then the hook 0x0601f25e.
void f_0601f230() {
    G<uint>(kCount) = G<uint>(kCount) + 1u;
    G<uint>(kCount) = 0u;
    f_0601f3f0(int(f_0601f2e8()));
    G<uint>(kHook) = 0x0601f25eu;
}

// 0x0601f25e (hook): while no fade runs (0x060AA9EA == 0), the roll's next field (0x0601f404); past the last page
// the hook 0x0601f27a.
void f_0601f25e() {
    if (G<short>(0x060aa9ea) != 0) return;
    if (f_0601f404()) G<uint>(kHook) = 0x0601f27au;
}

// 0x0601f27a (hook): fade out (0 to 255 by 12), the sound fade (0x0601734c(10)), the hook 0x0601f29c with its count
// at 0; then that hook at once.
void f_0601f27a() {
    f_0602253c(0, 0xff, 12);
    f_0601734c(10);
    G<uint>(kHook) = 0x0601f29cu;
    G<uint>(kCount) = 0u;
    f_0601f29c();
}

// 0x0601f29c (hook): count up; at 60 end the loop (bit 1 of 0x060AA803).
void f_0601f29c() {
    const std::int32_t count = G<int>(kCount) + 1;
    G<int>(kCount) = count;
    if (!(0x3c > count)) G<byte>(0x060aa803) = byte(G<byte>(0x060aa803) | 2);
}

// 0x0601f2e8: the staff roll's length in fields from the race time (BCD minutes, seconds and hundredths at
// 0x060AFE55..57): minutes * 1800 + seconds * 30 + hundredths * 0.3, at most 0xA8C, plus 90.
uint f_0601f2e8() {
    constexpr std::uint32_t kTime = 0x060afe54;
    std::uint32_t t = std::uint32_t(f_0601d740(G<byte>(kTime + 1))) * 0x708u;
    t += std::uint32_t(f_0601d740(G<byte>(kTime + 2))) * 30u;
    t += std::uint32_t((std::uint64_t(std::uint32_t(f_0601d740(G<byte>(kTime + 3)))) * 0x4ccccccdu) >> 32);
    if (!(0xa8cu > t)) t = 0xa8c;
    return t + 90;
}

// 0x0601f32a: the staff data: from the disc STAFF.MAP (file list 0x0601F378), else from the cartridge (0x400
// longwords from 0x02EA1000 to 0x002BE000, the font 0x06015870 to 0x25E20040); then the colours (0x0601d694:
// 0x80 longwords from 0x002BE864 to 0x060B8200 and 0x20 from 0x002BEA64 to 0x060B8400).
void f_0601f32a() {
    if ((G<byte>(0x060aa803) & 0x10) == 0) {
        f_0601d644(0x02ea1000, 0x002be000, 0x400);
        f_06015870(P<int>(0x02ea2000), 0x25e20040, 0);
    } else {
        f_0600f550(0x0601f378);
    }
    f_0601d694(P<undefined4>(0x002be864), P<undefined4>(0x060b8200), 0x80);
    f_0601d694(P<undefined4>(0x002bea64), P<undefined4>(0x060b8400), 0x20);
}

// 0x0601f3ac: load the camera data to 0x002A2000: from the disc (file list at 0x0601F3D4: CAMERA.DAT) when bit 4 of
// 0x060AA803 is set, else by DMA from the cartridge area (0x02EA0000, a development set-up).
undefined4 f_0601f3ac() {
    if ((G<byte>(0x060aa803) & 0x10) == 0) return f_0601d644(0x02ea0000, 0x002a2000, 0x400);
    return undefined4(f_0600f550(0x0601f3d4));
}

// 0x0601f3f0: start the staff roll: `frames` (r4) / 11 fields a page (+4, +8), page 0 (0x0601f42a).
void f_0601f3f0(int frames) {
    const std::int32_t per_page = sh2::mul_high(frames, 0x1745d174);
    G<int>(kRoll + 8) = per_page;
    G<int>(kRoll + 4) = per_page;
    G<int>(kRoll) = 0;
    f_0601f42a();
}

// 0x0601f404: one field of the staff roll: when the page's fields run out, the next page (0x0601f42a). Whether the
// page is past the last (above 10; T).
bool f_0601f404() {
    const std::int32_t left = G<int>(kRoll + 4) - 1;
    G<int>(kRoll + 4) = left;
    if (!(left > 0)) {
        G<int>(kRoll + 4) = G<int>(kRoll + 8).get();
        G<int>(kRoll) = G<int>(kRoll) + 1;
        f_0601f42a();
    }
    return G<int>(kRoll) > 10;
}

// 0x0601f42a: draw the staff roll's page (+0): the name table at 0x25E3C000 cleared (0x380 longwords), then the
// page's lines (list from the pointers at 0x002BE000, ended by a word -1; each line at a word boundary) by 0x0601f460.
void f_0601f42a() {
    for (std::uint32_t a = 0x25e3c000; a < 0x25e3ce00; a += 4) G<uint>(a) = 0u;
    std::uint32_t line = G<uint>(0x002be000 + std::uint32_t(G<int>(kRoll)) * 4);
    while (G<short>(line) != -1) {
        line = f_0601f460(line, 0x25e3c000);
        if (line & 1) ++line;
    }
}

// 0x0601f460: draw a staff roll line `entry` (r4: word offset from `base`, word character bias, text ended by 0)
// into the name table at `base` (r5): each character's glyph (0x0601f484, from character 32 on). Returns the address
// after the text's 0 (r0).
uint f_0601f460(uint entry, uint base) {
    std::uint32_t dst = base + std::uint32_t(std::int32_t(G<short>(entry)));
    const std::int32_t add = G<short>(entry + 2);
    std::uint32_t text = entry + 4;
    for (;;) {
        const std::int32_t c = G<std::int8_t>(text);
        ++text;
        if (c == 0) return text;
        dst += f_0601f484(c - 32, dst, add);
    }
}

// 0x0601f484: draw glyph `glyph` (r4; pointers at 0x002BE450: word width, word rows, then the character numbers) at
// `dst` (r5) in the 64-cell-wide name table, each number plus `add` (r6). Returns its width in bytes (r0).
uint f_0601f484(int glyph, uint dst, int add) {
    std::uint32_t src = G<uint>(0x002be450 + std::uint32_t(glyph) * 4);
    const std::int32_t width = G<short>(src), rows = G<short>(src + 2);
    src += 4;
    for (std::int32_t r = rows; r != 0; --r, dst += 0x80) {
        std::uint32_t at = dst;
        for (std::int32_t c = width; c != 0; --c, at += 2, src += 2) G<short>(at) = short(G<short>(src) + add);
    }
    return std::uint32_t(width) << 1;
}

// 0x0601f4ae (camera hook, slot `slot` in r14 / GBR): the staff roll camera's start: focal value 0x200, its point
// (0x0601f51c) aimed at the car (0x0601f542), the hook 0x0601f4c8 with +58 = 0; then that hook at once.
void f_0601f4ae(Ptr<int> m, uint slot) {
    G<short>(kZoom) = 0x200;
    {
        SatStack frame;
        const Ptr<uint> point = frame.alloc<uint>(1);
        f_0601f51c(point);
        f_0601f542(point[0].get(), slot);
    }
    G<uint>(slot) = 0x0601f4c8u;
    G<short>(slot + 58) = 0;
    f_0601f4c8(m, slot);
}

// 0x0601f4c8 (camera hook): the focal value by the pad (0x0601f66c), the camera point of the car's sector (0x0601f51c)
// by its kind (table at 0x0601F4DC): 0 the chase view (0x0600fc5c), 1 a fixed point aimed at the car (0x0601f4e8), 2
// a fixed point and angles (0x0601f4f8).
void f_0601f4c8(Ptr<int>, uint slot) {
    f_0601f66c();
    SatStack frame;
    const Ptr<uint> point = frame.alloc<uint>(1);
    const std::int32_t kind = f_0601f51c(point);
    const std::uint32_t target = G<uint>(0x0601f4dc + std::uint32_t(kind) * 4);
    switch (target) {
    case 0x0601f4e8: f_0601f4e8(point[0].get(), slot); break;
    case 0x0601f4f8: f_0601f4f8(point[0].get(), slot); break;
    case 0x0600fc5c: f_0600fc5c(slot); break;
    default: unported(target);
    }
}

// 0x0601f4e8: the camera at the point `point` (r1) aimed at the car (0x0601f542), its ground (0x0600fd34), the
// matrix (0x0601f56e).
void f_0601f4e8(uint point, uint slot) {
    f_0601f542(point, slot);
    f_0600fd34(slot);
    f_0601f56e(slot);
}

// 0x0601f4f8: the camera at the point `point` (r1) with its angles (words +12, +14, +16), its ground (0x0600fd34),
// the matrix (0x0601f56e).
void f_0601f4f8(uint point, uint slot) {
    G<int>(slot + 8) = G<int>(point).get();
    G<int>(slot + 12) = G<int>(point + 4).get();
    G<int>(slot + 16) = G<int>(point + 8).get();
    G<short>(slot + 20) = G<short>(point + 12).get();
    G<short>(slot + 22) = G<short>(point + 14).get();
    G<short>(slot + 24) = G<short>(point + 16).get();
    f_0600fd34(slot);
    f_0601f56e(slot);
}

// 0x0601f51c: the camera point of the car's sector (word 0x060B0060) in camera set 0x060D0089 (8 bytes each at
// 0x002A2000: the sector-to-point bytes, the point list of word pairs: kind, offset): returns the kind (r0) and the
// point's address (r1, into `point`).
int f_0601f51c(Ptr<uint> point) {
    const std::uint32_t set = 0x002a2000 + std::uint32_t(G<std::int8_t>(0x060d0089)) * 8;
    const std::uint32_t sectors = G<uint>(set), list = G<uint>(set + 4);
    const std::int32_t index = G<std::int8_t>(sectors + std::uint32_t(std::int32_t(G<short>(0x060b0060))));
    const std::uint32_t entry = list + std::uint32_t(index) * 4;
    point[0] = list + std::uint32_t(std::int32_t(G<short>(entry + 2)));
    return G<short>(entry);
}

// 0x0601f542: the camera (slot `slot`, r14) at the point `point` (r1), aimed at the car (0x0601ba6c to 0x060B0018):
// +20 the pitch, +22 minus the heading, +24 = 0.
void f_0601f542(uint point, uint slot) {
    G<int>(slot + 8) = G<int>(point).get();
    G<int>(slot + 12) = G<int>(point + 4).get();
    G<int>(slot + 16) = G<int>(point + 8).get();
    SatStack frame;
    const Ptr<int> heading = frame.alloc<int>(1);
    const int r0 = f_0601ba6c(P<int>(slot + 8), P<int>(0x060b0018), heading);
    G<short>(slot + 20) = short(-r0);
    G<short>(slot + 22) = short(-heading[0].get());
    G<short>(slot + 24) = 0;
}

// 0x0601f56e: the view matrix of the camera slot `slot` (r14): the identity (0x06017d18; mirrored by 0x06017f34)
// turned about X and Y by the words +20, +22 and moved by minus the position (+8..+16), copied to the slave's.
void f_0601f56e(uint slot) {
    const Ptr<int> m = P<int>(f_06017d18());
    if (G<byte>(0x060aa82e) != 0) f_06017f34(m);
    f_06017f76(m, G<short>(slot + 20));
    f_06017fc2(m, G<short>(slot + 22));
    f_06017dbc(m, -G<int>(slot + 8), -G<int>(slot + 12), -G<int>(slot + 16));
    f_06017d88(m, P<int>(0x060d1800));
}

// 0x0601f66c: the staff roll camera's focal value by the pad (0x0601f680), set in both projection blocks.
void f_0601f66c() {
    f_0601f680(kZoom);
    f_06018684(G<short>(kZoom));
}

// 0x0601f680: with buttons 0x2010 held on pad 1 (0x060AA990), button 0x80 raises the focal value at `zoom` (r13)
// by 16 to at most 0x300, else button 8 lowers it by 16 to at least 0xE0.
void f_0601f680(uint zoom) {
    const std::uint32_t pad = G<ushort>(0x060aa990);
    if ((pad & 0x2010) != 0x2010 || !rate::full()) return;  // (16 a 30 Hz frame at tick 60; D0007)
    if (pad & 0x80) {
        std::int32_t v = G<short>(zoom) + 16;
        if (v > 0x300) v = 0x300;
        G<short>(zoom) = short(v);
    } else if (pad & 0x8) {
        std::int32_t v = G<short>(zoom) - 16;
        if (0xe0 > v) v = 0xe0;
        G<short>(zoom) = short(v);
    }
}

// 0x0601f6d0: the focal value 0xE0 in both projection blocks (0x06018684).
void f_0601f6d0() { f_06018684(0xe0); }

// 0x0601f844: default game settings (cold start): options in the backup area at 0x06040012-0x0604003D and the
// related work values.
undefined4 f_0601f844() {
    G<undefined2>(0x060a88c0) = 0;
    G<undefined2>(0x06040012) = 1;
    G<undefined2>(0x06040014) = 1;
    G<undefined2>(0x06040016) = 1;
    G<undefined2>(0x060a887a) = 0;
    G<undefined2>(0x0604001a) = 0;
    G<undefined2>(0x06040020) = 0;
    G<undefined2>(0x06040026) = 0;
    G<undefined2>(0x06040028) = 0;
    G<undefined1>(0x060a88ee) = 0x7f;
    G<undefined1>(0x060a88ef) = 0x7f;
    G<undefined1>(0x060a88f0) = 0x7f;
    G<undefined1>(0x0604002a) = 0;
    for (std::uint32_t a = 0x0604002d; a <= 0x0604003a; ++a) G<undefined1>(a) = 0;
    G<undefined1>(0x0604003b) = 3;
    G<undefined1>(0x0604003c) = 0;
    G<undefined1>(0x0604003d) = 0;
    return 0;
}

namespace {
// The menu lists' source addresses are where the data sits on the cartridge; booted from the disc (bit 4 of
// 0x060AA803) the selection screens' data is loaded elsewhere and each source is biased by 0xFDE40200.
std::uint32_t select_bias() { return (G<byte>(0x060aa803) & 0x10) != 0 ? 0xfde40200u : 0u; }
}  // namespace

// 0x0601f6e0: start the countdown of the selection screens: `seconds` (0x060A88B6), one tick every `frames` frames
// (0x060A88B8 and its reload 0x060A88BA); the countdown's frame (0x060215dc) and digits (0x0601f770).
void f_0601f6e0(short seconds, short frames) {
    G<short>(0x060a88b6) = seconds;
    G<short>(0x060a88b8) = frames;
    G<short>(0x060a88ba) = frames;
    f_060215dc();
    f_0601f770();
}

// 0x0601f714: one frame of the countdown: every reload frames one second less and the digits redrawn; returns -1
// once it has run out (sound 0x28 when it reaches -1), else 0.
// At tick 60 (D0007) it counts on the even sub-step only, so the countdown lasts as long as at 30.
int f_0601f714() {
    if (!rate::full()) return 0;
    const short frames = short(G<short>(0x060a88b8) - 1);
    G<short>(0x060a88b8) = frames;
    if (frames != 0) return 0;
    G<short>(0x060a88b8) = G<short>(0x060a88ba).get();
    const short seconds = G<short>(0x060a88b6);
    if (seconds != 0) {
        G<short>(0x060a88b6) = short(seconds - 1);
        if (seconds - 1 != -1) {
            f_0601f770();
            return 0;
        }
        f_06016fbc(0x28);
    }
    return -1;
}

// 0x0601f770: draw the countdown (0x060A88B6) as two digits at 0x25E3A0CA (tens) and 0x25E3A0D0 (ones); the
// remainder goes to 0x060A88C0.
void f_0601f770() {
    const std::uint32_t bias = select_bias();
    int rest = G<short>(0x060a88b6);
    int tens = 0;
    do {
        rest -= 10;
        ++tens;
    } while (rest > 10);
    G<short>(0x060a88c0) = short(rest);
    if (rest == 10) ++tens;
    if (rest < 0) --tens;
    f_0601f7ec(tens, 0x25e3a0ca, bias);
    int ones = G<short>(0x060a88c0);
    if (ones == 10) ones = 0;
    if (ones < 0) ones += 10;
    f_0601f7ec(ones, 0x25e3a0d0, bias);
}

// 0x0601f7ec: draw the digit `digit` at `dst`: its name block from the table at 0x0601F81C (plus `bias`, r13), the
// character numbers offset by 0x1FEC + 20 * (digit + 1) (0x0601d938).
void f_0601f7ec(int digit, uint dst, uint bias) {
    const std::uint32_t src = G<uint>(0x0601f81c + std::uint32_t(digit) * 4) + bias;
    std::uint32_t add = 0x1fec;
    for (int n = digit; n >= 0; --n) add += 20;
    f_0601d938(src, dst, add);
}

// 0x0601f978: set up the game select, Championship or Practice (scene; the next one is 0x0601fac4): display off, VDP2 set-up, sound
// 0x060173ac(0, 40), the VDP1 command area cleared (0x060181b8), priorities, the screen (0x0602169c) and an
// 11-second countdown at 60 frames a tick; the selection state cleared, the analog pad's centre (0x060A88EE) from
// the saved game (0x06040010); fade in from 255 to 0 by -34; display on.
void f_0601f978() {
    f_06005560();
    f_06005310();
    f_0600460c();
    f_06015e40();
    f_060173ac(0, 40);
    G<uint>(0x060a001c) = 0x0601fac4u;  // next scene
    f_0601d6c8();
    f_060181b8();
    G<undefined2>(0x25f800f8) = 0x306;
    G<undefined2>(0x25f800fa) = 0x606;
    G<undefined2>(0x25f800fc) = 4;
    f_0602169c();
    f_0601f6e0(11, 60);
    G<undefined2>(0x060a88bc) = 12;
    G<undefined2>(0x060a88a4) = 0;
    G<undefined2>(0x060a8810) = 0;
    G<undefined2>(0x060a8878) = 0;
    G<undefined2>(0x060a88ea) = 0;
    G<undefined2>(0x060aa860) = 0;
    G<undefined2>(0x060aa87e) = 0;
    G<byte>(0x060aa80a) = byte(0);
    G<byte>(0x060aa809) = byte(0);
    G<byte>(0x060aa81b) = byte(2);
    G<byte>(0x060aa820) = byte(2);
    G<byte>(0x060aa811) = byte(0);
    G<byte>(0x060aa82e) = byte(0);
    G<byte>(0x060a88ee) = byte(G<ushort>(0x06040010) & 0xff);
    f_0602253c(0xff, 0, -34);
    f_0600553c();
}

// 0x0601fac4: the game select's loop (scene): state 0x0E04, the handler (0x060A8800), 0x06017580; the loop
// ends once no fade is pending (bit 5 of 0x060AA803), frame wait with state 4. Cancelled (0x060A88EA == -1): back
// to the menus (0x06022894, 0x060AA80D = 1); else 0x060AA860 from the game (Practice, 1, becomes 2) and the
// next screen 0x06020010.
// At tick 60 (D0007) the loop takes one field a step: the handler runs every step (its fades in half moves; the
// countdown 0x0601f714 and the blink 0x0601ff0c count on the even sub-step); one wait, in which vblank-in state 0x0E
// also does state 4's work (code_06004.cpp).
void f_0601fac4() {
    G<uint>(0x060a8800) = 0x0601fb44u;
    const bool one_field = enter_select_scene();
    do {
        G<undefined2>(0x060aa800) = 0xe04;
        call(G<uint>(0x060a8800));
        f_06017580();
        if ((G<byte>(0x060aa803) & 0x20) == 0) G<byte>(0x060aa803) = byte(G<byte>(0x060aa803) | 2);
        G<undefined2>(0x060aa994) = 0;
        if (one_field)
            select_step_end();
        else
            f_0600521c(4);
    } while ((G<byte>(0x060aa803) & 2) == 0);
    rate::leave_scene();
    G<byte>(0x060aa803) = byte(G<byte>(0x060aa803) & 0xfd);
    if (G<short>(0x060a88ea) == -1) {
        G<uint>(0x060a001c) = 0x06022894u;
        G<byte>(0x060aa80d) = byte(1);
        return;
    }
    const short game = G<short>(0x06040010);
    G<short>(0x060aa860) = game == 1 ? short(2) : game;
    G<uint>(0x060a001c) = 0x06020010u;
}

// 0x0601fb44: game select handler, the fade-in: once it ends, go to the choice (0x0601fb6e) and prepare the fade
// out (0 to 255 by 34; it runs only when a handler steps it).
void f_0601fb44() {
    f_060225dc();
    if ((G<byte>(0x060aa803) & 0x20) == 0) {
        G<uint>(0x060a8800) = 0x0601fb6eu;
        f_0602253c(0, 0xff, 34);
    }
}

// 0x0601fb6e: game select handler, the choice: the countdown running out confirms (0x0601fc4e, sound 0x2A). With
// the analog pad (bit 2 of 0x060AA803) its axis (0x060AA99C, centre 127, dead zone 30; at the centre the saved
// choice 0x060A88EE) picks; else button 0x8000 picks Practice (0x0601fdd0) and 0x4000 Championship (0x0601fd60). Then
// 0x06024a48; button 0x100 cancels (0x060A88EA = -1, sound command 6 (0, 0, 0x30), the fade out runs), A, B or C
// (0xE00) confirms.
void f_0601fb6e() {
    if (f_0601f714() == -1) {
        f_0601fc4e();
        f_06016fbc(0x2a);
        return;
    }
    if ((G<byte>(0x060aa803) & 4) != 0) {
        const int axis = int(G<byte>(0x060aa99c)) - 127;
        if (axis > 30) {
            f_0601fdd0();
        } else if (-30 > axis) {
            f_0601fd60();
        } else if (axis == 0) {
            if (G<char>(0x060a88ee) == 0) {
                f_0601fd60();
            } else {
                f_0601fdd0();
            }
        }
        G<int>(0x060a8810) = G<short>(0x060aa994);
    } else {
        const int pressed = G<short>(0x060aa994);
        G<int>(0x060a8810) = pressed;
        if (pressed & 0x8000) {
            f_0601fdd0();
            return;
        }
        if (pressed & 0x4000) {
            f_0601fd60();
            return;
        }
    }
    f_06024a48();
    const int pressed = G<int>(0x060a8810);
    if (pressed & 0x100) {
        G<short>(0x060a88ea) = -1;
        f_06016f3c(0, 0, 0x30);
        G<uint>(0x060a8800) = 0x060225dcu;
    } else if (pressed & 0xe00) {
        f_0601fc4e();
        f_06016fbc(0x2a);
    }
}

// 0x0601fc4e: confirm the game: the blink of the chosen panel (target 0x060A8860, size 0x060A8864, the two
// sources 0x060A8868 / 0x060A886C, bias 0x060A8870), by the jump table at 0x0601FD58 indexed by 0x06040010; then
// the fade out (0x060A8874 = 0x060225dc) after the blink (0x0601fea4).
void f_0601fc4e() {
    const std::uint32_t bias = select_bias();
    switch (G<uint>(0x0601fd58 + std::uint32_t(G<short>(0x06040010)) * 4)) {
    case 0x0601fd20:
        G<uint>(0x060a8860) = 0x060b8800u;
        G<uint>(0x060a8864) = 0x30u;
        G<uint>(0x060a8868) = 0x0240df54u;
        G<uint>(0x060a886c) = 0x0240e014u;
        break;
    case 0x0601fd3c:
        G<uint>(0x060a8860) = 0x060b8a00u;
        G<uint>(0x060a8864) = 0x2du;
        G<uint>(0x060a8868) = 0x02410e38u;
        G<uint>(0x060a886c) = 0x02410ef8u;
        break;
    default: unported(G<uint>(0x0601fd58 + std::uint32_t(G<short>(0x06040010)) * 4));
    }
    G<uint>(0x060a8870) = bias;
    G<uint>(0x060a8874) = 0x060225dcu;
    G<uint>(0x060a8800) = 0x0601fea4u;
}

// 0x0601fd60: pick Championship: 0x060AA87E, 0x060AA860, 0x060A88A4 and the saved game 0x06040010 = 0; the
// cursor frame moves (cleared at 0x25E28658, the list at 0x0601FDA8).
void f_0601fd60() {
    G<undefined2>(0x060aa87e) = 0;
    G<undefined2>(0x060aa860) = 0;
    G<undefined2>(0x060a88a4) = 0;
    G<undefined2>(0x06040010) = 0;
    const std::uint32_t bias = select_bias();
    f_06022784(0, 0x25e28658, 0x00130012);
    std::uint32_t list = f_06022864(0x0601fda8, bias);
    f_06022832(list, bias);
}

// 0x0601fdd0: pick Practice: 0x060A88A4 = 1, 0x060AA860 = 2, the saved game 0x06040010 = 1; the cursor frame
// moves (cleared at 0x25E2860C, the list at 0x0601FE7C).
void f_0601fdd0() {
    G<undefined2>(0x060a88a4) = 1;
    G<undefined2>(0x060aa860) = 2;
    G<undefined2>(0x06040010) = 1;
    const std::uint32_t bias = select_bias();
    f_06022784(0, 0x25e2860c, 0x00130012);
    std::uint32_t list = f_06022864(0x0601fe7c, bias);
    f_06022832(list, bias);
}

// 0x0601fea4: selection handler, the blink starts: the countdown digits cleared (unless 0x060A8902 is 1), a blink
// step every 2 frames from phase 1 (0x0601ff0c).
void f_0601fea4() {
    if (G<char>(0x060a8902) != 1) {
        f_0601d986(0, P<undefined2>(0x25e3a0ca), 0x00030003);
        f_0601d986(0, P<undefined2>(0x25e3a0d0), 0x00030003);
    }
    G<undefined2>(0x060a88b8) = 2;
    G<undefined2>(0x060a88c0) = 1;
    G<uint>(0x060a8800) = 0x0601ff0cu;
}

// 0x0601ff0c: selection handler, the blink: every 2 frames the panel alternates between its two sources (phase
// 0x060A88C0, plus 2 on the course screen, 0x060A8878 == 2; jump table at 0x0601FF74): longword copies (0x0601d694),
// or on the course screen a name block (0x0601d938) and a clear (0x0601d986); after 0x060A88BC steps the next
// handler (0x060A8874).
// At tick 60 (D0007) it counts on the even sub-step only: the blink keeps its 30 Hz pace.
void f_0601ff0c() {
    if (!rate::full()) return;
    const std::uint32_t dst = G<uint>(0x060a8860), size = G<uint>(0x060a8864);
    const std::uint32_t first = G<uint>(0x060a8868), second = G<uint>(0x060a886c), bias = G<uint>(0x060a8870);
    const short frames = short(G<short>(0x060a88b8) - 1);
    G<short>(0x060a88b8) = frames;
    if (frames != 0) return;
    G<undefined2>(0x060a88b8) = 2;
    int phase = G<short>(0x060a88c0);
    if (G<short>(0x060a8878) == 2) phase += 2;
    switch (const std::uint32_t at = G<uint>(0x0601ff74 + std::uint32_t(phase) * 4)) {
    case 0x0601ff88:
        f_0601d694(P<undefined4>(first + bias), P<undefined4>(dst), int(size));
        G<undefined2>(0x060a88c0) = 1;
        break;
    case 0x0601ff9c:
        f_0601d694(P<undefined4>(second + bias), P<undefined4>(dst), int(size));
        G<undefined2>(0x060a88c0) = 0;
        break;
    case 0x0601ffb0:
        f_0601d938(first + bias, dst, size);
        G<undefined2>(0x060a88c0) = 1;
        break;
    case 0x0601ffc4:
        f_0601d986(0, P<undefined2>(dst), second);
        G<undefined2>(0x060a88c0) = 0;
        break;
    default: unported(at);
    }
    const short steps = short(G<short>(0x060a88bc) - 1);
    G<short>(0x060a88bc) = steps;
    if (steps == 0) G<uint>(0x060a8800) = G<uint>(0x060a8874).get();
}

}  // namespace stratos::game
