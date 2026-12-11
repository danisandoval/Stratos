// Ported functions at 0x06014000-0x06014FFF: the race state of a car (its block at +0x500: lap and time records).
//
// Car object (r14 and GBR, 0x060B0000 player, 0x060B0600 ghost or second car); r13 = object + 0x500: +1 the record
// kind, +2, +4.. cleared, +8 / +12 times, +52 (0x534) the start offset, +72.. the record pointers (0x060AA400,
// 0x060AA520, 0x060AA538, 0x060AA658), +116 / +120 the course data and its end, +124..+126 flags.
#include "game/functions.h"

namespace stratos::game {

namespace {
// The Time Attack cases of 0x06014270 (0x0601434c for modes 4 and 8; 0x06014320 for mode 6, the ghost): +680 =
// 0x95999; mode 6 clears 0x060AA815, +0x57D / +0x57E, sets +0x57C = 1 and takes the laps 0x060AA006 from the bytes at
// 0x06014348 by course; else 3 laps and +0x57E = 0. Then +4.. (8 longwords) cleared, the course data +116 / +120,
// +52 = 29; the record pointers as on the first course (0x06014448: +72 / +108 0x060AA400, +76 / +80 0x060AA520, +84
// 0x060AA538, +88 / +92 0x060AA658), the record kind 0x060AA80E to +1 (0 when that record is empty, 0x060AA815 4
// cleared), +2 = 0, and 0x4E longwords below 0x060AA538 cleared (first_course_records). No start offset
// (0x06014bb0) here.
void first_course_records(std::uint32_t r13);
void time_attack_state(std::uint32_t object, bool ghost) {
    const std::uint32_t r13 = object + 0x500;
    G<uint>(object + 680) = 0x00095999u;
    if (ghost) {
        G<byte>(0x060aa815) = 0;
        G<byte>(r13 + 125) = 0;
        G<byte>(r13 + 126) = 0;
        G<byte>(r13 + 124) = 1;
        G<short>(0x060aa006) =
            short(G<std::int8_t>(0x06014348 + std::uint32_t(std::int32_t(G<short>(0x060aa87e)))));
    } else {
        G<short>(0x060aa006) = 3;
        G<byte>(r13 + 126) = 0;
    }
    first_course_records(r13);
}

// 0x0601435c (r13 = the record `r13`): +4.. (8 longwords) cleared, the course data +116 / +120, +52 = 29, then
// 0x06014448: the record pointers (+72 / +108 0x060AA400, +76 / +80 0x060AA520, +84 0x060AA538, +88 / +92
// 0x060AA658), the record kind 0x060AA80E to +1 (0 when that record is empty, 0x060AA815 4 cleared), +2 = 0, and
// 0x4E longwords below 0x060AA538 cleared.
void first_course_records(std::uint32_t r13) {
    for (std::uint32_t i = 0; i < 8; ++i) G<uint>(r13 + 4 + i * 4) = 0u;
    const std::uint32_t course = G<uint>(0x060aaa5c);
    G<uint>(r13 + 116) = course;
    G<uint>(r13 + 120) = course + 0xf7fe;
    G<uint>(r13 + 52) = 29u;
    std::int32_t kind = G<std::int8_t>(0x060aa80e);
    G<uint>(r13 + 72) = 0x060aa400u;
    G<uint>(r13 + 108) = 0x060aa400u;
    G<uint>(r13 + 76) = 0x060aa520u;
    G<uint>(r13 + 80) = 0x060aa520u;
    G<uint>(r13 + 84) = 0x060aa538u;
    G<uint>(r13 + 88) = 0x060aa658u;
    G<uint>(r13 + 92) = 0x060aa658u;
    if (kind != 0 && G<uint>(G<uint>(r13 + (kind == 1 ? 84u : 88u))) == 0u) {
        if (G<char>(0x060aa815) == 4) G<byte>(0x060aa815) = byte(0);
        kind = 0;
    }
    G<byte>(r13 + 1) = byte(kind);
    G<byte>(r13 + 2) = 0;
    f_060056a0(0, 0x4e, 0x060aa538);
}

// 0x06014910: the ghost run's lap restart of the car `block` (gbr; r3 `rec` = block + 0x500): laps +200 / +202 = 0,
// +0x57D = 1, +0x502 = 2 with no record kind; the new-best byte +0x530 cleared (0x060AAA45 = 37 when it was set);
// the lap start +0x508 = 0; the first lap's record +0x510 cleared, +0x57E = whether it reached +680; the record
// pointers +0x548 = 0x060AA400 and +0x554 = 0x060AA538.
void ghost_restart(std::uint32_t block, std::uint32_t rec) {
    G<short>(block + 200) = 0;
    G<short>(block + 202) = 0;
    G<byte>(rec + 125) = 1;
    if (G<std::int8_t>(rec + 1) == 0) G<byte>(rec + 2) = 2;
    if (G<std::int8_t>(rec + 48) != 0) {
        G<byte>(rec + 48) = 0;
        G<byte>(0x060aaa45) = 37;
    }
    G<uint>(rec + 8) = 0u;
    const std::int32_t first = G<int>(rec + 16);
    G<uint>(rec + 16) = 0u;
    G<byte>(rec + 126) = byte(first >= G<int>(block + 680) ? 1 : 0);
    G<uint>(rec + 72) = 0x060aa400u;
    G<uint>(rec + 84) = 0x060aa538u;
}

// The Time Attack cases of 0x0601465c (0x06014750 for modes 4 and 8; 0x06014810 for mode 6, the ghost run), as the
// arcade path with these differences. A new lap: the lap time as there (mode 4 outside the replay only), then
// 0x06015014, the best-lap flags 0x06011cdc and request 1; mode 4 first clears the new-best byte (0x060AAA45 = 37);
// mode 6 sets +0x57C = 1 and shows the total (0x06012304) and restarts (0x06014910) instead, with no last lap. Mode 4's
// last lap leaves 0x060AA300 alone. On the counted lap (mode 4 outside the replay) with +247 set: mode 4 runs
// 0x06014c08 and request 1 with a record kind; mode 6 keeps +247 at +0x57C, runs 0x06014c08, clears +0x57E, shows the
// split (0x06012334) and request 1. Then a positive checkpoint +196 to +242 (no negative case).
uint time_attack_laps(std::uint32_t block, bool ghost) {
    const std::int32_t point = G<short>(block + 96);
    const std::int32_t step = point - G<short>(block + 98);
    const std::uint32_t rec = block + 0x500;
    if (step > 100) {
        G<short>(block + 202) = short(G<short>(block + 202) - 1);
        return 0;
    }
    if (step < -100) {
        const std::int32_t lap = G<short>(block + 202) + 1;
        G<short>(block + 202) = short(lap);
        const std::int32_t next = G<short>(block + 200) + 1;
        if (lap != next) return 0;
        if (!ghost && next == G<short>(0x060aa006)) {
            G<uint>(block) = 0x0600640cu | (G<uint>(block) & 1);
            G<byte>(block + 245) = 8;
            return 8;
        }
        G<short>(block + 200) = short(next);
        G<short>(block + 204) = 0;
        if (!ghost && G<short>(block + 8) == 2) return 0;
        G<uint>(rec + 4) = 0u;
        if (ghost) G<byte>(rec + 124) = 1;
        G<uint>(rec + 8) = G<uint>(rec + 12).get();
        f_06015014(block);
        f_06011cdc(rec);
        if (ghost) {
            f_06012304(rec + 8);
            ghost_restart(block, rec);
        } else if (G<std::int8_t>(rec + 48) != 0) {
            G<byte>(rec + 48) = 0;
            G<byte>(0x060aaa45) = 37;
        }
        f_06016fbc(1);
        return 0;
    }
    if (G<short>(block + 200) != G<short>(block + 202)) return 0;
    if (G<short>(block + 204) >= point) return 0;
    G<short>(block + 204) = short(point);
    if (point == 0) return 0;
    if (!ghost && G<short>(block + 8) == 2) return 0;
    const std::int8_t check_point = G<std::int8_t>(block + 247);
    if (check_point != 0) {
        if (ghost) G<std::int8_t>(rec + 124) = check_point;
        f_06014c08(block);
        if (ghost) {
            G<byte>(rec + 126) = 0;
            f_06012334(rec);
            f_06016fbc(1);
        } else if (G<std::int8_t>(rec + 1) != 0) {
            f_06016fbc(1);
        }
    }
    const std::int32_t check = G<std::int8_t>(block + 196);
    if (check > 0) G<std::int8_t>(block + 242) = std::int8_t(check);
    return 0;
}

// The two-player case of 0x0601465c (0x06014960, mode 10), by the record kind +0x501. A step back over the line
// (more than 100) takes one from +202. Kind 0: forwards it adds one, and when that reaches +200 + 1 the last lap
// (0x060AA006) finishes the car (callback 0x06006490 for car 0, 0x060064E0 for car 1, bit 0 kept; +245 = 8); else
// +200 = it, +204 = 0, +0x504 = 0, +0x57C = 1, +0x57E = 1 with the total +0x50C at +680 or more, +0x508 = the total,
// the lap end 0x060151a4, the best-lap flags 0x06011cde (0x060AA301 / 0x060AA304), +0x530's byte cleared, the lap
// time on the car's half (0x06012318), 0x06014adc and request 1. On the counted lap the best point +204 follows +96,
// and with +247 the split 0x06014c98. Kind not 0: the lap goal is +0x524 + 1 (kept there), +200 = 1 then
// 0x06014ae8 instead of the lap time, no finish; on the counted lap a negative checkpoint +196 runs 0x06014c98 and
// request 1.
void battle_laps(std::uint32_t block) {
    const std::int32_t step = G<short>(block + 96) - G<short>(block + 98);
    if (step > 100) {
        G<short>(block + 202) = short(G<short>(block + 202) - 1);
        return;
    }
    const std::uint32_t rec = block + 0x500;
    const bool kind0 = G<std::int8_t>(rec + 1) == 0;
    const auto new_lap = [block, rec]() {
        const std::uint32_t total = G<uint>(rec + 12);
        G<short>(block + 204) = 0;
        G<uint>(rec + 4) = 0u;
        G<byte>(rec + 124) = byte(1);
        if (std::int32_t(total) >= G<int>(block + 680)) G<byte>(rec + 126) = byte(1);
    };
    const auto lap_end = [block]() {
        const std::uint32_t r = f_060151a4(block);
        f_06011cde(r, block == 0x060b0000 ? 0x060aa301u : 0x060aa304u);
        G<byte>(r + 48) = 0;
        return r;
    };
    if (step < -100) {
        const std::int32_t lap = G<short>(block + 202) + 1;
        G<short>(block + 202) = short(lap);
        if (kind0) {
            const std::int32_t next = G<short>(block + 200) + 1;
            if (lap != short(next)) return;
            if (short(next) == G<short>(0x060aa006)) {
                G<uint>(block) = 0x06006490u | (G<uint>(block) & 1);
                if (block != 0x060b0000) G<uint>(block) = 0x060064e0u | (G<uint>(block) & 1);
                G<byte>(block + 245) = byte(8);
                return;
            }
            G<short>(block + 200) = short(next);
            new_lap();
            G<uint>(rec + 8) = G<uint>(rec + 12).get();
            const std::uint32_t r = lap_end();
            f_06012318(block, r + 16 + std::uint32_t(std::int32_t(G<short>(block + 200)) - 1) * 4);
            f_06014adc(r);
        } else {
            const std::int32_t next = G<int>(rec + 36) + 1;
            if (lap != next) return;
            G<uint>(rec + 36) = std::uint32_t(next);
            new_lap();
            G<short>(block + 200) = 1;
            G<uint>(rec + 8) = G<uint>(rec + 12).get();
            f_06014ae8(block, lap_end());
        }
        f_06016fbc(1);
        return;
    }
    const std::int32_t laps = kind0 ? G<short>(block + 200) : G<int>(rec + 36);
    if (laps != G<short>(block + 202)) return;
    const std::int32_t point = G<short>(block + 96);
    if (G<short>(block + 204) >= point) return;
    G<short>(block + 204) = short(point);
    if (point == 0) return;
    if (kind0) {
        if (G<std::int8_t>(block + 247) != 0) f_06014c98(block);
        return;
    }
    const std::int32_t check = G<std::int8_t>(block + 196);
    if (check == 0 || check > 0) return;
    f_06014c98(block);
    f_06016fbc(1);
}
}  // namespace

// 0x06014138: a replay's end, once the car finished (state 0x060AA178, counter 0x060AA17C; 16-bit offsets at
// 0x06014148). 0: bit 6 of 0x060AA803 cleared; arcade (0x060AA860 0): requests 0x54 (courses 0 and 2) or 0x55
// (course 1), then 0x57 and volume 0 (0x06016fa4); course 3 or another mode: 0x060AAA45 = 42 (course 3 only) and
// command 16; then 0x060AA864 = 0x400, state 2 for 90 frames, BGON (0x25F80020 and its copy 0x060AA8E6) = 0x1D.
// 2: when the counter runs out, state 4 for 120 frames with the sound fade (0x06017360) over 20 frames a step
// outside the arcade, 28 on course 3, command 6 (0, 0, 14) on course 2 with bit 0 of 0x060AA82A. 4: when it runs
// out, state 6 and fade 2 (0x0600585c). 6: bit 1 of 0x060AA803 set unless bit 5 is.
void f_06014138() {
    constexpr std::uint32_t kState = 0x060aa178, kCount = 0x060aa17c;
    const std::uint32_t state = G<uint>(kState);
    const std::uint32_t at = 0x06014146 + std::uint32_t(std::int32_t(G<short>(0x06014148 + state)));
    const bool arcade = G<short>(0x060aa860) == 0;
    const short course = G<short>(0x060aa87e);
    switch (at) {
    case 0x06014150:
        G<byte>(0x060aa803) = G<byte>(0x060aa803) & 0xbf;
        if (arcade && course != 3) {
            f_06016fbc(course == 0 || course == 2 ? 0x54 : 0x55);
            f_06016fbc(0x57);
            f_06016fa4(0);
        } else {
            if (arcade) G<undefined1>(0x060aaa45) = 42;
            f_06016f10(0x10);
        }
        G<undefined2>(0x060aa864) = 0x400;
        G<uint>(kState) = 2u;
        G<uint>(kCount) = 0x5au;
        G<undefined2>(0x25f80020) = 0x1d;
        G<undefined2>(0x060aa8e6) = 0x1d;
        return;
    case 0x060141b8: {
        const std::uint32_t left = G<uint>(kCount) - 1;
        G<uint>(kCount) = left;
        if (left != 0) return;
        G<uint>(kState) = state + 2;
        G<uint>(kCount) = 120u;
        if (!arcade) return f_06017360(20);
        if (course == 3) return f_06017360(28);
        if (course == 2 && (G<byte>(0x060aa82a) & 1) != 0) f_06016f3c(0, 0, 14);
        return;
    }
    case 0x060141fc: {
        const std::uint32_t left = G<uint>(kCount) - 1;
        G<uint>(kCount) = left;
        if (left != 0) return;
        G<uint>(kState) = state + 2;
        f_0600585c(2);
        return;
    }
    case 0x06014214:
        if ((G<byte>(0x060aa803) & 0x20) == 0) G<byte>(0x060aa803) = G<byte>(0x060aa803) | 2;
        return;
    default: unported(at);
    }
}

// 0x06014270: set up the race state of the car `object` (r14) for the mode 0x060AA860 (jump table of 16-bit
// offsets at 0x06014280). Championship: +680 = 0x95999, the laps (0x060AA80C) to 0x060AA006, the records
// (0x060143c4); on the first course 0x060AA300 = 15, the times cleared, +0x534 = 29 and the course data; after it
// the time carried (+0x50C = +0x508) and byte +0x537 = 29; then the start offset (0x06014bb0). Practice
// (0x060142f4) and Time Attack (time_attack_state) below; 2 Player modes are not ported yet.
void f_06014270(uint object) {
    const std::uint32_t r13 = object + 0x500;
    const std::uint32_t at = 0x0601427e + std::uint32_t(std::int32_t(G<short>(0x06014280 + std::uint32_t(G<short>(0x060aa860)))));
    if (at == 0x0601434c || at == 0x06014320) return time_attack_state(object, at == 0x06014320);
    if (at == 0x060142f4) {  // Practice: 3 laps on the first course, else 2; the records as on a first course
        G<uint>(object + 680) = 0x00095999u;
        G<byte>(0x060aa300) = byte(2);
        G<byte>(r13 + 126) = byte(0);
        G<short>(0x060aa006) = G<short>(0x060aa87e) == 0 ? short(3) : short(2);
        first_course_records(r13);
        f_06014bb0(object, 0);
        return;
    }
    if (at == 0x06014384) {  // 2 Player: the state cleared, +0x530 = 0xCCCCCC; each player's records (r12 0x060AA400)
        G<uint>(object + 680) = 0x00595999u;
        for (std::uint32_t o : {52u, 36u, 40u, 44u}) G<uint>(r13 + o) = 0u;
        G<byte>(r13 + 125) = byte(0);
        G<byte>(r13 + 126) = byte(0);
        for (std::uint32_t i = 0; i < 8; ++i) G<uint>(r13 + 4 + i * 4) = 0u;
        G<uint>(r13 + 48) = 0x00ccccccu;
        if (object == 0x060b0600) f_060144e8(r13, 0x060aa400);
        else f_060144ac(r13, 0x060aa400);
        return;
    }
    if (at != 0x0601428c) unported(at);
    G<uint>(object + 680) = 0x00095999u;
    G<short>(0x060aa006) = short(G<char>(0x060aa80c));
    G<byte>(r13 + 126) = byte(0);
    G<uint>(r13 + 4) = 0u;
    for (std::uint32_t i = 0; i < 5; ++i) G<uint>(r13 + 16 + i * 4) = 0u;
    f_060143c4(object);
    if (G<short>(0x060aa87e) != 0) {
        G<uint>(r13 + 12) = G<uint>(r13 + 8).get();
        G<byte>(r13 + 55) = byte(29);
    } else {
        G<byte>(0x060aa300) = byte(15);
        G<uint>(r13 + 8) = 0u;
        G<uint>(r13 + 12) = 0u;
        G<uint>(r13 + 52) = 29u;
        const std::uint32_t course = G<uint>(0x060aaa5c);
        G<uint>(r13 + 116) = course;
        G<uint>(r13 + 120) = course + 0xf7fe;
    }
    f_06014bb0(object, 0);
}

// 0x060143c4: the record pointers of the car `object` (r13 = +0x500): on the first course +72 = 0x060AA400 and the
// lap records 0x060AA538 at +84; +108 = +72, +76 / +80 = 0x060AA520, +88 / +92 = 0x060AA658. The record kind
// 0x060AA80E (1: +84's, 2: +88's) to +1, 0 when that record is empty (and 0x060AA815 4 cleared). The records
// cleared: 0x48 longwords below 0x060AA520 on the first course, 6 below 0x060AA538.
void f_060143c4(uint object) {
    const std::uint32_t r13 = object + 0x500;
    std::int32_t kind = G<std::int8_t>(0x060aa80e);
    const bool first = G<short>(0x060aa87e) == 0;
    if (first) G<uint>(r13 + 72) = 0x060aa400u;
    G<uint>(r13 + 108) = G<uint>(r13 + 72).get();
    G<uint>(r13 + 76) = 0x060aa520u;
    G<uint>(r13 + 80) = 0x060aa520u;
    if (first) {
        G<uint>(r13 + 84) = 0x060aa538u;
        G<byte>(r13 + 2) = byte(0);
    }
    G<uint>(r13 + 88) = 0x060aa658u;
    G<uint>(r13 + 92) = 0x060aa658u;
    if (kind != 0) {
        if (G<uint>(G<uint>(r13 + (kind == 1 ? 84u : 88u))) == 0u) {
            if (G<char>(0x060aa815) == 4) G<byte>(0x060aa815) = byte(0);
            kind = 0;
        }
    }
    G<byte>(r13 + 1) = byte(kind);
    if (first) f_060056a0(0, 0x48, 0x060aa520);
    f_060056a0(0, 6, 0x060aa538);
}

// 0x060144ac: player 1's 2P records (`r13` = car + 0x500, `records` r12): 0x060AA307 / 0x060AA309 / 0x060AA30A
// cleared, the record pointers (0x0601451c) at `records`, then +84 = `records` + 0x138 and +88 / +92 = that + 0x120;
// 0x4E longwords below `records` + 0x138 and 0x20 below +0x100 cleared.
void f_060144ac(uint r13, uint records) {
    G<byte>(0x060aa307) = byte(0);
    G<byte>(0x060aa309) = byte(0);
    G<byte>(0x060aa30a) = byte(0);
    f_0601451c(r13, records);
    records += 0x138;
    G<uint>(r13 + 84) = records;
    G<uint>(r13 + 88) = records + 0x120;
    G<uint>(r13 + 92) = records + 0x120;
    f_060056a0(0, 0x4e, records);
    f_060056a0(0, 0x20, r13 + 0x100);
}

// 0x060144e8: player 2's 2P records (car 0x060B0600): +84 = `records`, +88 / +92 = `records` + 0x120; the record
// pointers (0x0601451c) at `records` + 0x138; 0x4E longwords below `records` + 0x270 and 0x20 below +0x100 cleared.
void f_060144e8(uint r13, uint records) {
    G<uint>(r13 + 84) = records;
    G<uint>(r13 + 88) = records + 0x120;
    G<uint>(r13 + 92) = records + 0x120;
    records += 0x138;
    f_0601451c(r13, records);
    f_060056a0(0, 0x4e, records + 0x138);
    f_060056a0(0, 0x20, r13 + 0x100);
}

// 0x0601451c: a car's record pointers (`r13` = car + 0x500): +72 and +108 = `records`, +76 / +80 = `records` + 0x120,
// the record kind 0x060AA80E to +1, +2 cleared.
void f_0601451c(uint r13, uint records) {
    const byte kind = G<byte>(0x060aa80e);
    G<uint>(r13 + 72) = records;
    G<uint>(r13 + 108) = records;
    G<uint>(r13 + 76) = records + 0x120;
    G<uint>(r13 + 80) = records + 0x120;
    G<byte>(r13 + 1) = kind;
    G<byte>(r13 + 2) = byte(0);
}

// 0x0601459c: the time left of the car `block` (r14 / gbr), modes 0-2 only (0x060AA860 > 2: nothing): +0x534
// (seconds above bit 8, frames 29..0 in the low byte) steps down by one frame; when the low 7 bits wrap to 0x7F the
// frame byte restarts at 29. At 28 (no seconds left) it stops and the state word +10 = 2 (time over); else +10 = 1.
void f_0601459c(uint block) {
    if (G<short>(0x060aa860) > 2) return;
    const std::uint32_t r = block + 0x500;
    std::uint32_t count = G<uint>(r + 52);
    if (count == 28u) {
        G<short>(block + 10) = 2;
        return;
    }
    count -= 1;
    if ((count & 0x7f) == 0x7f) count = ((count >> 8) << 8) + 29;
    G<uint>(r + 52) = count;
    G<short>(block + 10) = 1;
}

// 0x060145d4: the two-player handicap clock of the car `block` (r14 / gbr) when its bit `mask` (r4: 1 car 0, 2 car 1)
// is set in the byte 0x060AA309 (else the counter +0x534 = 0): the counter bytes +0x535 minutes, +0x536 seconds,
// +0x537 frames 0..29; the display +0x528 takes the bytes from 0x060A1208 (minutes, seconds) and 0x060A1248
// (frames). When the seconds reach the limit byte 0x060AA827 the car stops (+10 = 2) with the display = the limit
// << 8; under two seconds before it each second queues sound 19 in the list 0x060AAA24 (count byte, at most 15).
void f_060145d4(uint block, int mask) {
    const std::uint32_t r13 = block + 0x500, count = r13 + 52, shown = r13 + 40;
    if ((mask & G<std::int8_t>(0x060aa309)) == 0) {
        G<uint>(count) = 0u;
        return;
    }
    constexpr std::uint32_t kDigits = 0x060a1208, kFrames = 0x060a1248;
    const std::int32_t limit = G<std::int8_t>(0x060aa827);
    if (G<std::int8_t>(count + 2) >= limit) {
        G<short>(block + 10) = 2;
        G<uint>(shown) = std::uint32_t(limit << 8);
        return;
    }
    std::int32_t n = G<std::int8_t>(count + 3) + 1;
    if (n != 30) {
        G<std::int8_t>(count + 3) = std::int8_t(n);
        G<std::int8_t>(shown + 3) = G<std::int8_t>(kFrames + std::uint32_t(n));
        return;
    }
    G<std::int8_t>(count + 3) = 0;
    G<std::int8_t>(shown + 3) = 0;
    n = G<std::int8_t>(count + 2) + 1;
    if (n != 60) {
        G<std::int8_t>(count + 2) = std::int8_t(n);
        const std::int32_t digit = G<std::int8_t>(kDigits + std::uint32_t(n));
        G<std::int8_t>(shown + 2) = std::int8_t(digit);
        if (G<std::int8_t>(0x060aa827) - digit < 2) {
            constexpr std::uint32_t kList = 0x060aaa24;
            std::int32_t k = G<std::int8_t>(kList);
            if (k != 15) {
                ++k;
                G<std::int8_t>(kList) = std::int8_t(k);
                G<std::int8_t>(kList + std::uint32_t(k)) = 19;
            }
        }
        return;
    }
    G<std::int8_t>(count + 2) = 0;
    G<std::int8_t>(shown + 2) = 0;
    n = G<std::int8_t>(count + 1) + 1;
    G<std::int8_t>(count + 1) = std::int8_t(n);
    G<std::int8_t>(shown + 1) = G<std::int8_t>(kDigits + std::uint32_t(n));
}

// 0x0601465c: the lap count of the car `block` (r14 / gbr) by the mode 0x060AA860 (16-bit offsets at 0x06014668;
// only the arcade path is ported): from the course point +96 against the last one +98: a step back of more than 100
// (the line crossed backwards) takes one from the lap +202; forwards more than 100 adds one, and when it reaches the
// laps passed +200 + 1: the last lap (0x060AA006) ends the race (callback 0x0600640C, 0x060AA300 = +182, +245 = 8),
// else +200 = it, +204 = 0, and outside the replay (+8 == 2) the lap time (+0x504 = 0, +0x508 = +0x50C), request 1,
// 0x060AAA45 = 29, 0x06014bb0 (index 0), 0x06015014 and the byte +0x530 cleared (r3 = block + 0x500 left by it). Otherwise on the
// counted lap the best point +204 follows +96: outside the replay 0x06014c08 with +247 set, then the checkpoint byte
// +196: positive to +242, negative: request 1, 0x060AAA45 = 29, 0x06014bb0 (index +196).
uint f_0601465c(uint block) {
    const std::uint32_t at = 0x06014668 + std::uint32_t(std::int32_t(
                                              G<short>(0x06014668 + std::uint32_t(std::int32_t(G<short>(0x060aa860))))));
    if (at == 0x06014750 || at == 0x06014810) return time_attack_laps(block, at == 0x06014810);
    if (at == 0x06014960) {
        battle_laps(block);
        return 0;
    }
    if (at != 0x06014674) unported(at);
    const std::int32_t point = G<short>(block + 96);
    const std::int32_t step = point - G<short>(block + 98);
    if (step > 100) {
        G<short>(block + 202) = short(G<short>(block + 202) - 1);
        return 0;
    }
    if (step < -100) {
        const std::int32_t lap = G<short>(block + 202) + 1;
        G<short>(block + 202) = short(lap);
        const std::int32_t next = G<short>(block + 200) + 1;
        if (lap != next) return 0;
        if (next == G<short>(0x060aa006)) {
            G<uint>(block) = 0x0600640cu | (G<uint>(block) & 1);
            G<byte>(0x060aa300) = G<byte>(block + 182).get();
            G<byte>(block + 245) = 8;
            return 8;
        }
        G<short>(block + 200) = short(next);
        G<short>(block + 204) = 0;
        if (G<short>(block + 8) == 2) return 0;
        const std::uint32_t r = block + 0x500;
        G<uint>(r + 4) = 0u;
        G<uint>(r + 8) = G<uint>(r + 12).get();
        f_06016fbc(1);
        G<byte>(0x060aaa45) = 29;
        f_06014bb0(block, 0);
        G<byte>(f_06015014(block) + 48) = 0;  // r3 = block + 0x500 after the call: the new-best flag +0x530
        return 0;
    }
    if (G<short>(block + 200) != G<short>(block + 202)) return 0;
    if (G<short>(block + 204) >= point) return 0;
    G<short>(block + 204) = short(point);
    if (point == 0 || G<short>(block + 8) == 2) return 0;
    if (G<std::int8_t>(block + 247) != 0) f_06014c08(block);
    const std::int32_t check = G<std::int8_t>(block + 196);
    if (check == 0) return 0;
    if (check > 0) {
        G<std::int8_t>(block + 242) = std::int8_t(check);
        return 0;
    }
    f_06016fbc(1);
    G<byte>(0x060aaa45) = 29;
    f_06014bb0(block, uint(check));
    return 0;
}

// 0x06014adc: a two-player lap shown: bytes +0x57D = 1 and +0x502 = 2 of the race state `rec` (r3).
void f_06014adc(uint rec) {
    G<byte>(rec + 125) = byte(1);
    G<byte>(rec + 2) = byte(2);
}

// 0x06014ae8: a new two-player lap with a record kind (gbr = `block`, r3 = `rec`): the first lap record +0x510 and
// the lap +200 cleared, +0x57D = 1, and the push pointers +0x548 / +0x554 back to +0x550 / +0x55C less 24.
void f_06014ae8(uint block, uint rec) {
    G<uint>(rec + 16) = 0u;
    G<short>(block + 200) = 0;
    G<byte>(rec + 125) = byte(1);
    G<uint>(rec + 72) = G<uint>(rec + 80) - 24u;
    G<uint>(rec + 84) = G<uint>(rec + 92) - 24u;
}

// 0x06014b4c: the laps of the ghost car `block` (gbr / r14) by its course point (+96 against the last +98): a step
// back over the line (above 100) takes one off the lap count +202; a step forward over it (below -100) adds one and,
// when that makes a new lap (+200 + 1), counts it (+200, +204 = 0), or at the last lap (0x060AA006) clears both
// callbacks (+0, +4: the ghost is done). Otherwise, on its current lap, +204 keeps the furthest point.
void f_06014b4c(uint block) {
    const std::int32_t point = G<short>(block + 96);
    const std::int32_t step = point - G<short>(block + 98);
    if (step > 100) {
        G<short>(block + 202) = short(G<short>(block + 202) - 1);
        return;
    }
    if (step >= -100) {
        if (G<short>(block + 200) == G<short>(block + 202) && G<short>(block + 204) < point)
            G<short>(block + 204) = short(point);
        return;
    }
    const std::int32_t lap = G<short>(block + 202) + 1;
    G<short>(block + 202) = short(lap);
    const std::int32_t next = G<short>(block + 200) + 1;
    if (lap != next) return;
    if (next == G<short>(0x060aa006)) {
        G<uint>(block) = 0u;
        G<uint>(block + 4) = 0u;
        return;
    }
    G<short>(block + 200) = short(next);
    G<short>(block + 204) = 0;
}

// 0x06014bb0:add to the start offset +0x534 of the car `object` (r14) the signed byte of the grid table (by mode
// from 0x06014BE4, by 0x060AA808, by the car's +200 word; plus 0x060AA882 and `index` & 0x7F, r3) times 0x100.
void f_06014bb0(uint object, uint index) {
    std::uint32_t table = G<uint>(0x06014be4 + std::uint32_t(G<short>(0x060aa860)) * 2);
    table = G<uint>(table + std::uint32_t(std::int32_t(G<std::int8_t>(0x060aa808))) * 4);
    table = G<uint>(table + std::uint32_t(std::int32_t(G<short>(object + 200))) * 4);
    const std::uint32_t at = table + std::uint32_t(std::int32_t(G<short>(0x060aa882))) + (index & 0x7f);
    G<int>(object + 0x534) = G<int>(object + 0x534) + (std::int32_t(G<std::int8_t>(at)) << 8);
}

namespace {
// Store `value` at the record pointer kept at `slot` and step that pointer on by one longword.
void push_record(std::uint32_t slot, std::uint32_t value) {
    const std::uint32_t at = G<uint>(slot);
    G<uint>(at) = value;
    G<uint>(slot) = at + 4;
}

// The arcade third course (0x060AA860 == 0, 0x060AA87E == 3) keeps no total time.
bool keeps_total_time() { return !(G<short>(0x060aa860) == 0 && G<short>(0x060aa87e) == 3); }

// The BCD digit pair subtraction of 0x06014f28 entered at 0x06014f2a with the borrow `borrow` already in r1: units
// (& `mask` r6) borrow from the tens, wrapping at `units_limit` (r5); the tens wrap at `tens_limit` (r4) and set
// the borrow to -1 (an incoming -1 stays).
BcdDigitDiff bcd_sub_digits(std::uint32_t borrow, std::uint32_t tens_limit, std::uint32_t units_limit,
                            std::uint32_t mask, std::uint32_t a, std::uint32_t b) {
    std::int32_t units = std::int32_t((a & mask) - (b & mask));
    std::int32_t tens = std::int32_t(a >> 4);
    if (units < 0) {
        units += std::int32_t(units_limit);
        tens -= 1;
    }
    tens -= std::int32_t(b >> 4);
    if (tens < 0) {
        tens += std::int32_t(tens_limit);
        borrow = 0xffffffffu;
    }
    return {std::uint32_t(units) + (std::uint32_t(tens) << 4), borrow};
}
}  // namespace

// 0x06014c08: a checkpoint passed by the car `block` (r14 / gbr): the in-between-frames correction r13
// (0x060150b4, 0..3 hundredths); the split pointers +0x558 / +0x554 step on; the current lap's record (+0x510 +
// lap +200 * 4) is pushed through +0x54C and the total +0x50C through +0x548 (the arcade third course pushes the
// lap's again), both less the correction (in BCD into +0x560) when it is non-zero and the lap is under +680; then
// the split display 0x06014d58.
void f_06014c08(uint block) {
    const std::uint32_t correction = f_060150b4(block);
    const std::uint32_t rec = block + 0x500;
    G<uint>(rec + 88) = G<uint>(rec + 88) + 4;
    G<uint>(rec + 84) = G<uint>(rec + 84) + 4;
    const std::uint32_t lap_time = G<uint>(rec + 16 + std::uint32_t(std::int32_t(G<short>(block + 200))) * 4);
    const std::int32_t limit = G<int>(block + 680);
    if (correction != 0 && std::int32_t(lap_time) < limit) {
        const std::uint32_t split = rec + 96;
        f_06014ed4(split, lap_time, correction);
        push_record(rec + 76, G<uint>(split));
        if (keeps_total_time()) f_06014ed4(split, G<uint>(rec + 12), correction);
        push_record(rec + 72, G<uint>(split));
    } else {
        push_record(rec + 76, lap_time);
        const std::uint32_t total = keeps_total_time() ? G<uint>(rec + 12).get() : lap_time;
        push_record(rec + 72, total);
    }
    f_06014d58(block, rec);
}

// 0x06014c98: a two-player checkpoint of the car `block` (r14 / gbr): the correction (0x060150b4) kept at +0x52C,
// +0x554 steps on, and the total +0x50C pushed through +0x548, less the correction (BCD into +0x560) when it is
// non-zero and the total under +680 (at or over it, +0x57E = 1 and the total as it is); then the split display.
void f_06014c98(uint block) {
    const std::uint32_t correction = f_060150b4(block);
    const std::uint32_t rec = block + 0x500;
    G<uint>(rec + 44) = correction;
    G<uint>(rec + 84) = G<uint>(rec + 84) + 4;
    const std::uint32_t total = G<uint>(rec + 12);
    if (std::int32_t(total) >= G<int>(block + 680)) {
        G<byte>(rec + 126) = byte(1);
        push_record(rec + 72, total);
    } else if (correction == 0) {
        push_record(rec + 72, total);
    } else {
        f_06014ed4(rec + 96, total, correction);
        push_record(rec + 72, G<uint>(rec + 96));
    }
    f_06014d58(block, rec);
}

// 0x06014ce4: the lap end records (0x06014ce8) of the last lap, +200 - 1, of the car `block` (gbr; r3 `rec`).
uint f_06014ce4(uint block, uint rec) { return f_06014ce8(block, rec, G<short>(block + 200) - 1); }

// 0x06014ce8: the lap end records of the car `block` (gbr; r3 `rec` = block + 0x500) for the lap `index` (r0): its
// record pushed through +0x54C, +0x558 steps on, the lap start time +0x508 (the lap's on the arcade third course)
// pushed through +0x548, +0x554 steps on; the split display 0x06014d58; then +0x54C = +0x550 and +0x558 = +0x55C,
// and with a new best lap (bit 7 of byte +0x530) 6 longwords copied from the first to the second (0x06005674, its
// result r0); else r0 = that byte. r3 is kept.
uint f_06014ce8(uint block, uint rec, int index) {
    const std::uint32_t last = G<uint>(rec + 16 + std::uint32_t(index) * 4);
    push_record(rec + 76, last);
    G<uint>(rec + 88) = G<uint>(rec + 88) + 4;
    const std::uint32_t start = keeps_total_time() ? G<uint>(rec + 8).get() : last;
    push_record(rec + 72, start);
    G<uint>(rec + 84) = G<uint>(rec + 84) + 4;
    f_06014d58(block, rec);
    const std::uint32_t src = G<uint>(rec + 80);
    G<uint>(rec + 76) = src;
    const std::uint32_t dst = G<uint>(rec + 92);
    G<uint>(rec + 88) = dst;
    const std::int32_t flags = G<std::int8_t>(rec + 48);
    if (flags & 0x80) return f_06005674(6, src, dst);
    return std::uint32_t(flags);
}

// 0x06014d58: the split display of the car `block` (r14; r3 `rec` = block + 0x500). Mode 10 (0x060AA860): a cache
// purge (CCR = 0x11) and bit 0 (player 0x060B0000) or bit 1 of 0x060AA307 set. Otherwise by the record kind +0x501
// (0: nothing): +0x502 = 2 and the signed BCD difference (0x06014ec4) of the latest pushed time against the record
// at the same point: kind 2 the +0x54C list against +0x558's into +0x568, else the +0x548 list against +0x554's
// into +0x564.
void f_06014d58(uint block, uint rec) {
    if (G<short>(0x060aa860) == 10) {
        G<undefined1>(0xfffffe92) = 0x11;
        const std::uint32_t bit = block == 0x060b0000u ? 1u : 2u;
        G<byte>(0x060aa307) = byte(G<byte>(0x060aa307).get() | bit);
        return;
    }
    const std::int32_t kind = G<std::int8_t>(rec + 1);
    if (kind == 0) return;
    G<byte>(rec + 2) = byte(2);
    if (kind == 2) {
        f_06014ec4(rec + 104, G<uint>(G<uint>(rec + 76) - 4), G<uint>(G<uint>(rec + 88) - 4));
    } else {
        f_06014ec4(rec + 100, G<uint>(G<uint>(rec + 72) - 4), G<uint>(G<uint>(rec + 84) - 4));
    }
}

// 0x06014ddc: the running lap time of the car `block` (r14 / gbr): counters +0x505 minutes, +0x506 seconds, +0x507
// frames (0..29) step on by one frame and the BCD record of the current lap (+0x510 + lap +200 * 4: byte 1
// minutes, 2 seconds, 3 hundredths) follows them through the tables 0x060A1248 (frame -> hundredths) and
// 0x060A1208 (0..59 -> BCD). At 10 minutes (`limit`, r1) the record is +680 instead and nothing counts.
namespace {
void lap_time(uint block, int limit);
}  // namespace

void f_06014ddc(uint block) { lap_time(block, 10); }

// 0x06014dd8: as 0x06014ddc with a limit of 60 minutes (the 2P race).
void f_06014dd8(uint block) { lap_time(block, 60); }

namespace {
void lap_time(uint block, int limit) {
    const std::uint32_t r2 = block + 0x500;
    const std::uint32_t record = r2 + 16 + std::uint32_t(std::int32_t(G<short>(block + 200))) * 4;
    if (G<std::int8_t>(r2 + 5) == limit) {
        G<uint>(record) = G<uint>(block + 680).get();
        return;
    }
    const std::int32_t frame = G<std::int8_t>(r2 + 7) + 1;
    if (frame != 30) {
        G<std::int8_t>(r2 + 7) = std::int8_t(frame);
        G<byte>(record + 3) = G<byte>(0x060a1248 + std::uint32_t(frame)).get();
        return;
    }
    G<byte>(r2 + 7) = byte(0);
    G<byte>(record + 3) = byte(0);
    const std::int32_t second = G<std::int8_t>(r2 + 6) + 1;
    if (second != 60) {
        G<std::int8_t>(r2 + 6) = std::int8_t(second);
        G<byte>(record + 2) = G<byte>(0x060a1208 + std::uint32_t(second)).get();
        return;
    }
    G<byte>(r2 + 6) = byte(0);
    G<byte>(record + 2) = byte(0);
    const std::int32_t minute = G<std::int8_t>(r2 + 5) + 1;
    G<std::int8_t>(r2 + 5) = std::int8_t(minute);
    G<byte>(record + 1) = G<byte>(0x060a1208 + std::uint32_t(minute)).get();
}
}  // namespace

// 0x06014e34: the total race time of the car `block` (r14 / gbr): +0x50C = the time at the start of this lap +0x508
// plus the current lap's record (+0x510 + lap +200 * 4), added in BCD byte by byte (hundredths, seconds, minutes);
// a carry out of the minutes gives 0x00595999. Arcade (0x060AA860 == 0) on course 3 (0x060AA87E): nothing.
void f_06014e34(uint block) {
    if (G<short>(0x060aa860) == 0 && G<short>(0x060aa87e) == 3) return;
    const std::uint32_t r1 = block + 0x500;
    const std::uint32_t lap = G<uint>(r1 + 16 + std::uint32_t(std::int32_t(G<short>(block + 200))) * 4);
    f_06014e5a(r1 + 12, lap, G<uint>(r1 + 8));
}

// 0x06014e5a: the BCD time sum `a` (r12) + `b` (r13) (byte 1 minutes, 2 seconds, 3 hundredths) into `dest` (r11)
// bytes 3, 2, 1; a carry out of the minutes stores 0x00595999 over the whole longword instead of byte 1.
void f_06014e5a(uint dest, uint a, uint b) {
    BcdDigitPair d = f_06014e96(10, 10, 15, a & 0xff, b & 0xff);
    G<byte>(dest + 3) = byte(d.sum);
    const auto swap_b = [](std::uint32_t v) { return (v & 0xffff0000u) | ((v & 0xffu) << 8) | ((v >> 8) & 0xffu); };
    d = f_06014e90(d.carry, 6, 10, 15, swap_b(a), swap_b(b));
    G<byte>(dest + 2) = byte(d.sum);
    const auto swap_w = [](std::uint32_t v) { return (v << 16) | (v >> 16); };
    d = f_06014e90(d.carry, 6, 10, 15, swap_w(a), swap_w(b));
    if (d.carry != 0) {
        G<uint>(dest) = 0x00595999u;
        return;
    }
    G<byte>(dest + 1) = byte(d.sum);
}

// 0x06014e90: one BCD digit pair with a carry in: `a` (r9) and `b` (r10) cut to their low byte, `carry` (r1) added
// to `a`, then 0x06014e96.
BcdDigitPair f_06014e90(uint carry, uint tens_limit, uint units_limit, uint mask, uint a, uint b) {
    return f_06014e96(tens_limit, units_limit, mask, (a & 0xffu) + carry, b & 0xffu);
}

// 0x06014e96: add two BCD digit pairs `a` (r9) and `b` (r10): the units (& `mask` r6) wrap at `units_limit` (r5)
// carrying into the tens, the tens wrap at `tens_limit` (r4) with carry out r1; result r8 = tens << 4 + units.
BcdDigitPair f_06014e96(uint tens_limit, uint units_limit, uint mask, uint a, uint b) {
    std::uint32_t carry = 0;
    std::uint32_t units = (a & mask) + (b & mask);
    std::uint32_t tens_a = a >> 4;
    std::uint32_t tens = b >> 4;
    if (std::int32_t(units) >= std::int32_t(units_limit)) {
        units -= units_limit;
        tens_a += 1;
    }
    tens += tens_a;
    if (std::int32_t(tens) >= std::int32_t(tens_limit)) {
        tens -= tens_limit;
        carry = 1;
    }
    return {units + (tens << 4), carry};
}

// 0x06014ec4: the signed difference of two BCD times `a` (r12) and `b` (r13) into `dest` (r11): byte 0 = 0 when
// a >= b (signed), else 0x80 and the two swapped; then |a - b| by 0x06014ed4.
void f_06014ec4(uint dest, uint a, uint b) {
    std::uint8_t sign = 0;
    if (std::int32_t(a) < std::int32_t(b)) {
        std::swap(a, b);
        sign = 0x80;
    }
    G<byte>(dest) = byte(sign);
    f_06014ed4(dest, a, b);
}

// 0x06014ed4: the BCD time difference `a` (r12) - `b` (r13) (byte 1 minutes, 2 seconds, 3 hundredths) into `dest`
// (r11) bytes 3, 2, 1; a borrow out of the minutes stores 0x00095999 over the whole longword instead of byte 1.
void f_06014ed4(uint dest, uint a, uint b) {
    const auto swap_b = [](std::uint32_t v) { return (v & 0xffff0000u) | ((v & 0xffu) << 8) | ((v >> 8) & 0xffu); };
    const auto swap_w = [](std::uint32_t v) { return (v << 16) | (v >> 16); };
    BcdDigitDiff d = f_06014f28(10, 10, 15, a & 0xffu, b & 0xffu);
    G<byte>(dest + 3) = byte(d.diff);
    d = f_06014f0c(d.borrow, 6, 10, 15, swap_b(a), swap_b(b));
    G<byte>(dest + 2) = byte(d.diff);
    d = f_06014f0c(d.borrow, 6, 10, 15, swap_w(a), swap_w(b));
    if (d.borrow != 0) {
        G<uint>(dest) = 0x00095999u;
        return;
    }
    G<byte>(dest + 1) = byte(d.diff);
}

// 0x06014f0c: one BCD digit pair with a borrow in: `a` (r9) and `b` (r10) cut to their low byte, `borrow` (r1, 0 or
// -1) added to `a`; below 0 `a` becomes 0x59 and the pair is taken with the borrow out kept at -1 (entry
// 0x06014f2a); a units digit of 0xF becomes 9; then 0x06014f28.
BcdDigitDiff f_06014f0c(uint borrow, uint tens_limit, uint units_limit, uint mask, uint a, uint b) {
    std::uint32_t x = (a & 0xffu) + borrow;
    b &= 0xffu;
    if (std::int32_t(x) < 0) return bcd_sub_digits(0xffffffffu, tens_limit, units_limit, mask, 0x59, b);
    if ((x & 0xfu) == 15) x -= 6;
    return f_06014f28(tens_limit, units_limit, mask, x, b);
}

// 0x06014f28: subtract two BCD digit pairs `a` (r9) - `b` (r10): units (& `mask` r6) wrap at `units_limit` (r5)
// borrowing from the tens, the tens wrap at `tens_limit` (r4) with borrow out r1 = -1; result r7 = tens << 4 + units.
BcdDigitDiff f_06014f28(uint tens_limit, uint units_limit, uint mask, uint a, uint b) {
    return bcd_sub_digits(0, tens_limit, units_limit, mask, a, b);
}

// 0x06014f58: the finished car `block`'s (r14 / gbr) last times: with an in-between-frames correction (0x060150b4,
// r13) the current lap's record (+0x510 + lap +200 * 4) less it when under +680, and the total +0x50C less it too
// (not on the arcade third course; in mode 10 only when under +680); the best lap +0x530 = the lap's | 0x80000000
// when lower and 0x060AA82E is 0; then the course record +0x538 + 0x060AA882 = the sum of the 0x060AA006 laps'
// records (0x06014e5a).
void f_06014f58(uint block) {
    const std::uint32_t correction = f_060150b4(block);
    const std::uint32_t rec = block + 0x500;
    const std::uint32_t lap_record = rec + 16 + std::uint32_t(std::int32_t(G<short>(block + 200))) * 4;
    if (correction != 0) {
        const std::int32_t limit = G<int>(block + 680);
        const std::uint32_t lap_time = G<uint>(lap_record);
        if (std::int32_t(lap_time) < limit) {
            f_06014ed4(lap_record, lap_time, correction);
            const std::int32_t mode = G<short>(0x060aa860);
            if (mode != 0 || G<short>(0x060aa87e) != 3) {
                const std::uint32_t total = G<uint>(rec + 12);
                if (mode != 10 || std::int32_t(total) < G<int>(block + 680)) f_06014ed4(rec + 12, total, correction);
            }
        }
    }
    const std::uint32_t lap_time = G<uint>(lap_record);
    if (std::int32_t(lap_time) < G<int>(rec + 48) && G<char>(0x060aa82e) == 0) {
        G<uint>(rec + 48) = lap_time | 0x80000000u;
    }
    const std::uint32_t sum = rec + 56 + std::uint32_t(std::int32_t(G<short>(0x060aa882)));
    G<uint>(sum) = 0u;
    std::uint32_t n = std::uint32_t(std::int32_t(G<short>(0x060aa006)));
    for (std::uint32_t at = rec + 16;; at += 4) {
        f_06014e5a(sum, G<uint>(at), G<uint>(sum));
        if (--n == 0) break;
    }
}

}  // namespace stratos::game
