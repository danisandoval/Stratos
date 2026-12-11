// Ported functions at 0x06013000-0x06013FFF: VDP2 window positions and the screen effects run from the mode
// dispatcher (screens shown, NBG0 scroll position, and their timers).
#include "game/functions.h"
#include "game/rate.h"

namespace stratos::game {

// 0x0601308c: the race message of the car `car` (GBR) in the 4 x 4 cells at 0x25E3D2A8 (none when 0x060AA82E is
// set): the word +242 is the message (high byte) and its timer (low byte). A new message (timer 0) is drawn from
// the 16-byte cell list 0x00298DF8 + 16 x (message - 1) (plus 0x407A, doubled), its sound byte to 0x060AAA45 and
// the word set to 45; then the timer counts down and the cells are cleared at 0. Cleared at once when +197 is 0.
void f_0601308c(uint car) {
    if (G<char>(0x060aa82e) != 0) return;
    const std::int32_t word = G<short>(car + 242);
    if (word == 0) return;
    const Ptr<undefined2> cells = P<undefined2>(0x25e3d2a8);
    if (G<char>(car + 197) == 0) {
        G<byte>(car + 243) = 0;
        f_06005840(0, cells, 4, 4, 0x80);
        return;
    }
    std::uint32_t timer = std::uint32_t(word) & 0xff;
    if (timer != 0) {
        --timer;
        G<byte>(car + 243) = byte(timer);
        if (timer == 0) f_06005840(0, cells, 4, 4, 0x80);
        return;
    }
    const std::uint32_t message = std::uint32_t(word) >> 8;
    G<byte>(0x060aaa45) = byte(message);
    G<short>(car + 242) = 45;
    f_0600575c(P<byte>(0x00298df8 + ((message - 1) << 4)), cells, 4, 4, 0x80, 0x407a);
}

// 0x060130e4: clear a 4 x 4 block of VDP2 cells at 0x25E3D2A8 (rows 0x80 apart).
void f_060130e4(undefined4 value) { f_06005840(value, P<undefined2>(0x25e3d2a8), 4, 4, 0x80); }

// 0x0601310c: the race start countdown (gbr / r14 = car object `block`; r4 the matrix `m`; r2 `state` = 0x060AA178:
// +0 the state 0, 2, .. 10, +4 its timer): the state's handler from the word offsets at 0x06013120 (from
// 0x06013118), then its model drawn (0x06010710) with the r5 / r6 the handler left.
void f_0601310c(uint block, uint state, Ptr<int> m) {
    const std::uint32_t at = 0x06013118 + std::uint32_t(std::int32_t(G<short>(0x06013120 + G<uint>(state))));
    CountdownStep step{};
    switch (at) {
    case 0x0601312c: step = f_0601312c(block, state); break;
    case 0x06013158: step = f_06013158(state); break;
    case 0x06013184: step = f_06013184(state); break;
    case 0x060131a4: step = f_060131a4(state); break;
    case 0x060131c4: step = f_060131c4(block, state); break;
    case 0x06013200: step = f_06013200(block, state); break;
    default: unported(at);
    }
    f_06010710(m, step.digit, step.t);
}

// 0x0601312c: countdown state 0 (gbr = car object `block`; r2 `state`): the course's start sound (0x06016a10),
// +245 = 4, state 2 with the wait 104 frames when the byte 0x060AA01A is set, else 25; leaves r5 = 3, r6 = 0.
CountdownStep f_0601312c(uint block, uint state) {
    f_06016a10();
    G<byte>(block + 245) = byte(4);
    G<uint>(state) = 2u;
    G<uint>(state + 4) = G<std::int8_t>(0x060aa01a) != 0 ? 104u : 25u;
    return {3, 0};
}

// 0x06013158: countdown state 2 (r2 `state`): count the wait down; at 0: bit 6 of 0x060AA803 set, bit 3 of
// 0x060AA994 cleared, sound byte 0x060AAA45 = 32, state 4 with the timer 0. Leaves r5 = 3, r6 = 0.
CountdownStep f_06013158(uint state) {
    if (!rate::full()) return {3, 0};  // (the wait counts 30 Hz frames at tick 60; D0007)
    const std::uint32_t left = G<uint>(state + 4) - 1u;
    if (left == 0) {
        G<std::uint8_t>(0x060aa803) = std::uint8_t(G<std::uint8_t>(0x060aa803) | 0x40);
        G<std::uint8_t>(0x060aa994) = std::uint8_t(G<std::uint8_t>(0x060aa994) & 0xf7);
        G<std::uint8_t>(0x060aaa45) = 32;
        G<uint>(state) = 4u;
    }
    G<uint>(state + 4) = left;
    return {3, 0};
}

namespace {
// The countdown's zoom timer (r2 `state` +4) + 0x800; true when it passes `limit` (the state ends). At tick 60 (D0007)
// + 0x400 a step, so the zoom moves every field, and the limit is raised by the half step's 0x400: each number lasts
// 33 ticks as at 30, not 32.5 (GO otherwise 1.5 ticks early). This is worker BA's fix (a); the staff roll's odd-step
// draw (code_0601f.cpp) relies on it, and the replay countdown 0x06013e50 stays as it is.
bool zoom_past(std::uint32_t state, std::int32_t limit, std::int32_t& t) {
    t = std::int32_t(G<uint>(state + 4) + uint(rate::half(0x800)));
    return t > limit + 0x800 - rate::half(0x800);
}

// The zoom of one countdown number (r2 `state`): the timer + 0x800; past `limit` the state goes to `next`, the timer
// to 0 and the sound byte 0x060AAA45 to `sound`. Returns the new timer (r6).
std::int32_t countdown_zoom(std::uint32_t state, std::int32_t limit, std::uint32_t next, std::uint8_t sound) {
    std::int32_t t = 0;
    if (zoom_past(state, limit, t)) {
        G<uint>(state) = next;
        t = 0;
        G<std::uint8_t>(0x060aaa45) = sound;
    }
    G<uint>(state + 4) = std::uint32_t(t);
    return t;
}
}  // namespace

// 0x06013184: countdown state 4, the "3" (r2 `state`): r5 = 3, r6 = the timer + 0x800; past 0x10000 state 6, r6 = 0
// and sound 33; the timer = r6.
CountdownStep f_06013184(uint state) { return {3, countdown_zoom(state, 0x10000, 6, 33)}; }

// 0x060131a4: countdown state 6, the "2" (r2 `state`): as 0x06013184 with r5 = 2, then state 8 and sound 34.
CountdownStep f_060131a4(uint state) { return {2, countdown_zoom(state, 0x10000, 8, 34)}; }

// 0x060131c4: countdown state 8, the "1" (r14 / gbr = car object `block`; r2 `state`): r5 = 1, r6 = the timer +
// 0x800; past 0x10000 the race starts: 0x060AA180 = 2, r6 = 0, +10 = 1, state 10, the step callback +0 = 0x060062F4
// (bit 0 kept), +245 = 6, sound 35. The timer = r6.
CountdownStep f_060131c4(uint block, uint state) {
    std::int32_t t = 0;
    if (zoom_past(state, 0x10000, t)) {
        G<short>(0x060aa180) = 2;
        t = 0;
        G<undefined2>(block + 10) = 1;
        G<uint>(state) = 10u;
        G<uint>(block) = 0x060062f4u | (G<uint>(block) & 1);
        G<byte>(block + 245) = byte(6);
        G<std::uint8_t>(0x060aaa45) = 35;
    }
    G<uint>(state + 4) = std::uint32_t(t);
    return {1, t};
}

// 0x06013200: countdown state 10, "GO" (r14 = car object `block`; r2 `state`): r5 = 0, r6 = the timer + 0x800; past
// 0x4000 r6 = 0; the timer = r6. At r6 = 0: the race's CD track (0x0600f756 with mode 15, the byte at 0x06013274
// indexed by the course word 0x060AA87E, or by the byte 0x060AA828 when the mode 0x060AA860 is set), the volume
// byte 0x0604000C (0x06016fa4), command 0x06016f24(0), 0x060AA180 = 6, the draw callback +4 = 0x06006754 (bit 0
// kept), state 0.
CountdownStep f_06013200(uint block, uint state) {
    std::int32_t t = 0;
    if (zoom_past(state, 0x4000, t)) {
        G<uint>(state) = 10u;
        t = 0;
    }
    G<uint>(state + 4) = std::uint32_t(t);
    if (t != 0) return {0, t};
    std::int32_t index = G<short>(0x060aa87e);
    if (G<short>(0x060aa860) != 0) index = G<std::int8_t>(0x060aa828);
    f_0600f756(G<std::int8_t>(0x06013274 + std::uint32_t(index)), 15);
    f_06016fa4(G<undefined1>(0x0604000c));
    f_06016f24(0);
    G<short>(0x060aa180) = 6;
    G<uint>(block + 4) = 0x06006754u | (G<uint>(block + 4) & 1);
    G<uint>(state) = 0u;
    return {0, 0};
}

namespace {
// The two-player countdowns (0x0601327c for car 0, 0x060133b0 for car 1) differ from 0x0601310c in these places,
// given per car: the start sound (car 0 only), the camera mode byte and the wait word added to 104, the pad whose
// bit 3 is cleared at the end of the wait, the step callback at "1" (no 0x060AA180), and at the end of "GO" the
// race music (0x06013374) under its own condition, the draw callback and no 0x060AA180.
struct BattleCountdown {
    std::uint32_t table, base;
    bool start_sound;
    std::uint32_t camera_mode, wait_word, pad, step_callback, draw_callback;
    bool second;
};

CountdownStep battle_countdown(const BattleCountdown& c, uint block, uint state) {
    const std::uint32_t at = c.base + std::uint32_t(std::int32_t(G<short>(c.table + G<uint>(state))));
    switch (at) {
    case 0x0601329c:
    case 0x060133d0:
        if (c.start_sound) f_06016a10();
        G<byte>(block + 245) = byte(4);
        G<uint>(state) = 2u;
        G<uint>(state + 4) =
            G<std::int8_t>(c.camera_mode) != 0 ? std::uint32_t(104 + G<short>(c.wait_word)) : 25u;
        return {3, 0};
    case 0x060132cc:
    case 0x060133f4: {
        if (!rate::full()) return {3, 0};  // (the wait counts 30 Hz frames at tick 60, as 0x06013158; D0007)
        std::uint32_t left = G<uint>(state + 4) - 1u;
        if (left == 0) {
            G<std::uint8_t>(0x060aa803) = std::uint8_t(G<std::uint8_t>(0x060aa803) | 0x40);
            G<std::uint8_t>(c.pad) = std::uint8_t(G<std::uint8_t>(c.pad) & 0xf7);
            G<std::uint8_t>(0x060aaa45) = 32;
            G<uint>(state) = 4u;
        }
        G<uint>(state + 4) = left;
        return {3, 0};
    }
    case 0x06013184: return f_06013184(state);
    case 0x060131a4: return f_060131a4(state);
    case 0x060132f8:
    case 0x06013420: {
        std::int32_t t = 0;
        if (zoom_past(state, 0x10000, t)) {  // (at tick 60 + 0x400 a step, 33 ticks as at 30; D0007)
            t = 0;
            G<undefined2>(block + 10) = 1;
            G<uint>(state) = 10u;
            G<uint>(block) = c.step_callback | (G<uint>(block) & 1);
            G<byte>(block + 245) = byte(6);
            G<std::uint8_t>(0x060aaa45) = 35;
        }
        G<uint>(state + 4) = std::uint32_t(t);
        return {1, t};
    }
    case 0x0601332c:
    case 0x06013454: {
        std::int32_t t = 0;
        if (zoom_past(state, 0x4000, t)) {
            G<uint>(state) = 10u;
            t = 0;
        }
        G<uint>(state + 4) = std::uint32_t(t);
        if (t != 0) return {0, t};
        const bool flag = (G<byte>(0x060aa826) & 2) != 0;
        const bool waited = G<short>(c.wait_word) != 0;
        const bool music = c.second ? (flag && !waited) : (!flag || !waited);
        if (music) f_06013374();
        G<uint>(block + 4) = c.draw_callback | (G<uint>(block + 4) & 1);
        G<uint>(state) = 0u;
        return {0, 0};
    }
    default: unported(at);
    }
    return {};
}
}  // namespace

// 0x0601327c: car 0's two-player start countdown (gbr / r14 = `block`, r2 `state` = 0x060AA178, r4 `m`): the states
// at 0x06013290 (from 0x06013288), then the model (0x06010710).
void f_0601327c(uint block, uint state, Ptr<int> m) {
    static constexpr BattleCountdown c{0x06013290, 0x06013288, true,       0x060aa01a, 0x060aa8e2,
                                       0x060aa994, 0x06006360, 0x06006858, false};
    const CountdownStep step = battle_countdown(c, block, state);
    f_06010710(m, step.digit, step.t);
}

// 0x06013374: the race music: the CD track by the byte 0x060AA828 from 0x060133A8 (0x0600f756, mode 15), the volume
// byte 0x0604000C (0x06016fa4) and command 0x06016f24(0).
void f_06013374() {
    f_0600f756(G<std::int8_t>(0x060133a8 + std::uint32_t(std::int32_t(G<std::int8_t>(0x060aa828)))), 15);
    f_06016fa4(G<undefined1>(0x0604000c));
    f_06016f24(0);
}

// 0x060133b0: car 1's countdown (state 0x060AA190; states at 0x060133C4 from 0x060133BC): no start sound, camera
// mode 0x060AA01E, wait 0x060AA8E4, pad 0x060AA99A, callbacks 0x060063A8 / 0x0600689C.
void f_060133b0(uint block, uint state, Ptr<int> m) {
    static constexpr BattleCountdown c{0x060133c4, 0x060133bc, false,      0x060aa01e, 0x060aa8e4,
                                       0x060aa99a, 0x060063a8, 0x0600689c, true};
    const CountdownStep step = battle_countdown(c, block, state);
    f_06010710(m, step.digit, step.t);
}

// 0x06013508: the two-player split display of the car `car` (r14 / gbr; r13 = rec car + 0x500, r12 = its cell
// buffer car + 0x580) by the state +0x502 (16-bit offsets at 0x0601351C), +0x503 the count. 2 (a split pushed): state
// 4, count 1; the signed split +0x564 (0x06012780: sign 12 / 13 / 14 with base 0x007A / 0x107A / 0x207A by its sign)
// built at +0x580 / +0x594, or cleared (10 words each) with the over-time byte +0x57E or 9:59.99 and over; with the
// lap shown byte +0x57D the last lap's time (0x060127bc, base 0x2090) at +0x5A8 / +0x5B8; then with 0x060AA307 set
// it moves to 0x060AA308 and is cleared, else the split is copied (10 x 2 cells) to the screen at +0x5C8. 4, 8, .. 20
// (shown) / 6, 10, .. 18 (blank) when the count runs out: the split copied (unless this car's bit of 0x060AA308 is
// set) or cleared at +0x5C8, the lap time at +0x5CC (8 x 2) likewise with +0x57D, the next state, counts 10 / 8.
// 22: this car's bit of 0x060AA308 cleared, state and count 0, and with +0x57D it is cleared and the cells at
// 0x06013638 put at +0x5CC.
void f_06013508(uint car) {
    const std::uint32_t rec = car + 0x500;
    const std::uint32_t cells = car + 0x580;
    const std::uint32_t bit = car == 0x060b0000 ? 1u : 2u;
    const std::int32_t state = G<std::int8_t>(rec + 2);
    const std::uint32_t at = 0x0601351a + std::uint32_t(std::int32_t(G<short>(0x0601351c + std::uint32_t(state))));
    const auto show_split = [cells]() { f_060056ec(P<short>(cells), P<undefined2>(G<uint>(cells + 72)), 10, 2, 0); };
    const auto step = [rec, cells, bit, show_split](bool show) {
        const std::int32_t count = G<std::int8_t>(rec + 3) - 1;
        if (count != 0) {
            G<byte>(rec + 3) = byte(count);
            return;
        }
        if (show) {
            if ((G<byte>(0x060aa308) & bit) == 0) show_split();
            if (G<std::int8_t>(rec + 125) != 0)
                f_060056dc(P<short>(cells + 40), P<undefined2>(G<uint>(cells + 76)), 8, 2, 0);
        } else {
            f_06005840(0, P<undefined2>(G<uint>(cells + 72)), 10, 2, 0x80);
            if (G<std::int8_t>(rec + 125) != 0) f_06005840(0, P<undefined2>(G<uint>(cells + 76)), 8, 2, 0x80);
        }
        G<byte>(rec + 2) = byte(G<std::int8_t>(rec + 2) + 2);
        G<byte>(rec + 3) = byte(show ? 10 : 8);
    };
    switch (at) {
    case 0x06013538: return;
    case 0x0601353c: {
        G<byte>(rec + 2) = 4;
        G<byte>(rec + 3) = 1;
        const std::int32_t split = G<int>(rec + 100);
        int base, sign;
        if (split > 0) {
            base = 0x107a;
            sign = 13;
        } else if (split == 0) {
            base = 0x207a;
            sign = 14;
        } else {
            base = 0x007a;
            sign = 12;
        }
        constexpr uint mask = 0xf0;
        const std::int32_t size = std::int32_t(std::uint32_t(split) & 0x7fffffffu);
        if (G<std::int8_t>(rec + 126) != 0 || size >= 0x95999) {
            for (std::uint32_t i = 0; i < 20; i += 2) {
                G<undefined2>(cells + i) = 0;
                G<undefined2>(cells + 20 + i) = 0;
            }
        } else {
            f_06012780(rec + 100, sign, base, mask, cells, cells + 20);
        }
        if (G<std::int8_t>(rec + 125) != 0) {
            const std::uint32_t lap = rec + 16 + std::uint32_t(std::int32_t(G<short>(car + 200)) - 1) * 4;
            f_060127bc(lap, 0x2090, mask, cells + 40, cells + 56);
        }
        const byte pending = G<byte>(0x060aa307);
        if (pending != 0) {
            G<byte>(0x060aa308) = pending;
            G<byte>(0x060aa307) = 0;
            return;
        }
        show_split();
        return;
    }
    case 0x060135dc: return step(true);
    case 0x060135ec: return step(false);
    case 0x060135fc:
        G<byte>(0x060aa308) = byte(G<byte>(0x060aa308) & (3u - bit));
        G<byte>(rec + 3) = 0;
        G<byte>(rec + 2) = 0;
        if (G<std::int8_t>(rec + 125) != 0) {
            G<byte>(rec + 125) = 0;
            f_060056dc(P<short>(0x06013638), P<undefined2>(G<uint>(cells + 76)), 8, 2, 0);
        }
        return;
    default: unported(at);
    }
}

// 0x06013744: the win-count split flash of the car `car` (r14; its record r13 = +0x500, r12 = +0x580), by its state
// +0x502 (table at 0x06013758): 0 when the car's bit `bit` (r4) of 0x060AA309 is set, the time at +0x528 shown as a
// signed split (0x06012780: sign 13, base 0x107A, mask 0xF0) at the cells [+0x5C8] / +0x80; 2 state 4, count 1, the
// time at +0x52C shown; 4, 8 .. 20 when the count +0x503 runs out: count 10, the next state, +0x52C shown; 6, 10 .. 22
// when it runs out: count 8, the next state, the cells cleared (10 x `rows`, rows 0x80 apart: `rows` is the r7 the
// caller left); 24: +0x502, +0x503 and the lap shown byte +0x57D cleared.
void f_06013744(uint car, uint bit, int rows) {
    const std::uint32_t rec = car + 0x500;
    const std::uint32_t cells = G<uint>(car + 0x5c8);
    const auto show = [&](std::uint32_t time) { f_06012780(rec + time, 13, 0x107a, 0xf0, cells, cells + 0x80); };
    // 0x060137d4 / 0x060137f0: count +0x503 down; at 0 it restarts from `count` and the state moves on.
    const auto counted_out = [&](int count) {
        const std::int8_t left = std::int8_t(G<std::int8_t>(rec + 3) - 1);
        G<std::int8_t>(rec + 3) = left;
        if (left != 0) return false;
        G<std::int8_t>(rec + 3) = std::int8_t(count);
        G<std::int8_t>(rec + 2) = std::int8_t(G<std::int8_t>(rec + 2) + 2);
        return true;
    };
    const std::int32_t state = G<std::int8_t>(rec + 2);
    const std::uint32_t at = 0x06013756 + std::uint32_t(std::int32_t(G<short>(0x06013758 + std::uint32_t(state))));
    switch (at) {
    case 0x06013774:
        if ((bit & std::uint32_t(std::int32_t(G<std::int8_t>(0x060aa309)))) == 0) return;
        show(40);
        return;
    case 0x06013798:
        G<byte>(rec + 2) = 4;
        G<byte>(rec + 3) = 1;
        show(44);
        return;
    case 0x060137a4:
        if (counted_out(10)) show(44);
        return;
    case 0x060137b4:
        if (!counted_out(8)) return;
        if (rows == 0) sat::fatal("0x06013744: the flash's clear with r7 = 0 (2^32 rows on the SH-2)");
        f_06005840(bit, P<undefined2>(cells), 10, rows, 0x80);
        return;
    case 0x060137c4:
        G<byte>(rec + 3) = 0;
        G<byte>(rec + 2) = 0;
        G<byte>(rec + 125) = 0;
        return;
    default: unported(at);
    }
}

// 0x06013830: the two-player positions word 0x060AA87A (car `car` gbr = player 1, r13 player 2's byte 0x060B06C5),
// every 32nd frame (0x060AA168 & 31 == 31): from 0 to 0x300 when neither car's +197 is set, 0x100 when only player 2's
// is, 0x200 when only player 1's is (0x060AAA45 = 30 then); back to 0 when it was set or both are; else unchanged.
void f_06013830(uint car) {
    constexpr std::uint32_t word = 0x060aa87a;
    const std::int32_t mine = G<std::int8_t>(car + 197);
    const std::int32_t other = G<std::int8_t>(0x060b06c5);
    int value;
    if (mine == 0) {
        value = other == 0 ? 0x300 : 0x100;
    } else if (other != 0) {
        G<undefined2>(word) = 0;
        return;
    } else {
        value = 0x200;
    }
    if ((G<uint>(0x060aa168) & 0x1f) != 31) return;
    if (G<short>(word) != 0) {
        G<undefined2>(word) = 0;
        return;
    }
    G<byte>(0x060aaa45) = 30;
    G<undefined2>(word) = undefined2(value);
}

namespace {
constexpr std::uint32_t kFinishState = 0x060aa178;  // the finish state (r2), its count at +4
constexpr std::uint32_t kWinner = 0x060aa868;       // 0x100 player 1 won, 0x200 player 2 (the NBG0 scroll Y word)

// Start of both two-player finishes: bit 6 of 0x060AA803 cleared (no more pause), sound 16 queued (0x06016f10), the
// state 2 with the count `count`.
void battle_finish_start(std::int32_t count) {
    G<byte>(0x060aa803) = byte(G<byte>(0x060aa803) & 0xbf);
    f_06016f10(16);
    G<uint>(kFinishState) = 2;
    G<int>(kFinishState + 4) = count;
}

// The end of both finish set-ups: BGON (0x25F80020) and its copy 0x060AA8E6 = 0x11, the CD track `track` (0x0600f756,
// mode 0), the music faded (0x06016fa4(-64)).
void battle_finish_screen(int track) {
    G<undefined2>(0x25f80020) = 0x11;
    G<undefined2>(0x060aa8e6) = 0x11;
    f_0600f756(track, 0);
    f_06016fa4(undefined1(-64));
}

// The finished cars as bits: 1 car 0 (+245 == `value`), 2 car 1 (0x060B06F5).
int finished(std::uint32_t car, std::int8_t value) {
    int bits = 0;
    if (G<std::int8_t>(car + 245) == value) bits |= 1;
    if (G<std::int8_t>(0x060b06f5) == value) bits |= 2;
    return bits;
}

// 0x06013960: count the state's count down (0x060AA17C); at 0 the next state, the race's end fade (0x0600585c(2))
// and 0x0601734c(1).
void battle_finish_wait() {
    const std::int32_t left = G<int>(kFinishState + 4) - 1;
    G<int>(kFinishState + 4) = left;
    if (left != 0) return;
    G<uint>(kFinishState) = G<uint>(kFinishState) + 2;
    f_0600585c(2);
    f_0601734c(1);
}

// 0x06013980: the last state: unless bit 5 of 0x060AA803 is set, set bit 1 (the race scene ends).
void battle_finish_end() {
    if ((G<byte>(0x060aa803) & 0x20) == 0) G<byte>(0x060aa803) = byte(G<byte>(0x060aa803) | 2);
}
}  // namespace

// 0x06013874: the two-player race's finish (car 0 `car`, r14 / gbr; states by 0x060AA178, table at 0x06013884):
// 0 (0x06013890) the finish start with 210 frames, sound byte 0x060AAA45 = 36, and when one car finished (+245 == 8)
// the other's +10 = 2; the finish screen with track 6. 2 (0x060138f8) state 4 at once, the count one less.
// 4 (0x06013908) the same, and the winner 0x060AA868: the car that finished, or when both did the one with the lower
// total time (+0x50C; car 0's not greater: player 1). 6 (0x06013960) the wait, 8 (0x06013980) the end.
void f_06013874(uint car) {
    const std::uint32_t at = 0x06013882 + std::uint32_t(std::int32_t(G<short>(0x06013884 + G<uint>(kFinishState))));
    switch (at) {
    case 0x06013890: {
        battle_finish_start(0xd2);
        G<byte>(0x060aaa45) = 36;
        const int bits = finished(car, 8);
        if (bits != 3) {
            if ((bits & 1) == 0) G<undefined2>(car + 10) = 2;
            else G<undefined2>(0x060b060a) = 2;
        }
        battle_finish_screen(6);
        return;
    }
    case 0x060138f8:
    case 0x06013908: {
        G<uint>(kFinishState) = G<uint>(kFinishState) + 2;
        G<int>(kFinishState + 4) = G<int>(kFinishState + 4) - 1;
        if (at == 0x060138f8) return;
        const int bits = finished(car, 8);
        ushort winner;
        if (bits == 3) winner = G<int>(car + 0x50c) > G<int>(0x060b0600 + 0x50c) ? 0x200 : 0x100;
        else winner = (bits & 1) == 0 ? 0x200 : 0x100;
        G<ushort>(kWinner) = winner;
        return;
    }
    case 0x06013960: battle_finish_wait(); return;
    case 0x06013980: battle_finish_end(); return;
    default: unported(at);
    }
}

// 0x06013994: the two-player finish with the win count (car 0 `car`, gbr; table at 0x060139A4): 0 (0x060139ac) the
// finish start with 90 frames, the winner 0x060AA868 = 0x200 when car 0's +245 is 10, else 0x100, the finish screen
// with track 7; 2 (0x06013960) the wait; 4 (0x06013980) the end.
void f_06013994(uint car) {
    const std::uint32_t at = 0x060139a2 + std::uint32_t(std::int32_t(G<short>(0x060139a4 + G<uint>(kFinishState))));
    switch (at) {
    case 0x060139ac:
        battle_finish_start(0x5a);
        G<ushort>(kWinner) = G<std::int8_t>(car + 245) == 10 ? 0x200 : 0x100;
        battle_finish_screen(7);
        return;
    case 0x06013960: battle_finish_wait(); return;
    case 0x06013980: battle_finish_end(); return;
    default: unported(at);
    }
}

// 0x06013a4c: the two-player lap counter cells of the car `car` (gbr) at `dst` (r5; 5 x 3 longwords): the car in
// first place (+182 == 1) every other frame steps the cell number 0x060AA024 on by 30 (0 from 0x1E0) and puts them
// (0x06005704 plus 0x00700002); otherwise they are cleared (0x06005828, rows 0x100 apart).
void f_06013a4c(uint car, uint dst) {
    if (G<std::int8_t>(car + 182) != 1) {
        f_06005828(dst, 5, 3, 0x100);
        return;
    }
    if ((G<uint>(0x060aa168) & 1) != 0) return;
    int first = G<short>(0x060aa024) + 30;
    if (first >= 0x1e0) first = 0;
    G<undefined2>(0x060aa024) = undefined2(first);
    f_06005704(first, P<int>(dst), 5, 3, 0x00700002);
}

// 0x06013a84: the replay sign of the car `car` (gbr): window 1 (WPSX1..WPEY1, 0x25F800C8) from the four words at
// 0x06013B74 by the lap +200; with bit 3 of 0x060AA004 the window control 0x25F800D2 = 0x88 (0x0A without
// 0x060AFE7C; 0 once the car finished, +245 == 8) and the 12 x 3 cells at 0x25E3CC3C cleared (0x06005840); else
// 0x82 (0 with 0x060AFE7C or finished) and the cells put from 0 plus 0x41B4 (0x0600571c).
void f_06013a84(uint car) {
    const std::uint32_t row = 0x06013b74 + std::uint32_t(std::int32_t(G<short>(car + 200))) * 8;
    for (std::uint32_t i = 0; i < 8; i += 2) G<undefined2>(0x25f800c8 + i) = G<undefined2>(row + i);
    const bool finished = G<std::int8_t>(car + 245) == 8;
    const bool shown = G<char>(0x060afe7c) != 0;
    if ((G<ushort>(0x060aa004) & 8) != 0) {
        G<undefined2>(0x25f800d2) = undefined2(finished ? 0 : shown ? 0x88 : 0x0a);
        f_06005840(0, P<undefined2>(0x25e3cc3c), 12, 3, 0x80);
        return;
    }
    G<undefined2>(0x25f800d2) = undefined2(shown || finished ? 0 : 0x82);
    f_0600571c(0, P<undefined2>(0x25e3cc3c), 12, 3, 0x41b4);
}

// 0x06013aec: set the two VDP2 windows (WPSX0..WPEY1 at 0x25F800C0, which the only caller 0x06015b80 holds in r13)
// from the eight words at 0x06013B6C.
void f_06013aec() {
    for (std::uint32_t i = 0; i < 16; i += 2) G<undefined2>(0x25f800c0 + i) = G<undefined2>(0x06013b6c + i);
}

namespace {
constexpr std::uint32_t kEffect = 0x060aaac4;  // effect id (even, a jump-table offset), +1 started, +2 timer
constexpr std::uint32_t kShadow = 0x060aa8e6;  // copy of VDP2 BGON, the screens shown (0x25F80020)

void effect_done() {
    G<undefined1>(kEffect + 1) = 0;
    G<undefined1>(kEffect) = 0;
}

// The timed effects: the first frame marks the effect started and sets the timer to `frames`; later frames count it
// down until it ends.
enum class Tick { started, running, ended };
Tick effect_tick(std::uint8_t frames) {
    if (G<char>(kEffect + 1) == 0) {
        G<undefined1>(kEffect + 1) = 1;
        G<std::uint8_t>(kEffect + 2) = frames;
        return Tick::started;
    }
    const std::uint8_t left = std::uint8_t(G<std::uint8_t>(kEffect + 2) - 1);
    G<std::uint8_t>(kEffect + 2) = left;
    return left == 0 ? Tick::ended : Tick::running;
}
}  // namespace

// 0x06013ba4: clear the four bytes at 0x060AA821 and draw the 8x8 pause panel at 0x25E3A5A4 (VDP2 VRAM) from the
// bytes at 0x002987A0, each plus 0x368.
void f_06013ba4() {
    for (std::uint32_t i = 0; i < 4; ++i) G<undefined1>(0x060aa821 + i) = 0;
    f_06013bb0();
}

// 0x06013bb0: draw the 8x8 pause panel at 0x25E3A5A4 from the bytes at 0x002987A0, each plus 0x368.
void f_06013bb0() { f_060056e4(P<byte>(0x002987a0), P<undefined2>(0x25e3a5a4), 8, 8, 0x368); }

// 0x06013bc0: clear the 8x8 pause panel at 0x25E3A5A4.
void f_06013bc0() { f_06005840(0, P<undefined2>(0x25e3a5a4), 8, 8, 0x80); }

// 0x06013bcc: the pause menu's cursor: when the choice 0x060AA821 differs from the one shown (0x060AA822), redraw
// the shown row plain and note the new one (blink counter 0x060AA823 = 0); then draw the chosen row, highlighted
// (plus 0x1368) while bit 3 of the blink counter is clear, plain (plus 0x368) while it is set, and count. A row is
// 8 x 2 cells at the address in the table at 0x06013C28 from the bytes at the address in the table at 0x06013C34.
void f_06013bcc() {
    constexpr std::uint32_t kChoice = 0x060aa821;
    auto row = [](std::int32_t i, int add) {
        const std::uint32_t at = std::uint32_t(i) * 4;
        f_060056e4(P<byte>(G<uint>(0x06013c34 + at)), P<undefined2>(G<uint>(0x06013c28 + at)), 8, 2, add);
    };
    const std::int32_t choice = G<std::int8_t>(kChoice);
    const std::int32_t shown = G<std::int8_t>(kChoice + 1);
    if (choice != shown) {
        row(shown, 0x368);
        G<std::int8_t>(kChoice + 1) = std::int8_t(choice);
        G<byte>(kChoice + 2) = 0;
    }
    const byte blink = G<byte>(kChoice + 2);
    G<byte>(kChoice + 2) = byte(blink + 1);
    row(choice, (blink & 8) ? 0x368 : 0x1368);
}

// 0x06013c64: run the screen effect in 0x060AAAC4 for one frame. 0 restores the normal settings and redraws the
// 16x2 block at 0x25E3AC9C (0x06005840 when bit 3 of 0x060AA004 is set, else 0x06005714 from 0x4228); 2: BGON
// 0x18 for 150 frames; 4: 0x060AA876 = 0x100 for 150 frames; 6, 8, 10: set the NBG0 scroll X / Y at 0x060AA864 /
// 0x060AA868 (copied to VDP2 by 0x060159dc); 12: run 0x0602e638 each frame, BGON 0x11 for 255 frames.
undefined8 f_06013c64(undefined4 param_1) {
    switch (G<std::uint8_t>(kEffect)) {
    case 0:
        G<undefined2>(kShadow) = 0x14;
        G<undefined2>(0x060aa864) = 0x200;
        G<undefined4>(0x060aa868) = 0x300;
        G<undefined2>(0x060aa876) = 0;
        if (G<ushort>(0x060aa004) & 8) {
            f_06005840(param_1, P<undefined2>(0x25e3ac9c), 0x10, 2, 0x80);
        } else {
            f_06005714(0, P<undefined2>(0x25e3ac9c), 0x10, 2, 0x4228);
        }
        return 0;
    case 2: {
        const Tick t = effect_tick(0x96);
        if (t == Tick::started) {
            G<undefined2>(0x25f80020) = 0x18;
            G<undefined2>(kShadow) = 0x18;
        }
        if (t != Tick::ended) return 0;
        G<undefined2>(0x25f80020) = 0x14;
        G<undefined2>(kShadow) = 0x14;
        effect_done();
        return 0;
    }
    case 4: {
        const Tick t = effect_tick(0x96);
        if (t == Tick::started) G<undefined2>(0x060aa876) = 0x100;
        if (t != Tick::ended) return 0;
        G<undefined2>(0x060aa876) = 0;
        effect_done();
        return 0;
    }
    case 6:
        G<undefined2>(0x060aa864) = 0x200;
        G<undefined2>(0x060aa868) = 0x200;
        G<undefined2>(kShadow) = 1;
        return 0;
    case 8:
        G<undefined4>(0x060aa864) = 0;
        G<undefined2>(0x060aa868) = 0x200;
        G<undefined2>(kShadow) = 1;
        return 0;
    case 10:
        G<undefined4>(0x060aa864) = 0;
        G<undefined2>(0x060aa868) = 0x300;
        G<undefined2>(kShadow) = 1;
        return 0;
    case 12: {
        f_0602e638();
        const Tick t = effect_tick(0xff);
        if (t == Tick::started) {
            G<undefined2>(0x060aa864) = 0x200;
            G<undefined4>(0x060aa868) = 0;
            G<undefined2>(0x25f80020) = 0x11;
            G<undefined2>(kShadow) = 0x11;
        }
        if (t != Tick::ended) return 0;
        G<undefined2>(0x060aa864) = 0x200;
        G<undefined4>(0x060aa868) = 0x300;
        G<undefined2>(0x25f80020) = 0x14;
        G<undefined2>(kShadow) = 0x14;
        effect_done();
        return 0;
    }
    default:  // the table has no other entries
        call(0x06013c70 + std::uint32_t(std::int32_t(G<short>(0x06013c70 + G<std::uint8_t>(kEffect)))), param_1);
        return 0;
    }
}

// 0x06013e10: nothing (an empty hook).
void f_06013e10() {}

// 0x06013e50: the start countdown of a replay drive, with nothing drawn (gbr / r14 = car object `block`; r2 `state`:
// +0 the state 0, 2, .. 10 by the word offsets at 0x06013E5C from 0x06013E5A, +4 its timer): 0 the car's +245 = 4
// and 25 fields; 2 at their end bit 3 of 0x060AA994 cleared; 4, 6, 8 each 0x800 steps to 1.0 (8 then starts the
// car: +10 = 1, step callback 0x060062F4 keeping bit 0, +245 = 6); 10 0x800 steps to 0x4000, then the draw
// callback 0x06006848 (bit 0 kept) and state 0.
void f_06013e50(uint block, uint state) {
    const std::uint32_t target = 0x06013e5a + std::uint32_t(std::int32_t(G<short>(0x06013e5c + G<uint>(state))));
    const auto step = [&](std::int32_t limit, std::uint32_t next) {
        std::int32_t t = G<int>(state + 4) + 0x800;
        if (!(limit >= t)) {
            G<uint>(state) = next;
            t = 0;
        }
        G<int>(state + 4) = t;
        return t;
    };
    switch (target) {
    case 0x06013e68:
        G<byte>(block + 245) = byte(4);
        G<uint>(state) = 2u;
        G<int>(state + 4) = 25;
        break;
    case 0x06013e78: {
        const std::int32_t t = G<int>(state + 4) - 1;
        if (t == 0) {
            G<byte>(0x060aa994) = byte(G<byte>(0x060aa994) & 0xf7);
            G<uint>(state) = 4u;
        }
        G<int>(state + 4) = t;
        break;
    }
    case 0x06013e90: step(0x10000, 6); break;
    case 0x06013ea8: step(0x10000, 8); break;
    case 0x06013ec0: {
        std::int32_t t = G<int>(state + 4) + 0x800;
        if (!(0x10000 >= t)) {
            G<short>(block + 10) = 1;
            G<uint>(state) = 10u;
            G<uint>(block) = 0x060062f4u | (G<uint>(block) & 1u);
            G<byte>(block + 245) = byte(6);
            t = 0;
        }
        G<int>(state + 4) = t;
        break;
    }
    case 0x06013eec:
        if (step(0x4000, 10) == 0) {
            G<uint>(block + 4) = 0x06006848u | (G<uint>(block + 4) & 1u);
            G<uint>(state) = 0u;
        }
        break;
    default: unported(target);
    }
}

namespace {
// A replay's countdown number zoom (r2 `state`): the timer + 0x800; past 1.0 the state goes to `next` and the timer
// to 0 (no sound, unlike 0x06013184). Returns the new timer (r6). At tick 60 the replay's draw callback runs every
// step, so the zoom takes the race countdown's form (zoom_past): + 0x400 a step, each number 33 ticks (D0007).
std::int32_t replay_zoom(std::uint32_t state, std::uint32_t next) {
    std::int32_t t = 0;
    if (zoom_past(state, 0x10000, t)) {
        G<uint>(state) = next;
        t = 0;
    }
    G<uint>(state + 4) = std::uint32_t(t);
    return t;
}
}  // namespace

// 0x06013f30: a replay's start countdown (gbr / r14 = car object `block`; r2 `state` = 0x060AA178: +0 the state 0,
// 2, .. 10 by the word offsets at 0x06013F44 from 0x06013F3C, +4 its timer), then its model drawn (0x06010710 with
// the r5 / r6 the state left). 0: +245 = 4; on the first course CD track 14 (0x0600f756, mode 15), volume 0xC0, sound
// byte 0x060AAA45 = 38 and 0x060AFE00 = 6, else the course's track cued (0x0600f804, bytes at 0x060140A8); state 2
// for 25 fields, 104 when the byte 0x060AA01A is set (then cleared). 2: at the end bit 6 of 0x060AA803 set, bit 3 of
// 0x060AA994 cleared, state 4. 4, 6: "3" and "2". 8: "1"; past 1.0 0x060AA180 = 2, +10 = 1, state 10, the step
// callback 0x060062F4 (bit 0 kept), +245 = 6, and on courses past the first the course's track played, volume 0xC0,
// request 86 and 0x060AFE00 = 2. 10: "GO" to 0x4000, then 0x060AA180 = 6, the draw callback 0x0600680C (bit 0
// kept) and state 0.
void f_06013f30(uint block, uint state, Ptr<int> m) {
    const std::uint32_t at = 0x06013f3c + std::uint32_t(std::int32_t(G<short>(0x06013f44 + G<uint>(state))));
    const std::int32_t course = G<short>(0x060aa87e);
    CountdownStep step{};
    switch (at) {
    case 0x06013f50: {
        G<byte>(block + 245) = byte(4);
        if (course == 0) {
            f_0600f756(14, 15);
            f_06016fa4(0xc0);
            G<undefined1>(0x060aaa45) = 38;
            G<undefined1>(0x060afe00) = 6;
        } else {
            f_0600f804(G<std::int8_t>(0x060140a8 + std::uint32_t(course)));
        }
        G<uint>(state) = 2u;
        std::uint32_t wait = 25;
        if (G<std::int8_t>(0x060aa01a) != 0) {
            wait = 104;
            G<undefined1>(0x060aa01a) = 0;
        }
        G<uint>(state + 4) = wait;
        step = {3, 0};
        break;
    }
    case 0x06013fe0: {
        if (!rate::full()) {  // (the wait counts 30 Hz frames at tick 60, as the race's 0x06013158; D0007)
            step = {3, 0};
            break;
        }
        std::uint32_t left = G<uint>(state + 4) - 1u;
        if (left == 0) {
            G<byte>(0x060aa803) = G<byte>(0x060aa803) | 0x40;
            G<byte>(0x060aa994) = G<byte>(0x060aa994) & 0xf7;
            G<uint>(state) = 4u;
        }
        G<uint>(state + 4) = left;
        step = {3, 0};
        break;
    }
    case 0x06014004: step = {3, replay_zoom(state, 6)}; break;
    case 0x06014020: step = {2, replay_zoom(state, 8)}; break;
    case 0x0601403c: {
        std::int32_t t = 0;
        if (zoom_past(state, 0x10000, t)) {
            G<short>(0x060aa180) = 2;
            t = 0;
            G<undefined2>(block + 10) = 1;
            G<uint>(state) = 10u;
            G<uint>(block) = 0x060062f4u | (G<uint>(block) & 1);
            G<byte>(block + 245) = byte(6);
            if (course != 0) {
                f_0600f756(G<std::int8_t>(0x060140a8 + std::uint32_t(course)), 15);
                f_06016fa4(0xc0);
                f_06016fbc(86);
                G<undefined1>(0x060afe00) = 2;
            }
        }
        G<uint>(state + 4) = std::uint32_t(t);
        step = {1, t};
        break;
    }
    case 0x060140ac: {
        std::int32_t t = 0;
        if (zoom_past(state, 0x4000, t)) {
            G<uint>(state) = 10u;
            t = 0;
        }
        G<uint>(state + 4) = std::uint32_t(t);
        if (t == 0) {
            G<short>(0x060aa180) = 6;
            G<uint>(block + 4) = 0x0600680cu | (G<uint>(block + 4) & 1);
            G<uint>(state) = 0u;
        }
        step = {0, t};
        break;
    }
    default: unported(at);
    }
    f_06010710(m, step.digit, step.t);
}

}  // namespace stratos::game
