// Ported functions at 0x06015000-0x06015FFF: the in-memory byte-pair decompressor, the decompression list, and the
// VDP2 set-up of a scene.
#include "game/fixed.h"
#include "game/functions.h"
#include "game/hw.h"
#include "game/select_rate.h"

namespace stratos::game {

// 0x06015014: the lap end of the car `block` (gbr): with a crossing correction r13 (0x060150b4) and the last lap's
// record (+0x510 + (lap +200 - 1) * 4) under +680, the lap record and the lap start time +0x508 lose the correction
// (BCD, 0x06014ed4); a lap under the best +0x530 (0x060AA82E clear) becomes the best with bit 31 set; with +247 the
// lap end records (0x06014ce4); outside modes 6 and 10 (corrected path only) the lap time display (0x060121be).
// Returns r3 = block + 0x500 on every path.
uint f_06015014(uint block) {
    const std::uint32_t correction = f_060150b4(block);
    const std::uint32_t rec = block + 0x500;
    const auto update_best = [rec](std::int32_t lap) {
        if (lap < G<int>(rec + 48) && G<std::int8_t>(0x060aa82e) == 0) G<uint>(rec + 48) = std::uint32_t(lap) | 0x80000000u;
    };
    if (correction != 0) {
        const std::uint32_t record = rec + 16 + std::uint32_t(std::int32_t(G<short>(block + 200)) - 1) * 4;
        const std::uint32_t lap_time = G<uint>(record);
        if (std::int32_t(lap_time) < G<int>(block + 680)) {
            f_06014ed4(record, lap_time, correction);
            const std::uint32_t start = G<uint>(rec + 8);
            update_best(G<int>(record));
            f_06014ed4(rec + 8, start, correction);
            if (G<std::int8_t>(block + 247) != 0) f_06014ce4(block, rec);
            const std::int32_t mode = G<short>(0x060aa860);
            if (mode == 6 || mode == 10) return rec;
            f_060121be(block, std::uint32_t(std::int32_t(G<short>(block + 200)) - 1));
            return rec;  // (r13 = block + 0x500 left by 0x060121be)
        }
    }
    update_best(G<int>(rec + 16 + std::uint32_t(std::int32_t(G<short>(block + 200)) - 1) * 4));
    if (G<std::int8_t>(block + 247) != 0) f_06014ce4(block, rec);
    return rec;
}

// 0x060150b4: the crossing correction of the car `block` (gbr / r14) at its course point +96 (r13, 0..3): the
// car's (+24, +32) against the point's line in the 44-byte entries at 0x00293000 (cross product as a 64-bit sum)
// divided by the speed +148 times the per-course factor (0x0601513C by 0x060AA882, by +247 - 1) times 0x4CCD,
// rounded to a whole number and capped at 3; 0 when that divisor is 0.
uint f_060150b4(uint block) {
    const std::uint32_t table = G<uint>(0x0601513c + std::uint32_t(std::int32_t(G<short>(0x060aa882))));
    const std::int32_t factor = G<int>(table + std::uint32_t(std::int32_t(G<std::int8_t>(block + 247)) - 1) * 4);
    const std::int32_t scaled = sh2::fixmul(factor, 0x4ccd);
    const std::int32_t x = G<int>(block + 24);
    const std::int32_t z = G<int>(block + 32);
    const std::int32_t divisor = sh2::fixmul(G<int>(block + 148), scaled);
    if (divisor == 0) return 0;
    const std::uint32_t point = 0x00293000u + std::uint32_t(G<ushort>(block + 96)) * 44u;
    const std::int32_t ax = std::int32_t(G<uint>(point + 4) - std::uint32_t(x));
    const std::int32_t az = std::int32_t(G<uint>(point + 32) - std::uint32_t(z));
    const std::int32_t bx = std::int32_t(0u - (G<uint>(point + 28) - std::uint32_t(x)));
    const std::int32_t bz = std::int32_t(G<uint>(point + 8) - std::uint32_t(z));
    const std::int64_t sum = std::int64_t(std::uint64_t(std::int64_t(ax) * az) + std::uint64_t(std::int64_t(bx) * bz));
    std::uint32_t q = std::uint32_t(sh2::div64(sum, divisor));
    if (std::int32_t(q) < 0) q = 0u - q;
    if (std::int16_t(q & 0xffffu) < 0) q += 0x10000u;
    q >>= 16;
    return q < 4 ? q : 3u;
}

// 0x060151a4: the lap end of a two-player car `block` (gbr), as 0x06015014 without the lap display: the crossing
// correction is kept at +0x52C; with it and the last lap's record under +680 the record loses it, and unless the
// over-time byte +0x57E is set so does the lap start +0x508; a lap under the best +0x530 becomes the best with bit
// 31 set (no 0x060AA82E check); with +247 the lap end records (0x06014ce4). Returns r3 = block + 0x500.
uint f_060151a4(uint block) {
    const std::uint32_t correction = f_060150b4(block);
    const std::uint32_t rec = block + 0x500;
    G<uint>(rec + 44) = correction;
    const std::uint32_t record = rec + 16 + std::uint32_t(std::int32_t(G<short>(block + 200)) - 1) * 4;
    bool shift_start = false;
    if (correction != 0) {
        const std::uint32_t lap_time = G<uint>(record);
        if (std::int32_t(lap_time) < G<int>(block + 680)) {
            f_06014ed4(record, lap_time, correction);
            shift_start = G<std::int8_t>(rec + 126) == 0;
        }
    }
    const std::int32_t lap = G<int>(record);
    const std::uint32_t start = G<uint>(rec + 8);
    if (lap < G<int>(rec + 48)) G<uint>(rec + 48) = std::uint32_t(lap) | 0x80000000u;
    if (shift_start) f_06014ed4(rec + 8, start, correction);
    if (G<std::int8_t>(block + 247) != 0) f_06014ce4(block, rec);
    return rec;
}

namespace {
// 0x060152d8: the split at a checkpoint with the win count (0x060AA80E; `passed` the bits of 0x060AA307, already
// cleared). Both cars (3): only when their +96 words are equal, the car whose bit is set in 0x060AA309 (car 0 first;
// none: nothing) gets 0x060AA309 = 0, flash state +0x502 = 2 and +10 = 1. One car (car 0 for bit 0, else car 1): when
// 0x060AA309 has its bit, flash state 2, 0x060AA309 = the other car's bit if this one leads (+182 == 1), else 0,
// +10 = 1, then the times +0x528 / +0x52C: +0x52C = the difference +0x528 - +0x52C (0x06014ed4) unless +0x52C is 0 or
// the minutes byte of +0x528 equals the wins needed 0x060AA827 (then +0x52C = +0x528); +0x528 = 0. Without its bit,
// a leading car sets 0x060AA309 = the other car's bit.
void win_count_split(int passed) {
    constexpr std::uint32_t kFlash = 0x060aa309;
    if (passed == 3) {
        if (G<short>(0x060b0000 + 96) != G<short>(0x060b0600 + 96)) return;
        const byte bits = G<byte>(kFlash);
        std::uint32_t car;
        if (bits & 1) car = 0x060b0000;
        else if (bits & 2) car = 0x060b0600;
        else return;
        G<byte>(kFlash) = 0;
        G<byte>(car + 0x502) = 2;
        G<undefined2>(car + 10) = 1;
        return;
    }
    const std::uint32_t car = (passed & 1) != 0 ? 0x060b0000u : 0x060b0600u;
    const bool leads = G<std::int8_t>(car + 182) == 1;
    if ((G<byte>(kFlash) & std::uint32_t(passed)) == 0) {
        if (leads) G<byte>(kFlash) = byte(passed ^ 3);
        return;
    }
    const std::uint32_t rec = car + 0x500;
    G<byte>(rec + 2) = 2;
    G<byte>(kFlash) = leads ? byte(passed ^ 3) : 0;
    G<undefined2>(car + 10) = 1;
    const std::uint32_t a = G<uint>(rec + 40), b = G<uint>(rec + 44);
    if (b == 0 || std::int32_t(a >> 8) == std::int32_t(G<std::int8_t>(0x060aa827))) {
        G<uint>(rec + 40) = 0;
        G<uint>(rec + 44) = a;
        return;
    }
    G<uint>(rec + 40) = 0;
    f_06014ed4(rec + 44, a, b);
}
}  // namespace

// 0x06015224: the two-player split at a checkpoint (0x060AA307: bit 0 car 0, bit 1 car 1 passed one this frame, 3
// both; with the win count 0x060AA80E: 0x060152d8). The car that passed (car 0 for 3) compares its
// latest +0x548 and +0x554 entries (0x06014ec4 into +0x564; skipped when the second is 0 for a single car: then,
// unless its +0x502 is 2, just 0x060AA307 cleared). A positive split shows on this car (+0x502 = 2); otherwise with
// its +0x502 at 2 both cars' splits +0x564 are cleared, else the other car gets the split's size and shows it. Then
// request 1 and 0x060AA307 cleared.
uint f_06015224() {
    const byte passed = G<byte>(0x060aa307);
    if (passed == 0) return 0;
    if (G<std::int8_t>(0x060aa80e) != 0) {
        G<byte>(0x060aa307) = 0;
        win_count_split(passed);
        return 0;
    }
    const std::uint32_t car = (passed == 3 || (passed & 1) != 0) ? 0x060b0000u : 0x060b0600u;
    std::uint32_t rec = car + 0x500;
    const std::uint32_t a = G<uint>(G<uint>(rec + 72) - 4);
    const std::uint32_t b = G<uint>(G<uint>(rec + 84) - 4);
    if (passed != 3 && b == 0) {
        if (G<std::int8_t>(rec + 2) == 2) return 0;
        G<byte>(0x060aa307) = 0;
        return 0;
    }
    f_06014ec4(rec + 100, a, b);
    const std::int32_t split = G<int>(rec + 100);
    if (split <= 0) {
        if (G<std::int8_t>(rec + 2) == 2) {
            G<uint>(0x060b0564) = 0u;
            G<uint>(0x060b0b64) = 0u;
            f_06016fbc(1);
            G<byte>(0x060aa307) = 0;
            return 0;
        }
        rec = car == 0x060b0000 ? 0x060b0b00u : 0x060b0500u;
        G<uint>(rec + 100) = std::uint32_t(split) & 0x7fffffffu;
    }
    G<byte>(rec + 2) = 2;
    f_06016fbc(1);
    G<byte>(0x060aa307) = 0;
    return 0;
}

// 0x06015380: the end of the race step of the car `block` (r14 / gbr): with the time over (+10 == 2) and the speed
// +148 down to 0xD74 or less, the car stops: +245 = 10, the callback becomes 0x060063F0 (bit 0 of +0 kept) and
// 0x060AA300 = +182.
void f_06015380(uint block) {
    if (G<short>(block + 10) != 2) return;
    if (G<int>(block + 148) > 0x0d74) return;
    G<byte>(block + 245) = byte(10);
    G<uint>(block) = 0x060063f0u | (G<uint>(block) & 1);
    G<byte>(0x060aa300) = G<byte>(block + 182).get();
}

// 0x06015408: set up the course intro (scene; the next one is 0x06015510), Championship: display off; with bit 0 of
// 0x060AA825 straight to the race set-up 0x06010f0c instead. VDP2 set-up, bit 0 of 0x060AA806 cleared; from the
// disc the course's intro files (list by 0x060AA87E at 0x060156A0, 0x0600f550; biases from 0x06015690 and
// 0xFDE13F68); the course's lists (by 0x060AA87E from 0x06015680) and the common ones at 0x06015770; colour RAM
// from 0x060B8000 (SCU DMA level 1); a fade from 0x2FF to 0x1FF by -54; the handler 0x0601554c; bytes 0x060A0001 /
// 0x060A0013 = 2, BGON = 3; display on.
void f_06015408() {
    f_06005560();
    if ((G<byte>(0x060aa825) & 1) != 0) {
        G<uint>(0x060a001c) = 0x06010f0cu;
        f_06010f0c();
        return;
    }
    f_0600460c();
    G<byte>(0x060aa806) = byte(G<byte>(0x060aa806) & 0xfe);
    G<uint>(0x060a001c) = 0x06015510u;  // next scene
    const std::uint32_t course = std::uint32_t(G<short>(0x060aa87e));
    std::uint32_t bias = 0, common_bias = 0;
    if ((G<byte>(0x060aa803) & 0x10) != 0) {
        f_0600f550(int(G<uint>(0x060156a0 + course * 4).get()));
        bias = G<uint>(0x06015690 + course * 4);
        common_bias = 0xfde13f68u;
    }
    std::uint32_t list = G<uint>(0x06015680 + course * 4);
    list = f_060227c8(list, bias);
    list = f_06022816(list, bias);
    f_06022832(list, bias);
    list = f_060227c8(0x06015770, common_bias);
    list = f_060227e4(list, common_bias);
    f_06022832(list, common_bias);
    G<undefined4>(0x25fe0020) = 0x060b8000;  // level 1: source, destination, count, add, mode
    G<undefined4>(0x25fe0024) = 0x25f00000;
    G<undefined4>(0x25fe0028) = 0;
    G<undefined4>(0x25fe002c) = 0x101;
    G<undefined4>(0x25fe0034) = 7;
    G<undefined4>(0x25fe0030) = 0x100;
    G<undefined4>(0x25fe0030) = 0x101;
    while ((G<undefined4>(0x25fe007c).get() >> 8) & 1) {
    }
    f_0602253c(0x2ff, 0x1ff, -54);
    G<uint>(0x060aa178) = 0x0601554cu;
    G<byte>(0x060a0001) = byte(2);
    G<byte>(0x060a0013) = byte(2);
    G<undefined2>(0x25f80020) = 3;
    G<undefined2>(0x060aa8e6) = 3;
    f_0600553c();
}

// 0x060154ec: the course load between the intro's two halves (scene; the next one is 0x06015510 again): bit 0 of
// 0x060AA806 cleared, bytes 0x060A0001 / 0x060A0013 = 2, then the course data (0x060041f0).
void f_060154ec() {
    G<byte>(0x060aa806) = byte(G<byte>(0x060aa806) & 0xfe);
    G<byte>(0x060a0001) = byte(2);
    G<byte>(0x060a0013) = byte(2);
    G<uint>(0x060a001c) = 0x06015510u;
    f_060041f0();
}

// 0x06015510: the course intro's loop (scene): state 0x2804, the handler (0x060AA178), 0x06017580, the fade step
// (0x060225dc) and the frame wait with state 4, until bit 1 of 0x060AA803.
// At tick 60 (D0007) the loop takes one field a step: the handlers only wait for the fade (no counts), and the fade
// moves by half every step; one wait, in which vblank-in state 0x28 also does state 4's work (code_06004.cpp).
void f_06015510() {
    const bool one_field = enter_select_scene();
    do {
        G<undefined2>(0x060aa800) = 0x2804;
        call(G<uint>(0x060aa178));
        f_06017580();
        f_060225dc();
        if (one_field)
            select_step_end();
        else
            f_0600521c(4);
    } while ((G<byte>(0x060aa803) & 2) == 0);
    rate::leave_scene();
    G<byte>(0x060aa803) = byte(G<byte>(0x060aa803) & 0xfd);
}

// 0x0601554c: intro handler, the fade-in: once it ends, load the course (scene 0x060154ec, handler 0x06015594 for
// when the loop comes back) and sound command 6 (0, 0, 0x60), except in a Championship continued after the first
// course with 0x060AA810 == 2.
void f_0601554c() {
    if ((G<byte>(0x060aa803) & 0x20) != 0) return;
    G<uint>(0x060aa178) = 0x06015594u;
    G<uint>(0x060a001c) = 0x060154ecu;
    G<byte>(0x060aa803) = byte(G<byte>(0x060aa803) | 2);
    if (G<short>(0x060aa860) == 0 && G<char>(0x060aa810) == 2 && G<short>(0x060aa87e) != 0) return;
    f_06016f3c(0, 0, 0x60);
}

// 0x06015594: intro handler after the load: fade out from 0x1FF to 0x2FF by 8, then wait for it (0x060155a4).
void f_06015594() {
    G<uint>(0x060aa178) = 0x060155a4u;
    f_0602253c(0x1ff, 0x2ff, 8);
}

// 0x060155a4: intro handler, the fade-out: once it ends, on to the race set-up (0x06010f0c).
void f_060155a4() {
    if ((G<byte>(0x060aa803) & 0x20) != 0) return;
    G<byte>(0x060aa803) = byte(G<byte>(0x060aa803) | 2);
    G<uint>(0x060a001c) = 0x06010f0cu;
}

// 0x06015870: decompress the byte-pair stream at `param_1` (same format as the streamed decompressor 0x0600f884:
// a longword input count, then blocks of pair table, 16-bit packed count and packed bytes) into 16-bit words at
// `param_2`, each plus `param_3`. Returns the number of bytes written. The pair tables are at 0x060A7E00 / 0x060A7F00;
// the expansion stack is a 32-byte local on the Saturn (a host array here).
int f_06015870(Ptr<int> param_1, uint param_2, int param_3) {
    constexpr std::uint32_t left = 0x060a7e00, right = 0x060a7f00;
    std::uint32_t src = param_1.addr;
    std::uint32_t dst = param_2;
    const std::uint32_t add = std::uint32_t(param_3);
    std::uint32_t pending = 0;  // r14: the high byte of the word under construction
    std::uint8_t stack[256];
    auto get = [&]() -> std::int32_t { return G<std::int8_t>(src++); };
    std::uint32_t count = G<std::uint32_t>(src) + 1;
    src += 4;
    for (;;) {
        std::uint32_t run = std::uint8_t(get());
        if (--count == 0) break;
        for (std::uint32_t k = 0x100; k-- != 0;) G<std::uint8_t>(left + k) = std::uint8_t(k);
        std::uint32_t code = 0;
        for (;;) {
            if (std::int32_t(run) > 127) {
                code += run - 127;
                run = 0;
            }
            if (code == 0x100) break;
            for (std::int32_t k = 0; k <= std::int32_t(run); ++k, ++code) {
                const std::uint32_t l = std::uint8_t(get());
                --count;
                G<std::uint8_t>(left + code) = std::uint8_t(l);
                if (l != code) {
                    G<std::uint8_t>(right + code) = std::uint8_t(get());
                    --count;
                }
            }
            if (code == 0x100) break;
            run = std::uint8_t(get());
            --count;
        }
        const std::uint32_t hi = std::uint32_t(get());
        const std::uint32_t lo = std::uint8_t(get());
        std::uint32_t packed = ((hi << 8) | lo) & 0xffff;
        count -= 2;
        std::uint32_t sp = 0;
        for (;;) {
            std::uint32_t v;
            if (sp != 0) {
                v = stack[--sp & 0xff];
            } else {
                if (packed == 0) break;
                --packed;
                v = std::uint8_t(get());
                --count;
            }
            const std::uint32_t l = G<std::uint8_t>(left + v);
            if (l == v) {
                if ((dst & 1) == 0) {
                    pending = l << 8;
                } else {
                    pending = (pending | l) + add;
                    G<std::uint16_t>(dst - 1) = std::uint16_t(pending);
                }
                dst += 1;
            } else {
                stack[sp & 0xff] = G<std::uint8_t>(right + v);
                stack[(sp + 1) & 0xff] = std::uint8_t(l);
                sp += 2;
            }
        }
    }
    if (dst & 1) {
        pending += add;
        G<std::uint16_t>(dst - 1) = std::uint16_t(pending);
        dst += 1;
    }
    return int(dst - param_2);
}

// 0x06015978: decompress up to four entries of the list at 0x00299784 (12 bytes: source, destination, add), one per
// non-zero byte of `param_1`, low byte first.
undefined4 f_06015978(uint param_1) {
    undefined4 result = 0;
    for (int i = 0; i < 4; ++i, param_1 >>= 8) {
        const std::uint32_t n = param_1 & 0xff;
        result = n;
        if (n == 0) continue;
        const std::uint32_t e = 0x00299784 + n * 12;
        result = undefined4(f_06015870(G<Ptr<int>>(e), G<uint>(e + 4), G<int>(e + 8)));
    }
    return result;
}

// 0x060159dc: copy the scroll values at 0x060AA864 to VDP2: NBG0 / NBG1 X and Y (integer and fraction, 10.16) and
// the integer NBG2 / NBG3 X and Y (two 10-bit halves per longword, X in the high half).
void f_060159dc() {
    constexpr std::uint32_t src = 0x060aa864;
    G<std::uint32_t>(0x25f80070) = G<std::uint32_t>(src + 0) & 0x03ff0000;  // SCXIN0 / SCXDN0
    G<std::uint32_t>(0x25f80074) = G<std::uint32_t>(src + 4) & 0x03ff0000;  // SCYIN0 / SCYDN0
    G<std::uint32_t>(0x25f80080) = G<std::uint32_t>(src + 8) & 0x03ff0000;  // SCXIN1 / SCXDN1
    G<std::uint32_t>(0x25f80084) = G<std::uint32_t>(src + 12) & 0x03ff0000; // SCYIN1 / SCYDN1
    const std::uint32_t n2 = G<std::uint32_t>(src + 16) & 0x03ff03ff;
    G<std::uint16_t>(0x25f80092) = std::uint16_t(n2);        // SCYN2
    G<std::uint16_t>(0x25f80090) = std::uint16_t(n2 >> 16);  // SCXN2
    const std::uint32_t n3 = G<std::uint32_t>(src + 20) & 0x03ff03ff;
    G<std::uint16_t>(0x25f80096) = std::uint16_t(n3);        // SCYN3
    G<std::uint16_t>(0x25f80094) = std::uint16_t(n3 >> 16);  // SCXN3
}

namespace {
// The shared body of 0x06015fec / 0x0601604c: average the rotation parameters at `params` (r8) with the new values
// at `values` (r3): the angle at +40 (with +8, a 10.16 value wrapping at 0x400: when the two are more than half
// a turn apart the old one is moved up a turn) and the values at +0, +4, +12 (with +12, +16, +20); +16 gets the new
// +0.
void average_rotation(std::uint32_t params, std::uint32_t values) {
    std::int32_t angle = G<std::int32_t>(params + 40);
    const std::int32_t target = G<std::int32_t>(values + 8);
    std::int32_t diff = angle - target;
    if (diff < 0) diff = -diff;
    if (diff > 0x02000000) angle += 0x04000000;
    G<std::uint32_t>(params + 40) = std::uint32_t((target + angle) >> 1) & 0x03ff0000;
    const std::int32_t x = (G<std::int32_t>(params + 0) + G<std::int32_t>(values + 12)) >> 1;
    G<std::int32_t>(params + 0) = x;
    G<std::int32_t>(params + 4) = (G<std::int32_t>(params + 4) + G<std::int32_t>(values + 16)) >> 1;
    G<std::int32_t>(params + 12) = (G<std::int32_t>(params + 12) + G<std::int32_t>(values + 20)) >> 1;
    G<std::int32_t>(params + 16) = x;
}
}  // namespace

// 0x06015f6c: the next frame's rotation parameters at `out` (r14) from the camera (slot 0x060AA9B0, 0x06015f6e).
void f_06015f6c(uint out) { f_06015f6e(0x060aa9b0, out); }

// 0x06015f6e: rotation parameters from the camera slot `camera` (r13) into `out` (r14), both angles negated when
// 0x060AA82E is set: +8 = the camera's heading (+22, a 16-bit angle; its top 10 bits, a 10.16 value) added to +24,
// wrapped at 0x400; +12/+16/+20 = the cosine, -sine and sine of half the pitch (+24; 1, 0, 0 when it is 0).
void f_06015f6e(uint camera, uint out) {
    const bool mirrored = G<byte>(0x060aa82e) != 0;
    std::int32_t heading = std::int32_t(G<ushort>(camera + 22).get());
    if (mirrored) heading = -heading;
    const std::uint32_t turn = (std::uint32_t(heading) & 0xffffffc0u) << 10;
    G<uint>(out + 8) = (turn + G<uint>(out + 24)) & 0x03ff0000u;
    std::int32_t pitch = G<short>(camera + 24);
    if (mirrored) pitch = -pitch;
    std::int32_t c = 0x10000, ns = 0, s = 0;
    if (pitch != 0) {
        SatStack frame;
        const Ptr<int> sc = frame.alloc<int>(2);
        f_06018058(uint(-(pitch >> 1)), sc);
        s = sc[0];
        c = sc[1];
        ns = -s;
    }
    G<int>(out + 12) = c;
    G<int>(out + 16) = ns;
    G<int>(out + 20) = s;
}

// 0x06015fbc: take the new rotation parameter value at 0x060AA9F8 into block A at 0x060B9044 at once (no averaging).
void f_06015fbc() { G<undefined4>(0x060b9044) = G<undefined4>(0x060aa9f8).get(); }

// 0x06015fc8: the slot's 7 rotation parameter longwords (0x060AA9F4) kept as last frame's (0x060AAAE4).
void f_06015fc8() { f_06005674(7, 0x060aa9f4, 0x060aaae4); }

// 0x06015fd4: the rotation parameters made last frame (7 longwords at 0x060AAAE4) into the slot `slot` (r14) +4,
// the new value taken at once (0x06015fbc), and the next frame's made at 0x060AAAE0 (0x06015f6c).
void f_06015fd4(uint slot) {
    f_06005674(7, 0x060aaae4, slot + 4);
    f_06015fbc();
    f_06015f6c(0x060aaae0);
}

// 0x06015fec: average rotation parameter block A (0x060B901C) with the new values at 0x060AA9F0.
void f_06015fec() { average_rotation(0x060b901c, 0x060aa9f0); }

// 0x06016044: two players: as 0x06015fec, then block B (0x060B909C) with the second view's values at 0x060AAAA4.
void f_06016044() {
    f_06015fec();
    average_rotation(0x060b909c, 0x060aaaa4);
}

// 0x06015e40: VDP2 set-up of the menus: PNCR = 0xC00C, BGON (and its shadow) = 0x1F, the 24-longword rotation
// parameter template at 0x0029819C into both blocks (0x060B9000 / 0x060B9060), level-2 DMA source 0x060B9000,
// word 0x060B9044 = 0x200, then the 0x60 bytes of block A to the end of VDP2 VRAM by SCU DMA level 2 (waited for)
// and RAMCTL's low bits = 0xE0 (bits 0x3300 kept).
void f_06015e40() {
    G<undefined2>(0x25f80038) = 0xc00c;
    G<undefined2>(0x25f80020) = 0x1f;
    G<undefined2>(0x060aa8e6) = 0x1f;
    f_06005674(24, 0x0029819c, 0x060b9000);
    f_06005674(24, 0x0029819c, 0x060b9060);
    G<undefined4>(0x060aaa10) = 0x060b9000;
    G<undefined2>(0x060b9044) = 0x200;
    G<undefined4>(0x25fe0040) = 0x060b9000;
    G<undefined4>(0x25fe0044) = 0x25e7ff00;
    G<undefined4>(0x25fe0048) = 0x60;
    G<undefined4>(0x25fe004c) = 0x101;
    G<undefined4>(0x25fe0054) = 7;
    G<undefined4>(0x25fe0050) = 0x100;
    G<undefined4>(0x25fe0050) = 0x101;
    while ((G<undefined4>(0x25fe007c).get() >> 8) & 0x10) {
    }
    G<undefined2>(0x25f8000e) = undefined2((G<undefined2>(0x25f8000e).get() & 0x3300) | 0xe0);
}

// 0x06015b08: copy the 12 window-position words at 0x060AA8A0 to the VDP2 registers WPSX0..WPEY1 / LWTA
// (0x25F800C0-0x25F800D6).
void f_06015b08() {
    for (std::uint32_t i = 0; i < 24; i += 2) G<ushort>(0x25f800c0 + i) = G<ushort>(0x060aa8a0 + i).get();
}

// 0x06015b80: VDP2 set-up of a scene: rotation and window registers, the line windows by mode (0x060AA860; or
// 0x06013aec in mode 2 of 0x060AA810), the parameter blocks from PRGDATA (0x0029819C) with the course's scroll
// values, sent to the end of VDP2 VRAM by level-2 DMA; then the colour RAM mode bits of RAMCTL.
void f_06015b80() {
    G<undefined2>(0x25f80034) = 0x8203;
    G<undefined2>(0x25f80038) = 0xc00c;
    G<undefined2>(0x25f800f0) = 0x202;
    G<undefined2>(0x25f800f2) = 0x202;
    G<undefined2>(0x25f800f4) = 0x202;
    G<undefined2>(0x25f800f6) = 0x202;
    G<undefined2>(0x25f800f8) = 0x604;
    G<undefined2>(0x25f800fa) = 0x606;
    G<undefined2>(0x25f800fc) = 2;
    const short mode = G<short>(0x060aa860);
    if (G<char>(0x060aa810) == 2) {
        f_06013aec();
    } else {
        const std::uint32_t w = 0x06015d90 + std::uint32_t(std::int32_t(mode)) * 4;
        G<undefined2>(0x25f800c0) = G<undefined2>(w);
        G<undefined2>(0x25f800c2) = G<undefined2>(w + 2);
        G<undefined2>(0x25f800c4) = G<undefined2>(w + 4);
        G<undefined2>(0x25f800c6) = G<undefined2>(w + 6);
        G<undefined2>(0x25f800c8) = 0x100;
        G<undefined2>(0x25f800ca) = 0x48;
        G<undefined2>(0x25f800cc) = 0x1b0;
        G<undefined2>(0x25f800ce) = 0x58;
    }
    const std::uint32_t off = std::uint32_t(std::int32_t(G<short>(0x060aa882)));
    std::uint32_t bytes;
    if (G<short>(0x060aa860) == 10) {
        G<undefined2>(0x25f800d6) = 0x83;
        G<undefined2>(0x25f800b0) = 3;
        fill_copy_longs(0x0029819c, 0x060b9000, 0x18);
        fill_copy_longs(0x0029819c, 0x060b9080, 0x18);
        const std::uint32_t a = G<std::uint32_t>(0x06015e10 + off), b = G<std::uint32_t>(0x06015e20 + off);
        const std::uint32_t c = G<std::uint32_t>(0x06015e30 + off);
        G<std::uint32_t>(0x060b90c4) = a;
        G<std::uint32_t>(0x060b90c8) = b;
        G<std::uint32_t>(0x060aaaac) = a;
        G<std::uint32_t>(0x060aaabc) = c;
        const std::uint32_t d = G<std::uint32_t>(0x06015de0 + off), e = G<std::uint32_t>(0x06015df0 + off);
        const std::uint32_t f = G<std::uint32_t>(0x06015e00 + off);
        G<std::uint32_t>(0x060b9044) = d;
        G<std::uint32_t>(0x060b9048) = e;
        G<std::uint32_t>(0x060aa9f8) = d;
        G<std::uint32_t>(0x060aaa08) = f;
        bytes = 0xe0;
    } else {
        G<undefined2>(0x25f800d2) = 0x88;
        fill_copy_longs(0x0029819c, 0x060b9000, 0x18);
        const std::uint32_t a = G<std::uint32_t>(0x06015dc0 + off), b = G<std::uint32_t>(0x06015dd0 + off);
        G<std::uint32_t>(0x060b9044) = a;
        G<std::uint32_t>(0x060b9048) = b;
        G<std::uint32_t>(0x060aa9f8) = a;
        G<std::uint32_t>(0x060aaa08) = a;
        G<std::uint32_t>(0x060aaae8) = a;
        G<std::uint32_t>(0x060aaaf8) = a;
        bytes = 0x60;
    }
    G<undefined4>(0x25fe0040) = 0x060b9000;  // level 2: parameter blocks to the end of VDP2 VRAM
    G<undefined4>(0x25fe0044) = 0x25e7ff00;
    G<undefined4>(0x25fe0048) = bytes;
    G<undefined4>(0x25fe004c) = 0x101;
    G<undefined4>(0x25fe0054) = 7;
    G<undefined4>(0x25fe0050) = 0x100;
    G<undefined4>(0x25fe0050) = 0x101;
    while ((G<undefined4>(0x25fe007c).get() >> 8) & 0x10) {
    }
    G<undefined2>(0x25f8000e) = undefined2((G<undefined2>(0x25f8000e).get() & 0x3300) | 0xe0);
}

}  // namespace stratos::game
