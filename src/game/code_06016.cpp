// Ported functions at 0x06016000-0x06016FFF: engine and pause sounds, the sound driver loader by variant and the
// sound command queues.
#include "game/functions.h"
#include "game/hw.h"
#include "game/rate.h"

namespace stratos::game {

namespace {
// The sound command table (8 bytes per command, copied to the driver's mailbox) and the two queues: command
// numbers at 0x060AAA14 (count, then up to 15 entries) and sound requests at 0x060AAA24 (same layout).
constexpr std::uint32_t kCommands = 0x060a1268;
constexpr std::uint32_t kQueue = 0x060aaa14;
constexpr std::uint32_t kRequests = 0x060aaa24;
constexpr std::uint32_t kMailbox = 0x25a00700, kMailboxEnd = 0x25a00780;
constexpr std::uint32_t kMailboxFlag = 0x25a004e0;
constexpr std::uint32_t kOptions = 0x06040062;  // saved options: bit 5 set = no engine sounds
}  // namespace

// 0x060163ec: a 2P car's engine sound (r14 / gbr = `block`, r13 = its sound state `sound`): while racing (+10 not 0)
// the request-2 check of 0x0601633c, 0x0601646c, 0x060165a4 and 0x06016998; then the driver words of car 0x060B0000
// at 0x25A007C0, of the other at 0x25A007E0 (as 0x0601633c).
void f_060163ec(uint block, uint sound) {
    if (G<short>(block + 10) != 0) {
        const short flags = G<short>(block + 178);
        if ((flags & 0xff) == 0 && flags != 0) G<byte>(block + 198) = byte(G<byte>(block + 198) | 1);
        if (G<byte>(block + 198) & 1) {
            const std::uint32_t sum = G<uint>(block + 60).get() + G<uint>(block + 64).get() +
                                      G<uint>(block + 68).get() + G<uint>(block + 72).get();
            if (std::int32_t(sum) >= 0x66555) {
                G<byte>(block + 198) = byte(G<byte>(block + 198) & 0xfe);
                f_06016fbc(2);
            }
        }
        f_0601646c(block);
        f_060165a4(block, sound);
        f_06016998(block, sound);
    }
    const std::uint32_t words = block == 0x060b0000 ? 0x25a007c0u : 0x25a007e0u;
    G<uint>(words) = (G<uint>(block + 140) >> 16) + 0x45u;
    std::uint32_t v = G<uint>(block + 160).get() << 4;
    v = ((v >> 16) | (v << 16)) << 1;
    if (!(16 > std::int32_t(v))) v = 15;
    G<uint>(words + 4) = v & 0xf;
}

// 0x06016998: a 2P car's gear sound every 8th frame (0x060AA168 + 1; not with bit 5 of 0x06040062): by the gear +250
// (0-7, else 8-9) the byte +7 of `sound` flips: 0 -> command 0x06016f24(2 for player 1's state 0x060AA012, else 1);
// 1 -> request 24 (player 1) or 32 (0x06016fbc).
void f_06016998(uint block, uint sound) {
    if (G<byte>(0x06040062) & 0x20) return;
    if (((G<uint>(0x060aa168) + 1) & 7) != 0) return;
    const bool player1 = sound == 0x060aa012;
    if (G<short>(block + 250) < 8) {
        if (G<byte>(sound + 7) == 0) return;
        G<byte>(sound + 7) = 0;
        f_06016f24(player1 ? 2 : 1);
    } else {
        if (G<byte>(sound + 7) != 0) return;
        G<byte>(sound + 7) = 1;
        f_06016fbc(player1 ? 24 : 32);
    }
}

// 0x0601633c: the player car's engine sound (r14 / gbr = car object `block`; no register inputs). State +8 == 2:
// the attract/demo sound sequence 0x06016ad4. Else by +10: 2 -> driver words 0x25A007C0 / 0x25A007C4 = 0x45 / 0;
// 0 -> only the driver words below; otherwise the sound events with r13 = 0x060AA012 (the car's sound state):
// bit 0 of +198 is set when byte +179 is 0 and +178 not; with it set and +60 + +64 + +68 + +72 >= 0x66555 it is
// cleared and request 2 made; then 0x0601646c, 0x06016588, 0x060165a4, and with +178 == 0 command 11 (0x40, 0),
// else 0x060167c0 and 0x06016858. Finally (all but +10 == 2) 0x25A007C0 = (+140 >> 16) + 0x45 and 0x25A007C4 =
// bits of +160 (rotated, at most 15).
void f_0601633c(uint block) {
    if (G<short>(block + 8) == 2) return f_06016ad4();
    const short mode = G<short>(block + 10);
    if (mode == 2) {
        G<uint>(0x25a007c0) = 0x45u;
        G<uint>(0x25a007c4) = 0u;
        return;
    }
    if (mode != 0) {
        constexpr std::uint32_t kSound = 0x060aa012;
        const short flags = G<short>(block + 178);
        if ((flags & 0xff) == 0 && flags != 0) G<byte>(block + 198) = byte(G<byte>(block + 198) | 1);
        if (G<byte>(block + 198) & 1) {
            const std::uint32_t sum = G<uint>(block + 60).get() + G<uint>(block + 64).get() +
                                      G<uint>(block + 68).get() + G<uint>(block + 72).get();
            if (std::int32_t(sum) >= 0x66555) {
                G<byte>(block + 198) = byte(G<byte>(block + 198) & 0xfe);
                f_06016fbc(2);
            }
        }
        f_0601646c(block);
        f_06016588(block);
        f_060165a4(block, kSound);
        if (G<std::int8_t>(block + 178) == 0) {
            f_06016f60(0x40, 0);
        } else {
            f_060167c0(block, kSound);
            f_06016858(block, kSound);
        }
    }
    engine_sound_words(block);
}

// 0x0601633c's end: the engine's driver words (levels, not events): 0x25A007C0 = (+140 >> 16) + 0x45, 0x25A007C4 =
// bits of +160 (rotated, at most 15). At tick 60 (D0007) the odd sub-step writes them too (the engine's pitch and load
// follow the car every step), when 0x0601633c would (+8 not 2, +10 not 2).
void engine_sound_words(uint block) {
    G<uint>(0x25a007c0) = (G<uint>(block + 140) >> 16) + 0x45u;
    std::uint32_t v = G<uint>(block + 160).get() << 4;
    v = ((v >> 16) | (v << 16)) << 1;
    if (!(16 > std::int32_t(v))) v = 15;
    G<uint>(0x25a007c4) = v & 0xf;
}

// 0x0601646c: the car's one-shot sounds (gbr = car object `block`). Bit 2 of +198: cleared, and 0x060AAA45 = 25
// when 0x060AAA44 is 0. Bit 1 (tested on the byte as first read, and stored back from it with bit 1 cleared):
// request 3 unless the driver's slot for sound 3 (0x06016f04) is busy. Then with +256 >= 0x1800 (bit 2 set again
// from 0xB000) a sound by the surface +246 (jump table at 0x060164C8): request 4 with word 0 or 30 (0x0601704c),
// request 4 with word 7/0 or 23/30 by |+192| in (0x1657, 0x30DE8], or request 2; each only while its slot is free.
void f_0601646c(uint block) {
    constexpr std::uint32_t kSlots = 0x060a1330;
    const std::int8_t first = G<std::int8_t>(block + 198);
    if (first & 4) {
        G<byte>(block + 198) = byte(first & 0xfb);
        if (G<std::int8_t>(0x060aaa44) == 0) G<byte>(0x060aaa45) = byte(25);
    }
    if (first & 2) {
        G<byte>(block + 198) = byte(first & 0xfd);
        if (f_06016f04(kSlots, 3) == 0) f_06016fbc(3);
    }
    // (At tick 60 a wall is found half a tick earlier, so the first depth is about half 30's: the gates read it doubled,
    // as a per-step difference; D0007, worker BE.)
    const std::int32_t load = rate::twice(G<int>(block + 256));
    if (load < 0x1800) return;
    if (load >= 0xb000) G<byte>(block + 198) = byte(G<byte>(block + 198) | 4);
    const std::int32_t surface = G<std::int8_t>(block + 246);
    const std::uint32_t at =
        0x060164c6 + std::uint32_t(std::int32_t(G<short>(0x060164c8 + std::uint32_t(surface) * 2)));
    // Request 4 with the word `word` while sound 4's slot is free.
    auto skid = [&](std::int32_t word) {
        if (f_06016f04(kSlots, 4) != 0) return;
        f_06016fbc(4);
        f_0601704c(undefined2(word));
    };
    // Request 4 with `fast` when |+192| is in (0x1657, 0x30DE8], else `slow`, while sound 4's slot is free.
    auto slide = [&](std::int32_t fast, std::int32_t slow) {
        if (f_06016f04(kSlots, 4) != 0) return;
        f_06016fbc(4);
        std::int32_t r = G<int>(block + 192);
        if (r < 0) r = std::int32_t(0u - std::uint32_t(r));
        std::int32_t word = slow;
        if (r > 0x1657 && !(r > 0x30de8)) word = fast;
        f_0601704c(undefined2(word));
    };
    switch (at) {
    case 0x060164e8: break;
    case 0x060164ec: skid(0); break;
    case 0x0601650c: skid(30); break;
    case 0x0601652c: slide(7, 0); break;
    case 0x06016532: slide(23, 30); break;
    case 0x0601656c:
        if (f_06016f04(kSlots, 2) == 0) f_06016fbc(2);
        break;
    default: unported(at);
    }
}

// 0x06016588: with +256 >= 0x4000 (gbr = car object `block`), count one at 0x060AFE68 + the course 0x060AA87E.
void f_06016588(uint block) {
    if (G<int>(block + 256) < 0x4000) return;
    const std::uint32_t p = 0x060afe68 + std::uint32_t(std::int32_t(G<short>(0x060aa87e)));
    G<byte>(p) = byte(G<byte>(p) + 1);
}

// 0x060165a4: the engine sound state machine (gbr = car object `block`, r13 = `sound`: +0 gear, +2 state, +4 the
// revs it last started from). With +178 == 0: state 0, command 5 with 6 and command 8 with 5. Otherwise every 4th
// frame (0x060AA168 & 3 == 0): a new gear +250 resets the state (command 5 with 6); then by gear and state (tables
// at 0x060165E4) with the revs +152: start (command 7 (0xC0, 0x40), state 2, request 25), follow the revs (command
// 7 with +152 >> 9 at most 125, or on a jump of more than 0x1333 state 4 and request 26), the gear change words
// (0x0601704c: 0x10F + bits of +212 in -15..16), request 7, a request from the 4-byte table at 0x06016794 by
// revs & 3, or request 30 (the latter when sound 30's slot is free and +148 > 0x5ED0).
void f_060165a4(uint block, uint sound) {
    constexpr std::uint32_t kSlots = 0x060a1330;
    auto idle = [&] {
        G<undefined2>(sound + 2) = 0;
        f_06016f24(6);
        f_06016f30(5);
    };
    auto pitch = [&] {  // +152 >> 9 (logical), at most 125
        std::int32_t p = std::int32_t(G<uint>(block + 152) >> 9);
        if (!(125 >= p)) p = 125;
        return p;
    };
    auto gear_word = [&] {  // 0x10F + the high half of +212 << 4, kept in -15..16
        std::int32_t w = short((G<uint>(block + 212).get() << 4) >> 16);
        if (!(16 >= w)) w = 16;
        if (!(w >= -15)) w = -15;
        return w + 0x10f;
    };
    auto jumped = [&](std::uint32_t revs) {  // |(ushort)+4 - revs| > 0x1333
        std::uint32_t d = std::uint32_t(G<ushort>(sound + 4).get()) - revs;
        if (std::int32_t(d) < 0) d = 0u - d;
        return std::int32_t(d) > 0x1333;
    };
    if (G<std::int8_t>(block + 178) == 0) return idle();
    if ((G<uint>(0x060aa168) & 3) != 0) return;
    const short gear = G<short>(block + 250);
    if (G<short>(sound) != gear) {
        G<short>(sound) = gear;
        G<undefined2>(sound + 2) = 0;
        f_06016f24(6);
    }
    const std::int32_t state = G<short>(sound + 2);
    const std::uint32_t table = G<uint>(0x060165e4 + std::uint32_t(std::int32_t(gear)) * 4);
    const std::uint32_t at = 0x060165e0 + std::uint32_t(std::int32_t(G<short>(table + std::uint32_t(state))));
    const std::uint32_t revs = G<uint>(block + 152);
    switch (at) {
    case 0x06016680:
        if (revs == 0) return idle();
        f_06016f50(undefined1(-64), 64);
        G<undefined2>(sound + 2) = 2;
        G<undefined2>(sound + 4) = undefined2(G<uint>(block + 152).get());
        f_06016fbc(25);
        break;
    case 0x0601669e: {
        if (revs == 0) return idle();
        const std::uint32_t now = G<uint>(block + 152);
        if (jumped(now)) {
            G<undefined2>(sound + 2) = 4;
            G<undefined2>(sound + 4) = undefined2(now);
            f_06016fbc(26);
        } else {
            f_06016f50(undefined1(-64), undefined1(pitch()));
        }
        break;
    }
    case 0x060166dc:
        if (revs == 0) return idle();
        f_06016f50(undefined1(-64), undefined1(pitch()));
        break;
    case 0x060166f6:
        if (revs == 0) return;
        f_0601704c(undefined2(gear_word()));
        G<undefined2>(sound + 2) = 2;
        G<undefined2>(sound + 4) = undefined2(G<uint>(block + 152).get());
        f_06016fbc(7);
        break;
    case 0x06016732: {
        if (revs == 0) return idle();
        if (f_06016f04(kSlots, 7) == 1) f_0601704c(undefined2(gear_word()));
        const std::uint32_t now = G<uint>(block + 152);
        if (jumped(now)) {
            G<undefined2>(sound + 4) = undefined2(now);
            f_06016fbc(G<undefined1>(0x06016794 + (now & 3)));
        }
        break;
    }
    case 0x060167a4:
        if (f_06016f04(kSlots, 30) == 1) return;
        if (!(G<int>(block + 148) > 0x5ed0)) return;
        [[fallthrough]];
    case 0x06016798:
        G<undefined2>(sound + 2) = 2;
        f_06016fbc(30);
        break;
    default: unported(at);
    }
}

// 0x060167c0: the gravel / skid repeat sound (gbr = car object `block`, r13 = `sound`): on frames with
// (0x060AA168 + 2) & 3 == 0 and any of bits 0xCC of +248: count down +6 of `sound`; at 0, with the speed +148 >
// 0x17B4, the pair of bytes of the table at 0x06016844 by bits 14..21 of the speed: +6 = (speed & 3) + the second,
// request the first + (speed & 3, 0 for 3).
void f_060167c0(uint block, uint sound) {
    if (((G<uint>(0x060aa168) + 2) & 3) != 0) return;
    if ((G<short>(block + 248) & 0xcc) == 0) return;
    const std::int8_t wait = G<std::int8_t>(sound + 6);
    if (wait != 0) {
        G<byte>(sound + 6) = byte(wait - 1);
        return;
    }
    const std::uint32_t speed = G<uint>(block + 148);
    if (!(std::int32_t(speed) > 0x17b4)) return;
    const std::uint32_t i = (((speed << 2) >> 16) & 0xff) << 1;
    const std::int32_t request = G<std::int8_t>(0x06016844 + i);
    const std::int32_t delay = G<std::int8_t>(0x06016845 + i);
    const std::int32_t low = std::int32_t(speed & 3);
    G<byte>(sound + 6) = byte(low + delay);
    f_06016fbc(undefined1(request + (low == 3 ? 0 : low)));
}

// 0x06016858: the engine loop by gear (gbr = car object `block`, r13 = `sound`), on frames with (0x060AA168 + 1) & 3
// == 0, from the jump table at 0x06016878 by +250: 0x060168c4 with base 72 or 92 (and +7 of `sound` in r0),
// command 11 (0x40, 0), or, with +7 clear, silence the engine (0x060168a4).
void f_06016858(uint block, uint sound) {
    if (((G<uint>(0x060aa168) + 1) & 3) != 0) return;
    const std::int32_t gear = G<short>(block + 250);
    const std::uint32_t at =
        0x06016872 + std::uint32_t(std::int32_t(G<short>(0x06016878 + std::uint32_t(gear) * 2)));
    const std::int32_t silenced = G<std::int8_t>(sound + 7);
    switch (at) {
    case 0x06016872: break;
    case 0x0601688c: f_060168c4(block, silenced, 72, sound); break;
    case 0x06016890: f_060168c4(block, silenced, 92, sound); break;
    case 0x06016894: f_06016f60(0x40, 0); break;
    case 0x0601689c:
        if (silenced == 0) f_060168a4(sound);
        break;
    default: unported(at);
    }
}

// 0x060168a4: silence a car's engine: the flag at +7 of its sound block `block` (r13), sound request 24 unless
// engine sounds are off, then commands 19 and 20.
void f_060168a4(uint block) {
    G<undefined1>(block + 7) = 1;
    if ((G<byte>(kOptions) & 0x20) == 0) f_06016fbc(24);
    f_06016f10(19);
    f_06016f10(20);
}

// 0x060168c4: the running engine (gbr = car object `block`, r0 `silenced` = +7 of the sound state `sound` (r13), r1
// `base`): after a silence restart it (0x060AA030 = 0x1C20, +7 = 0, request 23, commands 17 / 18); count 0x060AA030
// down, at 0 reload it and request 23; then command 11 with 0x40 and (+148 >> 12) + base, at most 125.
void f_060168c4(uint block, int silenced, int base, uint sound) {
    constexpr std::uint32_t kTimer = 0x060aa030;
    if (silenced != 0) {
        G<undefined2>(kTimer) = 0x1c20;
        G<undefined1>(sound + 7) = 0;
        f_06016fbc(23);
        f_06016918();
    }
    const std::int32_t left = std::int32_t(G<short>(kTimer)) - 1;
    G<undefined2>(kTimer) = undefined2(left);
    if (left == 0) {
        G<undefined2>(kTimer) = 0x1c20;
        f_06016fbc(23);
    }
    std::int32_t pitch = std::int32_t((G<uint>(block + 148) >> 12) + std::uint32_t(base));
    if (!(125 >= pitch)) pitch = 125;
    f_06016f60(0x40, undefined1(pitch));
}

// 0x06016918: queue sound commands 17 and 18.
void f_06016918() {
    f_06016f10(17);
    f_06016f10(18);
}

// 0x06016928: the sounds after a pause, by the cars' states (0x060B00FA / 0x060B06FA; 8 and 9 are the end of a
// race). Two-player mode (10): request 24 when a car has ended, unless engine sounds are off. Otherwise: when the
// car has ended, silence its engine (0x060168a4); else reload the 0x060AA030 timer, request 23 and queue 17 / 18.
// Then send the queue.
void f_06016928() {
    // The SH-2 code leaves r13 as its caller had it for 0x060168a4; at a pause that is car 0's sound block.
    constexpr std::uint32_t kCar0Sound = 0x060b0500;
    const short car0 = G<short>(0x060b00fa);
    if (G<short>(0x060aa860) == 10) {
        if ((G<byte>(kOptions) & 0x20) != 0) return;
        const short car1 = G<short>(0x060b06fa);
        if (car0 == 9 || car0 == 8 || car1 == 9) {
            f_06016fbc(24);
        } else if (car1 == 8) {
            // (the SH-2 code reaches the one-player tail here without having saved its return address)
            f_060168a4(kCar0Sound);
            f_060175a4();
        }
        return;
    }
    if (car0 == 9 || car0 == 8) {
        f_060168a4(kCar0Sound);
    } else {
        G<undefined2>(0x060aa030) = 0x1c20;
        f_06016fbc(23);
        f_06016918();
    }
    f_060175a4();
}

// 0x06016a10: the course's start sound: request (0x06016fbc) the byte of the table at 0x06016A1C indexed by the
// course 0x060AA87E.
void f_06016a10() {
    f_06016fbc(G<undefined1>(0x06016a1c + std::uint32_t(std::int32_t(G<short>(0x060aa87e)))));
}

// 0x06016a20: the race's first sounds: command 6 (0, 0x7F, 0); unless 0x060AA810 == 2: 0x060AA030 = 7200, request
// 23 and the driver words 0x25A007C0 / 0x25A007C4 = 0x45 / 0 (also 0x25A007E0 / 0x25A007E4 in mode 10); a flush;
// 0x060AA019 and 0x060AA02D = 1; command 11 with 0x40, 0 (0x06016f60) and a flush.
void f_06016a20() {
    f_06016f3c(0, 0x7f, 0);
    if (G<std::int8_t>(0x060aa810) != 2) {
        G<undefined2>(0x060aa030) = 0x1c20;
        f_06016fbc(23);
        if (G<short>(0x060aa860) == 10) {
            G<uint>(0x25a007e0) = 0x45u;
            G<uint>(0x25a007e4) = 0u;
        }
        G<uint>(0x25a007c0) = 0x45u;
        G<uint>(0x25a007c4) = 0u;
    }
    f_060175a4();
    G<byte>(0x060aa019) = byte(1);
    G<byte>(0x060aa02d) = byte(1);
    f_06016f60(0x40, 0);
    f_060175a4();
}

// 0x06016ad4: the attract-mode sound sequence (state byte 0x060AFE00, counter word 0x060AFE02; jump table at
// 0x06016AE4): 2 -> 4 with the counter from the table at 0x06016B04 by 0x060AA880; 4: count down, at 0 -> 6 with
// 0x060AAA45 = course + 38 and volume 0xC0; 6 -> 8; 8: when 0x060AAA44 is 0, back to 0 with command 5 (0) and
// volume 0xE0.
void f_06016ad4() {
    constexpr std::uint32_t kState = 0x060afe00;
    const std::int32_t state = G<std::int8_t>(kState);
    const std::uint32_t at =
        0x06016ae2 + std::uint32_t(std::int32_t(G<short>(0x06016ae4 + std::uint32_t(state))));
    switch (at) {
    case 0x06016af0: break;
    case 0x06016af4:
        G<byte>(kState) = byte(state + 2);
        G<short>(kState + 2) = G<short>(0x06016b04 + std::uint32_t(std::int32_t(G<short>(0x060aa880)))).get();
        break;
    case 0x06016b0c: {
        const std::int32_t left = std::int32_t(G<short>(kState + 2)) - 1;
        G<undefined2>(kState + 2) = undefined2(left);
        if (left != 0) break;
        G<byte>(kState) = byte(G<byte>(kState) + 2);
        G<byte>(0x060aaa45) = byte(G<short>(0x060aa87e) + 38);
        f_06016fa4(undefined1(-64));
        break;
    }
    case 0x06016b30: G<byte>(kState) = byte(state + 2); break;
    case 0x06016b38:
        if (G<std::int8_t>(0x060aaa44) != 0) break;
        G<byte>(kState) = 0;
        f_06016f24(0);
        f_06016fa4(undefined1(-32));
        break;
    default: unported(at);
    }
}

// 0x06016c3c: select sound driver variant `param_1` (0: SDDRVS.DAT, 2: P2SDDRVS.DAT, else ESDDRVS.DAT; names in
// the image): when it changes, stop the sound CPU, clear the driver area of sound RAM, load it and restart. Then the
// stereo/mono flag from the saved options.
byte f_06016c3c(int param_1) {
    if (G<char>(0x060aa80b) != param_1) {
        G<char>(0x060aa80b) = char(param_1);
        G<byte>(0x060aa803) = G<byte>(0x060aa803) & 0xfe;
        f_060051fc();
        f_06017a82();
        G<undefined1>(0x25b00400) = 2;
        fill_longs_down(0x25a0b000, 0, 0x2c00);
        const char variant = G<char>(0x060aa80b);
        f_0600f354(P<char>(variant == 2 ? 0x06016ce4 : variant == 0 ? 0x06016ccc : 0x06016cd8));
        f_060051fc();
        f_06017a5c();
        G<byte>(0x060aa803) = G<byte>(0x060aa803) | 1;
        G<byte>(0x25a004e1) = G<byte>(0x25a004e1) | 0x80;
    }
    G<byte>(0x25a00483) = G<byte>(0x25a00483) & 0x7f;
    if (G<byte>(0x06040062) & 0x20) G<byte>(0x25a00483) = G<byte>(0x25a00483) | 0x80;
    return G<byte>(0x25a00483);
}

// 0x06016cf4: load a sound set: driver variant 0, commands 23 and 1, `value` into command 4's data, command 4, the
// files of the zero-ended name list `files` (r8), reset the driver's tables (0x06016d90), commands `command_a`,
// `command_b` and 24, empty queues, volume 0xC0, then flush (0x060175a4).
void f_06016cf4(undefined1 value, int command_a, int command_b, Ptr<undefined1> commands, uint files) {
    f_06016c3c(0);
    f_06016d70(23, commands);
    f_06016d70(1, commands);
    commands[0x22] = value;
    f_06016d70(4, commands);
    for (std::uint32_t p = files; G<std::uint32_t>(p) != 0; p += 4) f_0600f354(G<Ptr<char>>(p));
    f_06016d90();
    f_06016d70(command_a, commands);
    f_06016d70(command_b, commands);
    f_06016d70(24, commands);
    G<undefined1>(kQueue) = 0;
    G<undefined1>(kRequests) = 0;
    f_06016fa4(0xc0);
    f_060175a4();
}

// 0x06016d70: send command `index` (8 bytes at `commands` + 8 * index) to the sound driver and wait until it is
// taken. Index 0 sends nothing.
void f_06016d70(int index, Ptr<undefined1> commands) {
    if (index == 0) return;
    const std::uint32_t entry = commands.addr + std::uint32_t(index) * 8;
    G<std::uint32_t>(kMailbox) = G<std::uint32_t>(entry);
    G<std::uint32_t>(kMailbox + 4) = G<std::uint32_t>(entry + 4);
    G<std::int8_t>(kMailboxFlag) = std::int8_t(-0x80);
    while (G<std::int8_t>(kMailboxFlag) & 0x80) hw::sound_driver_step();
}

// 0x06016d90: mark every entry of the driver's table at 0x25A00500 (8 bytes each, ended by 0xFF) with 0x80.
undefined4 f_06016d90() {
    std::uint32_t p = 0x25a00500;
    do {
        G<std::int8_t>(p + 4) = std::int8_t(-0x80);
        p += 8;
    } while (G<std::int8_t>(p) != -1);
    return 0xffffff80;
}

// 0x06016da4: load the race's sound set: driver variant 1 (2 in mode 10); command 23 (skipped in a Championship past
// its first course), command 1, `value` into command 4's data, command 4; the files of the zero-ended name list
// `files` (r8), then the car's engine file: mode 10 from the table 0x002992D0 by both transmissions (0x060AA80A *
// 12 + 0x060AA813 * 4; 0x00299360 for 2 / 2 in stereo), else from the table at 0x00299200 by 0x060AA80A, entry 2
// (0x060AA81B when 0x060AA811 is set); then commands 4, `command_a`, `command_b` and 24, empty queues and a flush
// (0x060175a4).
void f_06016da4(undefined1 value, int command_a, int command_b, Ptr<undefined1> commands, uint files) {
    f_06016c3c(G<short>(0x060aa860) == 10 ? 2 : 1);
    if (G<short>(0x060aa860) != 0 || G<short>(0x060aa87e) == 0) f_06016d70(23, commands);
    f_06016d70(1, commands);
    commands[0x22] = value;
    f_06016d70(4, commands);
    for (std::uint32_t p = files; G<std::uint32_t>(p) != 0; p += 4) f_0600f354(G<Ptr<char>>(p));
    std::uint32_t engine;
    if (G<short>(0x060aa860) == 10) {
        const std::int32_t first = G<std::int8_t>(0x060aa80a), second = G<std::int8_t>(0x060aa813);
        if ((G<byte>(0x06040062) & 0x20) != 0 && first + second * 4 == 10)
            engine = G<uint>(0x00299360);
        else
            engine = G<uint>((std::uint32_t(first) & 0xffff) * 12 + 0x002992d0 + std::uint32_t(second) * 4);
    } else {
        const std::uint32_t table = G<uint>(0x00299200 + std::uint32_t(std::int32_t(G<std::int8_t>(0x060aa80a))) * 4);
        const std::int32_t entry = G<std::int8_t>(0x060aa811) == 0 ? 2 : G<std::int8_t>(0x060aa81b);
        engine = G<uint>(table + std::uint32_t(entry) * 4);
    }
    f_0600f354(P<char>(engine));
    f_06016d70(4, commands);
    f_06016d70(command_a, commands);
    f_06016d70(command_b, commands);
    f_06016d70(24, commands);
    G<undefined1>(kQueue) = 0;
    G<undefined1>(kRequests) = 0;
    f_060175a4();
}

// 0x06016f04: the driver's status byte for sound `index` (r4): the byte at `table` (r0) + 4 * index picks a byte of
// 0x25A00780 (2 apart). Result r0 (sign-extended).
int f_06016f04(uint table, int index) {
    const std::int32_t slot = G<std::int8_t>(table + std::uint32_t(index) * 4);
    return G<std::int8_t>(0x25a00780 + std::uint32_t(slot) * 2);
}

// 0x06016f10: queue sound command `param_1` (the queue holds 15).
int f_06016f10(undefined1 param_1) {
    const int n = G<char>(kQueue);
    if (n == 0xf) return n;
    G<char>(kQueue) = char(n + 1);
    G<undefined1>(kQueue + 1 + std::uint32_t(n)) = param_1;
    return n + 1;
}

// 0x06016f24: set the data byte of command 5 (0x060A1268 + 42) to `value` and queue command 5.
void f_06016f24(undefined1 value) {
    G<undefined1>(0x060a1268 + 42) = value;
    f_06016f10(5);
}

// 0x06016f30: set the data byte of command 8 (0x060A1268 + 66) to `value` and queue command 8.
void f_06016f30(undefined1 value) {
    G<undefined1>(0x060a1268 + 66) = value;
    f_06016f10(8);
}

// 0x06016f3c: set the data of command 6 (three bytes) and queue it.
void f_06016f3c(undefined1 param_1, undefined1 param_2, undefined1 param_3) {
    G<undefined1>(kCommands + 50) = param_1;
    G<undefined1>(kCommands + 51) = param_2;
    G<undefined1>(kCommands + 52) = param_3;
    f_06016f10(6);
}

// 0x06016f50: set two data bytes of command 7 (0x060A1268 + 59 / + 61) and queue command 7.
void f_06016f50(undefined1 first, undefined1 second) {
    G<undefined1>(0x060a1268 + 59) = first;
    G<undefined1>(0x060a1268 + 61) = second;
    f_06016f10(7);
}

// 0x06016f60: set two data bytes of command 11 (0x060A12C3 / 0x060A12C5) and queue it.
void f_06016f60(undefined1 first, undefined1 second) {
    G<undefined1>(0x060a12c3) = first;
    G<undefined1>(0x060a12c5) = second;
    f_06016f10(11);
}

// 0x06016f70: copy the queued commands into the driver's mailbox (16 bytes apart, at most 8).
int f_06016f70() {
    const int n = G<char>(kQueue);
    if (n == 0) return 0;
    std::uint32_t q = kQueue + 1;
    std::uint32_t out = kMailbox;
    for (int left = n; left != 0; --left, out += 16) {
        if (out == kMailboxEnd) break;
        const std::uint32_t entry = kCommands + std::uint32_t(std::int32_t(G<std::int8_t>(q++))) * 8;
        G<std::uint32_t>(out) = G<std::uint32_t>(entry);
        G<std::uint32_t>(out + 4) = G<std::uint32_t>(entry + 4);
    }
    return n;
}

// 0x06016fa4: set both volume bytes of command 12 to `param_1` and queue commands 12 and 15.
void f_06016fa4(undefined1 param_1) {
    G<undefined1>(kCommands + 0x62) = param_1;
    G<undefined1>(kCommands + 0x63) = param_1;
    f_06016f10(0xc);
    f_06016f10(0xf);
}

// 0x06016fbc: queue sound request `param_1` (the queue holds 15).
int f_06016fbc(undefined1 param_1) {
    const int n = G<char>(kRequests);
    if (n == 0xf) return n;
    G<char>(kRequests) = char(n + 1);
    G<undefined1>(kRequests + 1 + std::uint32_t(n)) = param_1;
    return n + 1;
}

// 0x06016fd0: after the queued commands, write the queued sound requests into the mailbox (type 1 with the two
// words of their entry in the table at 0x060A1330), then the queued words at 0x060AAA36 (type 0x12, count at
// 0x060AAA34); empty both queues.
void f_06016fd0() {
    std::uint32_t out = kMailbox + std::uint32_t(std::int32_t(G<std::int8_t>(kQueue))) * 16;
    auto done = [] {
        G<undefined1>(kQueue) = 0;
        G<undefined1>(kRequests) = 0;
    };
    std::uint32_t q = kRequests + 1;
    for (int left = G<char>(kRequests); left != 0; --left, out += 16) {
        if (out == kMailboxEnd) return done();
        const std::uint32_t v = G<std::uint32_t>(0x060a1330 + std::uint32_t(std::int32_t(G<std::int8_t>(q++))) * 4);
        G<std::uint8_t>(out) = 1;
        G<std::uint16_t>(out + 2) = std::uint16_t(v >> 16);
        G<std::uint16_t>(out + 4) = std::uint16_t(v);
    }
    const int words = G<short>(0x060aaa34);
    if (words == 0) return done();
    std::uint32_t w = 0x060aaa36;
    for (int left = words; left != 0; --left, out += 16) {
        if (out == kMailboxEnd) return done();
        G<std::uint8_t>(out) = 0x12;
        G<std::uint16_t>(out + 2) = G<std::uint16_t>(w);
        w += 2;
    }
    G<short>(0x060aaa34) = 0;
    done();
}

}  // namespace stratos::game
