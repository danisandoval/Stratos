// Ported functions at 0x06006000-0x06006FFF: the cars' race callbacks and the car physics frame.
#include "game/fixed.h"
#include "game/functions.h"
#include "game/rate.h"
#include "game/wide.h"

namespace stratos::game {

// 0x06006014: the two-player cars' callbacks: car 0 master 0x0600619C / slave 0x06006680, car 1 0x060061DD /
// 0x060066BD (odd: run on the slave).
void f_06006014() {
    G<uint>(0x060b0000) = 0x0600619cu;
    G<uint>(0x060b0004) = 0x06006680u;
    G<uint>(0x060b0600) = 0x060061ddu;
    G<uint>(0x060b0604) = 0x060066bdu;
}

// 0x0600602c: nothing (an empty routine).
void f_0600602c() {}

// 0x06006030: the player car's first master callback (r14 / gbr = `object`): the next frames run 0x06006228 (bit 0
// of +0 kept); the start position (0x0600609c, table 0x002996D0), the course path (0x060090fc), +182 = 0x060AA300;
// one race frame (0x06006228), the course position (0x06007d68, 0x060081b8, 0x0600829c), the course's
// 0x0601bc94(0x060AA87E) and 0x0601d074(0x101).
void f_06006030(uint, uint object) {
    G<uint>(object) = 0x06006228u | (G<uint>(object) & 1);
    f_0600609c(object, 0x002996d0);
    f_060090fc(object);
    G<byte>(object + 182) = G<byte>(0x060aa300).get();
    f_06006228(0, object);
    f_06007d68(object);
    f_060081b8(object);
    f_0600829c(object);
    f_0601bc94(G<short>(0x060aa87e));
    f_0601d074(0x101);
}

// 0x0600609c: the start of the car `object` (r14 / gbr): +10 = 0, +245 = 4; position +24 / +28 / +32 and heading +16
// (+172 its negation) from the 16-byte entry of the course (0x060AA882 * 4) in `table` (r13); fixed handling
// constants (+124..+140, +60..+72); +684 = 0x039670B2 for model set 2 (+95), else 0x02DEC08F; the race constants
// 0x060AA100, 0x060AA16C..0x060AA174.
void f_0600609c(uint object, uint table) {
    G<undefined2>(object + 10) = 0;
    G<byte>(object + 245) = byte(4);
    const std::uint32_t e = table + std::uint32_t(std::int32_t(G<short>(0x060aa882))) * 4;
    G<uint>(object + 24) = G<uint>(e).get();
    G<uint>(object + 28) = G<uint>(e + 4).get();
    G<uint>(object + 32) = G<uint>(e + 8).get();
    const std::uint32_t heading = G<uint>(e + 12);
    G<uint>(object + 16) = heading;
    G<uint>(object + 172) = 0u - heading;
    G<uint>(object + 124) = 0x03e80000u;
    G<uint>(object + 128) = 0x08f40000u;
    G<uint>(object + 132) = 0x08f40000u;
    G<uint>(object + 136) = 0x04b00000u;
    for (std::uint32_t off = 60; off <= 72; off += 4) G<uint>(object + off) = 0x00033333u;
    G<uint>(object + 684) = G<std::int8_t>(object + 95) == 2 ? 0x039670b2u : 0x02dec08fu;
    G<uint>(0x060aa100) = 0x02dec08fu;
    G<uint>(0x060aa16c) = 0x03840000u;
    G<uint>(0x060aa170) = 0x0048d15au;
    G<uint>(0x060aa174) = 0x03baedfeu;
    G<uint>(object + 140) = 0x03200000u;
}

// 0x06006078: the ghost car's first master callback (r14 / gbr = `object`, 0x060B0600): the next frames run 0x06006254
// (bit 0 of +0 kept); the start (0x0600609c, table 0x002996D0), the course path (0x060090fc), +182 = 0x060AA300;
// one ghost frame (0x06006254).
void f_06006078(uint, uint object) {
    G<uint>(object) = 0x06006254u | (G<uint>(object) & 1);
    f_0600609c(object, 0x002996d0);
    f_060090fc(object);
    G<byte>(object + 182) = G<byte>(0x060aa300).get();
    f_06006254(0, object);
}

// 0x0600619c: car 0's first master callback in a two-player race (r14 / gbr = `object`): the next frames run
// 0x06006274 (bit 0 of +0 kept); the start (0x0600609c, table 0x00299710), the course path (0x060090fc), +182 = 1;
// one race frame (0x06006274), the view sector (0x06007d68), the points ahead (0x060082cc), the two views' scenery
// 0x0601bdf8 and 0x0601d074(0x101).
void f_0600619c(uint, uint object) {
    G<uint>(object) = 0x06006274u | (G<uint>(object) & 1);
    f_0600609c(object, 0x00299710);
    f_060090fc(object);
    G<byte>(object + 182) = 1;
    f_06006274(0, object);
    f_06007d68(object);
    f_060082cc(object);
    f_0601bdf8(G<short>(0x060aa87e));
    f_0601d074(0x101);
}

// 0x060061dc (no Ghidra function; installed as 0x060061DD, run on the slave): car 1's first callback: the next frames
// run 0x060062b4; the start (table 0x00299750), the course path, +182 = 2; one race frame (0x060062b4), the view
// sector against camera slot 0x060AAA64 (0x06007d2e), the points ahead (0x060082e4) and 0x0601d074(0x101).
void f_060061dc(uint, uint object) {
    G<uint>(object) = 0x060062b4u | (G<uint>(object) & 1);
    f_0600609c(object, 0x00299750);
    f_060090fc(object);
    G<byte>(object + 182) = 2;
    f_060062b4(0, object);
    f_06007d2e(object, 0x060aaa64);
    f_060082e4(object);
    f_0601d074(0x101);
}

// 0x06006214: set up the eight objects 0x060B0600.. for the race: 0x0600c664 when the mode 0x060AA860 is 0, else 0x0600c824.
void f_06006214() {
    if (G<short>(0x060aa860) == 0) f_0600c664();
    else f_0600c824();
}

namespace {
// On the odd sub-step: 0x0601646c's crash flag, bit 2 of +198 for a wall depth +256 of 0xB000 or more (doubled at 60,
// as 0x0601646c reads it). The depth is the step's own (0x06007718 clears it at every step), so a hit found on the odd
// step would be gone by the even one; the flag makes the next even step's 0x0601646c voice it (0x060AAA45 = 25).
void crash_flag(uint object) {
    if (rate::twice(G<int>(object + 256)) >= 0xb000) G<byte>(object + 198) = byte(G<byte>(object + 198) | 4);
}

// The player car's engine sound 0x0601633c on the even sub-step (tick 60, D0007). On the odd one only its landing
// flag: bit 0 of +198 when the ground bits +178 are set and the last step's +179 were not, which the next even step
// would no longer see.
void engine_sound(uint object) {
    if (rate::full()) return f_0601633c(object);
    if (G<short>(object + 8) == 2 || G<short>(object + 10) == 2) return;
    engine_sound_words(object);  // the engine's pitch and load words follow the car every step (worker AW)
    if (G<short>(object + 10) == 0) return;
    const short flags = G<short>(object + 178);
    if ((flags & 0xff) == 0 && flags != 0) G<byte>(object + 198) = byte(G<byte>(object + 198) | 1);
    crash_flag(object);
}

// A two-player car's engine sound 0x060163ec (`sound` its sound state) on the even sub-step at tick 60 (D0007 step 6):
// its events and its gear sound (0x06016998, every 8th 30 Hz frame) count 30 Hz frames. On the odd one the landing
// flag while racing (+10 not 0; as engine_sound), and the car's driver words (0x25A007C0 car 0, 0x25A007E0 car 1),
// which 0x060163ec writes at every call: the engine's pitch and load follow the car every step.
void battle_engine_sound(uint object, uint sound) {
    if (rate::full()) return f_060163ec(object, sound);
    if (G<short>(object + 10) != 0) {
        const short flags = G<short>(object + 178);
        if ((flags & 0xff) == 0 && flags != 0) G<byte>(object + 198) = byte(G<byte>(object + 198) | 1);
        crash_flag(object);
    }
    const std::uint32_t words = object == 0x060b0000 ? 0x25a007c0u : 0x25a007e0u;
    G<uint>(words) = (G<uint>(object + 140) >> 16) + 0x45u;
    std::uint32_t v = G<uint>(object + 160).get() << 4;
    v = ((v >> 16) | (v << 16)) << 1;
    if (!(16 > std::int32_t(v))) v = 15;
    G<uint>(words + 4) = v & 0xf;
}
}  // namespace

// 0x06006228: one race frame of the player car (r14 / gbr = `object`): 0x06008568, 0x06008604, 0x06006c4c,
// 0x0601633c, 0x06007eac, 0x0601465c, 0x06007cf8. At tick 60 (D0007) the engine sound's events and driver words
// (0x0601633c) go on the even sub-step: their counts and gates are in 30 Hz frames.
void f_06006228(uint, uint object) {
    f_06008568(object);
    f_06008604(object);
    f_06006c4c(object);
    engine_sound(object);
    f_06007eac(object);
    f_0601465c(object);
    f_06007cf8(object);
}

// 0x06006254: one frame of the ghost car (r14 / gbr = `object`; no pad: its controls come from the recording in
// 0x06008568): 0x06008568, 0x06006c4c, 0x06007eac, its laps (0x06014b4c), then the heading 0x06007cf8.
void f_06006254(uint, uint object) {
    f_06008568(object);
    f_06006c4c(object);
    f_06007eac(object);
    f_06014b4c(object);
    f_06007cf8(object);
}

// 0x06006274: one race frame of car 0 in a two-player race (r14 / gbr = `object`): 0x06008568, its pad 0x06008604,
// 0x06006c4c, the engine sound with state 0x060AA012 (0x060163ec), 0x06007eac, 0x0601465c; the lap time (0x06014dd8)
// while car 1's byte 0x060B06F5 is 6; then 0x06007cf8. At tick 60 (D0007 step 6) the engine sound's events and the
// lap time run on the even sub-step (30 Hz frames: the same times and quantisation).
void f_06006274(uint, uint object) {
    f_06008568(object);
    f_06008604(object);
    f_06006c4c(object);
    battle_engine_sound(object, 0x060aa012);
    f_06007eac(object);
    f_0601465c(object);
    if (G<std::int8_t>(0x060b06f5) == 6 && rate::full()) f_06014dd8(object);
    f_06007cf8(object);
}

// 0x060062b4: car 1's race frame: as 0x06006274 with pad 2 (0x060085fc), sound state 0x060AA026 and car 0's byte
// 0x060B00F5.
void f_060062b4(uint, uint object) {
    f_06008568(object);
    f_060085fc(object);
    f_06006c4c(object);
    battle_engine_sound(object, 0x060aa026);
    f_06007eac(object);
    f_0601465c(object);
    if (G<std::int8_t>(0x060b00f5) == 6 && rate::full()) f_06014dd8(object);
    f_06007cf8(object);
}

// 0x060062f4: one race frame of the player car after the start (r14 / gbr = `object`): as 0x06006228, and before the
// finish (+8 not 2) the lap time 0x06014ddc, the total time 0x06014e34 and the time left 0x0601459c; then the
// heading 0x06007cf8 and the stop check 0x06015380. At tick 60 (D0007) the engine sound and the clocks run on the
// even sub-step (30 Hz frames: the same times and quantisation); the laps every step (no line crossing missed).
void f_060062f4(uint, uint object) {
    f_06008568(object);
    f_06008604(object);
    f_06006c4c(object);
    engine_sound(object);
    f_06007eac(object);
    f_0601465c(object);
    if (G<short>(object + 8) != 2 && rate::full()) {
        f_06014ddc(object);
        f_06014e34(object);
        f_0601459c(object);
    }
    f_06007cf8(object);
    f_06015380(object);
}

namespace {
// The two-player race step after the start (0x06006360 car 0, 0x060063a8 car 1; r14 / gbr = `object`): physics with
// the car's pad, its engine sound state, 0x06007eac, the lap count 0x0601465c, the lap time 0x06014dd8, the total
// 0x06014e34, the clock 0x060145d4 with the car's bit, the heading 0x06007cf8 and the stop check 0x06015380.
// At tick 60 (D0007 step 6) both cars step every field through the converted player physics; the engine sound's events
// and the three clocks run on the even sub-step (30 Hz frames, as 0x060062f4's), the laps and the stop check every step.
void battle_step(uint object, bool second) {
    f_06008568(object);
    if (second) f_060085fc(object); else f_06008604(object);
    f_06006c4c(object);
    battle_engine_sound(object, second ? 0x060aa026 : 0x060aa012);
    f_06007eac(object);
    f_0601465c(object);
    if (rate::full()) {
        f_06014dd8(object);
        f_06014e34(object);
        f_060145d4(object, second ? 2 : 1);
    }
    f_06007cf8(object);
    f_06015380(object);
}
}  // namespace

// 0x06006340: car 1's step callback (installed by 0x060067a4): the same frame as the ghost car's 0x06006254.
void f_06006340(uint, uint object) { f_06006254(0, object); }

// 0x06006360:car 0's two-player step callback in the race (pad 0x06008604, sound state 0x060AA012, clock bit 1).
void f_06006360(uint, uint object) { battle_step(object, false); }

// 0x060063a8: car 1's (pad 2 0x060085fc, sound state 0x060AA026, clock bit 2).
void f_060063a8(uint, uint object) { battle_step(object, true); }

// 0x060063f0: the car callback once the car has stopped after the time ran out (r14 / gbr = `object`, riding in r5):
// clear the longword the pointer +0x56C points at, then 0x06007eac and 0x06007cf8.
void f_060063f0(uint, uint object) {
    G<uint>(G<uint>(object + 0x56c)) = 0u;
    f_06007eac(object);
    f_06007cf8(object);
}

// 0x0600640c: the player car's step callback once it has finished (installed by 0x0601465c; r14 / gbr = `object`,
// riding in r5): +10 = 2; outside the replay (+8 not 2) the last lap's times (0x06014f58), the lap start +0x508 =
// the total +0x50C, the lap end records (0x06014ce8 for the lap +200) and the new-best byte +0x530 cleared; then
// 0x060AA9E8 = 0, the callbacks 0x06006470 (+0) and 0x060068e0 (+4) with their bit 0 kept, the car at the course's
// finish pose (0x06007ab0), and this frame's 0x06006470.
void f_0600640c(uint m, uint object) {
    G<undefined2>(object + 10) = 2;
    if (G<short>(object + 8) != 2) {
        f_06014f58(object);
        const std::uint32_t rec = object + 0x500;
        G<uint>(rec + 8) = G<uint>(rec + 12).get();
        f_06014ce8(object, rec, G<short>(object + 200));
        // Mode 4: the best-lap flash (0x06011cdc) and the lap times (0x060121be); +48 is then cleared through r13,
        // which 0x060121be leaves at the same record.
        if (G<short>(0x060aa860) == 4) {
            f_06011cdc(rec);
            f_060121be(object, uint(std::int32_t(G<short>(object + 200))));
        }
        G<byte>(rec + 48) = 0;
    }
    G<uint>(0x060aa9e8) = 0u;
    G<uint>(object) = 0x06006470u | (G<uint>(object) & 1);
    G<uint>(object + 4) = 0x060068e0u | (G<uint>(object + 4) & 1);
    f_06007ab0(object);
    f_06006470(m, object);
}

// 0x06006470: the player car's step callback after the finish (r14 / gbr = `object`, riding in r5): the camera mode
// byte 0x060AA01A = 2 (the finish camera 0x0600fb2c), then physics without input: 0x06006c4c, 0x0601633c, 0x06007eac, 0x06007cf8.
void f_06006470(uint, uint object) {
    G<byte>(0x060aa01a) = 2;
    f_06006c4c(object);
    engine_sound(object);
    f_06007eac(object);
    f_06007cf8(object);
}

// 0x06006490: car 0's two-player step callback once it has finished (installed by 0x0601465c; r14 / gbr = `object`):
// the finish records (0x06006530), 0x060AA9E8 = 0, the callbacks 0x060064BE (+0) and 0x06006920 (+4) with bit 0 kept,
// the finish pose from 0x002995B0 (0x06007ab2), then this frame's 0x060064be (falls through).
void f_06006490(uint out, uint object) {
    f_06006530(object);
    G<uint>(0x060aa9e8) = 0u;
    G<uint>(object) = 0x060064beu | (G<uint>(object) & 1);
    G<uint>(object + 4) = 0x06006920u | (G<uint>(object + 4) & 1);
    f_06007ab2(object, 0x002995b0);
    f_060064be(out, object);
}

// 0x060064be: car 0 after the finish: the camera mode byte 0x060AA01A = 2, then physics without input (0x06006c4c),
// the engine sound (state 0x060AA012), 0x06007eac and 0x06007cf8.
void f_060064be(uint, uint object) {
    G<byte>(0x060aa01a) = 2;
    f_06006c4c(object);
    battle_engine_sound(object, 0x060aa012);
    f_06007eac(object);
    f_06007cf8(object);
}

// 0x060064e0: car 1's: as 0x06006490 with 0x060AAA9C, the callbacks 0x0600650E / 0x06006954 and the poses 0x00299640.
void f_060064e0(uint out, uint object) {
    f_06006530(object);
    G<uint>(0x060aaa9c) = 0u;
    G<uint>(object) = 0x0600650eu | (G<uint>(object) & 1);
    G<uint>(object + 4) = 0x06006954u | (G<uint>(object + 4) & 1);
    f_06007ab2(object, 0x00299640);
    f_0600650e(out, object);
}

// 0x0600650e: car 1 after the finish: as 0x060064be with the camera mode byte 0x060AA01E and sound state 0x060AA026.
void f_0600650e(uint, uint object) {
    G<byte>(0x060aa01e) = 2;
    f_06006c4c(object);
    battle_engine_sound(object, 0x060aa026);
    f_06007eac(object);
    f_06007cf8(object);
}

// 0x06006530: the two-player finish records (r14 / gbr = `object`): +10 = 2, the last lap's times (0x06014f58), the
// lap start +0x508 = the total +0x50C, the lap end records (0x06014ce8 for the lap +200), the byte +0x530 cleared.
void f_06006530(uint object) {
    G<undefined2>(object + 10) = 2;
    f_06014f58(object);
    const std::uint32_t rec = object + 0x500;
    G<uint>(rec + 8) = G<uint>(rec + 12).get();
    f_06014ce8(object, rec, G<short>(object + 200));
    G<byte>(rec + 48) = 0;
}

// 0x06006668: the player car's (0x060B0000) course position: 0x06007d68, 0x060081b8 and the points ahead
// (0x0600829c).
void f_06006668() {
    constexpr std::uint32_t kCar = 0x060b0000;
    f_06007d68(kCar);
    f_060081b8(kCar);
    f_0600829c(kCar);
}

// 0x06006638: the player car's draw callback (r14 / gbr = car object `object` 0x060B0000, riding in r5; r4 the view
// matrix `m`): the start countdown (0x0601310c with its state at 0x060AA178), the speed gauge needle (0x06010680),
// the car itself as kind 0 (0x060101e8) when the word 0x060AA01A is set, then the course position (0x06007d68,
// 0x060081b8, 0x0600829c).
void f_06006638(Ptr<int> m, uint object) {
    f_0601310c(object, 0x060aa178, m);
    f_06010680(object, m);
    if (G<short>(0x060aa01a) != 0) f_060101e8(m, 0, object);
    f_06007d68(object);
    f_060081b8(object);
    f_0600829c(object);
}

namespace {
// The tail of the two-player draw callbacks (r14 / gbr = `object`, r4 the view matrix `m`): the other car as kind 1
// in this view (0x060101e8 with gbr switched), then car 0's 0x06007d68 and 0x060082cc, or car 1's view sector against
// camera slot 0x060AAA64 (0x06007d2e) and 0x060082e4.
void battle_tail(Ptr<int> m, uint object, bool second) {
    f_060101e8(m, 1, second ? 0x060b0000 : 0x060b0600);
    if (second) {
        f_06007d2e(object, 0x060aaa64);
        f_060082e4(object);
    } else {
        f_06007d68(object);
        f_060082cc(object);
    }
}

// The car itself as kind 1 when its camera mode word (0x060AA01A car 0, 0x060AA01E car 1) is set, then the tail.
void battle_draw(Ptr<int> m, uint object, bool second) {
    if (G<short>(second ? 0x060aa01e : 0x060aa01a) != 0) f_060101e8(m, 1, object);
    battle_tail(m, object, second);
}

// After the finish (0x06006920 / 0x06006954): the car itself always, the tail, then the words 0x060AA000 /
// 0x060AA002 = 4.
void battle_finish_draw(Ptr<int> m, uint object, bool second) {
    f_060101e8(m, 1, object);
    battle_tail(m, object, second);
    G<short>(0x060aa000) = 4;
    G<short>(0x060aa002) = 4;
}

// In the race (0x06006858 / 0x0600689c): the gauge (0x06010674) while this car's +245 and the other's are under 8.
void battle_race_draw(Ptr<int> m, uint object, bool second) {
    if (G<std::int8_t>(object + 245) < 8 && G<std::int8_t>(second ? 0x060b00f5 : 0x060b06f5) < 8)
        f_06010674(object, m);
    battle_draw(m, object, second);
}
}  // namespace

// 0x06006680: car 0's two-player draw callback in the countdown (r14 / gbr = `object` 0x060B0000, riding in r5; r4
// the view matrix `m`): its countdown (0x0601327c, state 0x060AA178), the two-player gauge (0x06010674), itself as
// kind 1 when the word 0x060AA01A is set, car 1 as kind 1 in this view, then 0x06007d68 and 0x060082cc.
void f_06006680(Ptr<int> m, uint object) {
    f_0601327c(object, 0x060aa178, m);
    f_06010674(object, m);
    battle_draw(m, object, false);
}

// 0x060066bc (no Ghidra function; installed as 0x060066BD, run on the slave): car 1's: its countdown (0x060133b0,
// state 0x060AA190), the gauge, itself when the word 0x060AA01E is set, car 0, the view sector against camera slot
// 0x060AAA64 (0x06007d2e) and 0x060082e4.
void f_060066bc(Ptr<int> m, uint object) {
    f_060133b0(object, 0x060aa190, m);
    f_06010674(object, m);
    battle_draw(m, object, true);
}

// 0x06006858: car 0's two-player draw callback in the race (installed by its countdown at "GO").
void f_06006858(Ptr<int> m, uint object) { battle_race_draw(m, object, false); }

// 0x0600689c: car 1's (run on the slave when installed odd).
void f_0600689c(Ptr<int> m, uint object) { battle_race_draw(m, object, true); }

// 0x06006920: car 0's two-player draw callback after the finish (installed by 0x06006490).
void f_06006920(Ptr<int> m, uint object) { battle_finish_draw(m, object, false); }

// 0x06006954: car 1's (installed by 0x060064e0).
void f_06006954(Ptr<int> m, uint object) { battle_finish_draw(m, object, true); }

namespace {
// The replay car's draw (0x06006710 after its countdown, 0x0600680c): with the replay's gauges on (0x060AFE7C
// set; the replay sign is hidden then) the gauge needle (0x06010680), the car as kind 0 when the word 0x060AA01A is set, 0x06007d68 and
// 0x060081b8; else only the car as kind 0; then 0x0600829c.
void replay_draw(Ptr<int> m, uint object) {
    if (G<char>(0x060afe7c) != 0) {
        f_06010680(object, m);
        if (G<short>(0x060aa01a) != 0) f_060101e8(m, 0, object);
        f_06007d68(object);
        f_060081b8(object);
    } else {
        f_060101e8(m, 0, object);
    }
    f_0600829c(object);
}
}  // namespace

// 0x06006710: the player car's draw callback in a replay before it is under way (r14 / gbr = `object`, r4 the view
// matrix `m`): the replay countdown (0x06013f30, state 0x060AA178), then the car (replay_draw).
void f_06006710(Ptr<int> m, uint object) {
    f_06013f30(object, 0x060aa178, m);
    replay_draw(m, object);
}

// 0x0600680c (no Ghidra function; installed by the replay countdown at "GO"): the replay car's draw callback.
void f_0600680c(Ptr<int> m, uint object) { replay_draw(m, object); }

// 0x060066f8: the player car's draw callback in a replay drive (the staff roll; r14 / gbr = `object`, r4 the view
// matrix `m`): the undrawn countdown (0x06013e50, state 0x060AA178), the car as kind 0 (0x060101e8), 0x0600829c.
void f_060066f8(Ptr<int> m, uint object) {
    f_06013e50(object, 0x060aa178);
    f_060101e8(m, 0, object);
    f_0600829c(object);
}

// 0x06006754: the player car's draw callback in the race (after the countdown; r14 / gbr = `object`, r4 the view
// matrix `m`): the gauge needle (0x06010680) while +245 is under 8, the car as kind 0 (0x060101e8) when the word
// 0x060AA01A is set, then 0x06007d68, 0x060081b8 and 0x0600829c.
void f_06006754(Ptr<int> m, uint object) {
    if (G<std::int8_t>(object + 245) < 8) f_06010680(object, m);
    if (G<short>(0x060aa01a) != 0) f_060101e8(m, 0, object);
    f_06007d68(object);
    f_060081b8(object);
    f_0600829c(object);
}

// 0x06006784 (no Ghidra function; the draw callback 0x060067a4 installs): the ghost car (r14 / gbr = `object`, r4 the
// view matrix `m`) as kind 0 (0x060101e8); unless bit 3 of 0x06040062 is set, the word 0x060AA182 counts the frames
// and odd ones draw it as kind 3.
void f_06006784(Ptr<int> m, uint object) {
    int kind = 0;
    if ((G<byte>(0x06040062) & 8) == 0) {
        const short n = short(G<short>(0x060aa182) + 1);
        G<short>(0x060aa182) = n;
        if ((n & 1) != 0) kind = 3;
    }
    f_060101e8(m, kind, object);
}

// 0x060067a4: car 1 (0x060B0600) in state 4 takes its race callbacks when the race state 0x060AA180 asks: state 2
// installs the step callback 0x06006340 (+0; +10 = 1), state 6 the draw callback 0x06006784 (+4); both go on to
// state 4.
void f_060067a4() {
    constexpr std::uint32_t kCar1 = 0x060b0600, kState = 0x060aa180;
    if (G<short>(kCar1 + 8) != 4) return;
    short state = G<short>(kState);
    if (state == 2) {
        G<undefined4>(kCar1) = 0x06006340u;
        G<undefined2>(kCar1 + 10) = 1;
        G<undefined2>(kState) = 4;
        state = 4;
    }
    if (state == 6) {
        G<undefined4>(kCar1 + 4) = 0x06006784u;
        G<undefined2>(kState) = 4;
    }
}

// 0x060067d0: the cars' positions for the other CPU's work: the player car's word +10 to 0x060AA02E, then +24, +32,
// +36 and +44 of the player car and of the 8 objects from 0x060B0600 (0x200 apart) as 4 longwords each from
// 0x060AFD00.
void f_060067d0() {
    G<short>(0x060aa02e) = G<short>(0x060b0000 + 10);
    std::uint32_t out = 0x060afd00;
    auto copy = [&](std::uint32_t object) {
        for (std::uint32_t off : {24u, 32u, 36u, 44u}) {
            G<int>(out) = G<int>(object + off);
            out += 4;
        }
    };
    copy(0x060b0000);
    for (std::uint32_t object = 0x060b0600, n = 0; n < 8; ++n, object += 0x200) copy(object);
}

// 0x06006848: the replay drive's draw callback once under way (r14 / gbr = `object`, r4 the view matrix `m`): the
// car as kind 0 (0x060101e8), then 0x0600829c.
void f_06006848(Ptr<int> m, uint object) {
    f_060101e8(m, 0, object);
    f_0600829c(object);
}

// 0x060068e0: the player car's draw callback after the finish (r14 / gbr = `object`, riding in r5; r4 the view
// matrix `m`): the gauge needle (0x06010680) in the replay (+8 == 2) or in modes above 2 (0x060AA860), the car as
// kind 0 (0x060101e8), 0x06007d68, 0x060081b8, 0x0600829c, then the words 0x060AA000 and 0x060AA002 = 5.
void f_060068e0(Ptr<int> m, uint object) {
    if (G<short>(object + 8) == 2 || G<short>(0x060aa860) > 2) f_06010680(object, m);
    f_060101e8(m, 0, object);
    f_06007d68(object);
    f_060081b8(object);
    f_0600829c(object);
    G<undefined2>(0x060aa000) = 5;
    G<undefined2>(0x060aa002) = 5;
}

// 0x06006988: the draw callback (+4) of a race object in sight: draw it as kind 0 (0x060101e8 with r5 = 0) with the
// matrix `m` (r4); the object (r14) rides in r5.
void f_06006988(Ptr<int> m, uint object) { f_060101e8(m, 0, object); }

// 0x06006990: the draw callback (+4) of a race object out of sight: nothing. (The host draws it in the enhanced
// widescreen when it is on the widened screen, read-only: worker BF.)
void f_06006990(Ptr<int> m, uint object) { wide::car_unseen(m.addr, object); }

namespace {
// The scenes 0x06006a18 moves on to (longwords at 0x06006B40, by byte offset).
uint race_exit_scene(uint offset) { return G<uint>(0x06006b40 + offset).get(); }
}  // namespace

// 0x06006a18: leave the race scene by the mode word 0x060AA860 (a byte offset into the table at 0x06006A24):
// 0 Championship: retired (state 0x060B00F5 10) gives the game over (offset 0x14), or the ending's scene (0x0C,
// bit 0 of 0x060AA82A set) past the last course 0x060AA87E 3; a finish moves to the next course (+1, offset 8,
// without the sound reset), except from course 2 when not first (0x060B00B6) or when the extra stage was earned
// (0x060AA810 2 and bit 0 of 0x060AA82A) -- then the ending's scene; else from course 2 bit 1 of 0x06040062 (Lakeside
// open in the other modes); from course 3, bit 2 of 0x06040062 (the Lancia Stratos) for a win with 0x060AA808 set
// (Arcade difficulty above Easy) and the ending's scene with bit 0 of 0x060AA82A cleared; 2 retired (0x14) or not (4);
// 4..8 offset 4; 10 the two-player result: 0x060B00B6 2 when 0x060AA868 is 0x200 (else 1), offset 0x10, the
// win counts +0xC8 of each car in state 8 raised. The sound reset 0x0601753c and the course record 0x06006b58
// follow, except as noted.
void f_06006a18() {
    const std::int16_t mode = G<short>(0x060aa860);
    const std::int8_t state = G<std::int8_t>(0x060b00f5);
    uint offset = 4;
    switch (mode) {
    case 0: {
        const std::int16_t course = G<short>(0x060aa87e);
        bool ending;
        if (state == 10) {
            ending = course == 3;
            offset = 0x14;
        } else if (course == 3) {
            if (G<std::int8_t>(0x060aa808) != 0 && G<std::int8_t>(0x060b00b6) == 1)
                G<byte>(0x06040062) = byte(G<byte>(0x06040062) | 4);
            G<byte>(0x060aa82a) = byte(G<byte>(0x060aa82a) & 0xfe);
            ending = false;
            offset = 0x0c;
        } else {
            ending = false;
            if (course == 2) {
                if (G<std::int8_t>(0x060b00b6) != 1 ||
                    (G<std::int8_t>(0x060aa810) == 2 && (G<byte>(0x060aa82a) & 1) != 0))
                    ending = true;
                else
                    G<byte>(0x06040062) = byte(G<byte>(0x06040062) | 2);
            }
            if (!ending) {
                G<short>(0x060aa87e) = short(course + 1);
                G<uint>(0x060a001c) = race_exit_scene(8);
                f_06006b58();
                return;
            }
        }
        if (ending) {
            G<byte>(0x060aa82a) = byte(G<byte>(0x060aa82a) | 1);
            offset = 0x0c;
        }
        break;
    }
    case 2: offset = state == 10 ? 0x14 : 4; break;
    case 10: {
        G<std::int8_t>(0x060b00b6) = std::int8_t(G<short>(0x060aa868) == 0x200 ? 2 : 1);
        G<uint>(0x060a001c) = race_exit_scene(0x10);
        for (const uint car : {0x060b0000u, 0x060b0600u})
            if (G<std::int8_t>(car + 0xf5) == 8) G<short>(car + 0xc8) = short(G<short>(car + 0xc8) + 1);
        f_0601753c();
        return;
    }
    default: offset = 4; break;
    }
    f_0601753c();
    G<uint>(0x060a001c) = race_exit_scene(offset);
    f_06006b58();
}

// 0x06006b58: in a one-player game (0x060AA810 0), keep the course's result in the block 0x060AFE00 by the course
// offset 0x060AA882 (a multiple of 4): the grid place 0x060B00B6 to the byte at +offset/4, the record 0x060B0574 to
// +4+offset, 0x060B050C to +0x14 and the five longwords at 0x060B0510 to +0x18 + offset x 5; then 0x20 longwords
// from 0x060B0500 to 0x060B0580 (0x06005674 with r8 / r9 as set).
void f_06006b58() {
    if (G<std::int8_t>(0x060aa810) != 0) return;
    const uint base = 0x060afe00;
    const uint course = uint(std::int32_t(G<short>(0x060aa882)));
    G<std::int8_t>(base + (course >> 2)) = G<std::int8_t>(0x060b00b6).get();
    G<uint>(base + 4 + course) = G<uint>(0x060b0574).get();
    G<uint>(base + 0x14) = G<uint>(0x060b050c).get();
    const uint dst = base + course * 5 + 24;
    for (uint k = 0; k < 5; ++k) G<uint>(dst + 4 * k) = G<uint>(0x060b0510 + 4 * k).get();
    f_06005674(0x20, 0x060b0500, 0x060b0580);
}

// 0x06006bbc (hook, slot 0x060AA9F0, one player): the rotation parameters from the camera 0x060AA9B0 straight into
// the slot (0x06015f6e).
void f_06006bbc(undefined4, uint slot) { f_06015f6e(0x060aa9b0, slot); }

// 0x06006bd4 (hook, slot 0x060AA9F0): the rotation parameters of the frame (0x06015fd4).
void f_06006bd4(undefined4, uint slot) { f_06015fd4(slot); }

// 0x06006bc4 (hook, slot 0x060AA9F0, a replay drive with the view toggled, 0x060AFE7C): the rotation parameters
// from the camera 0x060AA9B0 straight into the slot (0x06015f6e), then kept as last frame's (0x06015fc8).
void f_06006bc4(undefined4, uint slot) {
    f_06015f6e(0x060aa9b0, slot);
    f_06015fc8();
}

// 0x06006ba8: the race scene's exit outside its mode 0 (a race quit from the pause menu, ...): 0x060B00F5 = 10 (12 unless 0x060AA821 is 1), then the course
// results are kept (0x06006b58).
void f_06006ba8() {
    G<std::int8_t>(0x060b00f5) = std::int8_t(G<std::int8_t>(0x060aa821) == 1 ? 10 : 12);
    f_06006b58();
}

// 0x06006bdc (hook, slot 0x060AAAA4, two players; no Ghidra function): as 0x06006bbc from the second camera 0x060AAA64.
void f_06006bdc(undefined4, uint slot) { f_06015f6e(0x060aaa64, slot); }

namespace {
// neg: two's complement negation of a longword (wraps at INT_MIN as the SH-2 does).
std::int32_t neg32(std::int32_t v) { return std::int32_t(0u - std::uint32_t(v)); }
// (mach << 8) | (macl >> 24): bits 24..55 of a MAC sum.
std::int32_t bits24(std::int64_t s) { return std::int32_t(std::uint32_t(std::uint64_t(s) >> 24)); }
}  // namespace

static void damp_velocity(uint block, int first_depth, int load);

// 0x06006c4c: one physics frame of the car `block` (r14 / gbr): 0x0600975c, the +808 smoothing (0x06008774) into
// +48 unless +245 is 8, the air drift 0x06007954, the predicted position (+24 + +36.., to +0x118) and angles (+12 +
// +112 >> 4.., to +292) for the wheel ground contacts 0x06007718, the wheel points now and predicted (0x0600760c),
// 0x06007080, 0x0600755c, 0x06007304, the wheel loads +0x104.. (halved per axle with both bits of +178), the forces
// 0x0600716c, the speed (+148, +236), 0x06009124, the integration 0x06007020 / 0x06006fa4 / 0x06006f60 /
// 0x06006ee4, gravity (-124 on +40 off the ground), position += velocity, 0x06006e24, 0x06006dac, 0x06006df4.
void f_06006c4c(uint block) {
    f_0600975c(block);
    G<uint>(block + 48) = G<std::int8_t>(block + 245) == 8 ? 0u : uint(f_06008774(block));
    f_06007954(block);
    // The slip and wall clearance queries require the full prediction. On
    // the second half 0x06007718 also samples the actual tick endpoint.
    const uint x = G<uint>(block + 24) + G<uint>(block + 36);
    const uint y = G<uint>(block + 28) + G<uint>(block + 40);
    const uint z = G<uint>(block + 32) + G<uint>(block + 44);
    G<uint>(block + 0x118) = x;
    G<uint>(block + 0x11c) = y;
    G<uint>(block + 0x120) = z;
    G<uint>(block + 292) = uint(G<int>(block + 112) >> 4) + G<uint>(block + 12);
    G<uint>(block + 296) = uint(G<int>(block + 116) >> 4) + G<uint>(block + 16);
    G<uint>(block + 300) = uint(G<int>(block + 120) >> 4) + G<uint>(block + 20);
    const int first_depth = rate::sub() ? G<int>(block + 256).get() : 0;
    f_06007718(block, int(x), int(y), int(z));
    f_0600760c(block, block + 0x190, block + 0x124, block + 0x118);
    f_0600760c(block, block + 0x240, block + 12, block + 24);
    f_06007080(block);
    f_0600755c(block);
    f_06007304(block);
    // The wheel loads per axle: +0x104 / +0x108 from the pairs +0x270 / +0x278, +0x10c / +0x110 from +0x280 / +0x288,
    // halved when both bits of the axle (3, then 12) are set in +178.
    std::int32_t mask = 3;
    for (uint i = 0; i < 2; ++i, mask <<= 2) {
        const uint p = block + 0x270 + 8 * i;
        uint a = G<uint>(p) + G<uint>(p + 4);
        uint b = G<uint>(p + 16) + G<uint>(p + 20);
        if ((G<std::int8_t>(block + 178) & mask) == mask) {
            a = uint(std::int32_t(a) >> 1);
            b = uint(std::int32_t(b) >> 1);
        }
        G<uint>(block + 0x104 + 4 * i) = a;
        G<uint>(block + 0x10c + 4 * i) = b;
    }
    f_0600716c(block);
    const uint speed = f_06007bac(block + 36);
    G<uint>(block + 148) = speed;
    G<uint>(block + 236) = speed;
    // (r7 = +0x1b8 at this call only reaches a frame slot of 0x06009124 that feeds its empty hooks)
    f_06009124(block, block + 0x29c, block + 0x290);
    f_06007020(block);
    f_06006fa4(block);
    f_06006f60(block);
    const std::int32_t before[3] = {G<int>(block + 36), G<int>(block + 40), G<int>(block + 44)};
    f_06006ee4(block);
    if (G<std::int8_t>(block + 178) == 0) G<uint>(block + 40) = G<uint>(block + 40) - uint(rate::half(124));
    if (G<short>(block + 10) == 0) {
        G<uint>(block + 36) = 0u;
        G<uint>(block + 44) = 0u;
    }
    // At tick 60 (D0007) each step moves by half the velocity, plus a quarter of the step's own velocity change (the
    // forces and gravity; not the wall push). A tick moves the car by its velocity after the tick's change, v0 + a; two
    // plain half steps moved it v0 / 2 + a / 4 + (v0 + a) / 2 = v0 + 3a / 4, so the halves did not add up to the whole:
    // braking ran 0.4 units long and accelerating short (worker BD). With the quarter they add up to v0 + a.
    const auto move = [&](uint off, int i) {
        const std::int32_t v = G<int>(block + off);
        std::int32_t d = rate::half(v);
        if (rate::halves() && G<short>(block + 10) != 0) d += std::int32_t(uint(v) - uint(before[i])) >> 2;
        return uint(d);
    };
    const uint px = G<uint>(block + 24) + move(36, 0);
    const uint py = G<uint>(block + 28) + move(40, 1);
    const uint pz = G<uint>(block + 32) + move(44, 2);
    G<uint>(block + 24) = px;
    G<uint>(block + 28) = py;
    G<uint>(block + 32) = pz;
    // The original applies impact drag after moving, so it must not shorten the
    // second half of the same move. Keep both geometric pushes immediate.
    if (first_depth > 0) damp_velocity(block, first_depth, G<int>(block + 256));
    else f_06006e24(block);
    f_06006dac(block);
    f_06006df4(block);
}

// 0x06006dac: limit the speed of the car `block` (gbr): above 0x25097 the velocity +36 / +40 / +44 is scaled to it
// (each component times 0x25097 over the speed, on the division unit).
void f_06006dac(uint block) {
    constexpr std::int32_t kMax = 0x25097;
    const std::int32_t speed = std::int32_t(f_06007bac(block + 36));
    if (kMax >= speed) return;
    for (uint off = 36; off <= 44; off += 4)
        G<int>(block + off) = sh2::div64(std::int64_t(G<int>(block + off)) * kMax, speed);
}

// 0x06006df4: wrap the angles +12 / +16 / +20 of the car `block` (r14) into -pi..pi (16.16 radians).
void f_06006df4(uint block) {
    constexpr std::int32_t kPi = 0x3243f, kTwoPi = 0x6487f;
    for (uint p = block + 12; p < block + 24; p += 4) {
        const std::int32_t a = G<int>(p);
        if (a > 0) {
            if (a > kPi) G<int>(p) = a - kTwoPi;
        } else if (a < -kPi) {
            G<int>(p) = a + kTwoPi;
        }
    }
}

// 0x06006e24: velocity damping of the car `block` (gbr): on the ground (+256 > 0) all of +36 / +40 / +44 by 0xfd71
// less 0xf000 x +256 on surface 3 (0x060AA87E), else 0xfef9 less +256 x the parameter +48 of the car data (+144),
// not below 0; off the ground with +178 set, +36 / +44 by the parameter +44; then with state +10 == 2, +36 / +44 by
// 0xf700.
static void wall_drag(uint block, int load, bool half_base) {
    std::int32_t base, part;
    if (G<short>(0x060aa87e) == 3) {
        base = 0xfd71;
        part = sh2::fixmul(load, 0xf000);
    } else {
        base = 0xfef9;
        part = sh2::fixmul(load, G<int>(G<uint>(block + 144) + 48));
    }
    if (half_base) {
        const std::int64_t q = std::int64_t(rate::root_q32(base)) - (std::int64_t(part) << 16);
        const std::uint64_t keep = q < 0 ? 0 : std::uint64_t(q);
        for (uint off = 36; off <= 44; off += 4) G<int>(block + off) = rate::mul_q32(G<int>(block + off), keep);
    } else {
        std::int32_t keep = std::int32_t(uint(base) - uint(part));
        if (keep < 0) keep = 0;
        G<int>(block + 36) = sh2::fixmul(keep, G<int>(block + 36));
        G<int>(block + 40) = sh2::fixmul(keep, G<int>(block + 40));
        G<int>(block + 44) = sh2::fixmul(keep, G<int>(block + 44));
    }
}

void f_06006e24(uint block) {
    damp_velocity(block, 0, G<int>(block + 256));
}

static void damp_velocity(uint block, int first_depth, int load) {
    // A hit on the first half owns the tick's drag. With two hits each
    // contributes its own depth and half of the base factor.
    if (first_depth > 0) wall_drag(block, first_depth, load > 0);
    if (load > 0) {
        if (!rate::halves() || rate::sub()) wall_drag(block, load, rate::halves());
    } else if (first_depth == 0 && G<std::int8_t>(block + 178) != 0) {
        const std::int32_t keep = G<int>(G<uint>(block + 144) + 44);
        G<int>(block + 36) = rate::scale(keep, G<int>(block + 36));
        G<int>(block + 44) = rate::scale(keep, G<int>(block + 44));
    }
    if (G<short>(block + 10) == 2) {
        G<int>(block + 36) = rate::scale(0xf700, G<int>(block + 36));
        G<int>(block + 44) = rate::scale(0xf700, G<int>(block + 44));
    }
}

// 0x06006ee4: integrate the car `block` (gbr): velocity +36 / +40 / +44 plus the high half of the summed forces
// +668 / +672 / +676 times 0x418937, shifted down 4 (+40 also with the longword at 0x06006F5C times +0x2ac); angles
// +12 / +16 / +20 plus the angular velocities +112 / +116 / +120 shifted down 4.
// At tick 60 (D0007) each step adds half of each increment (rate::half).
void f_06006ee4(uint block) {
    constexpr std::int32_t k = 0x418937;
    G<uint>(block + 36) = uint(rate::half(sh2::mul_high(G<int>(block + 668), k) >> 4)) + G<uint>(block + 36);
    const std::int64_t sy =
        std::int64_t(G<int>(block + 672)) * k + std::int64_t(G<int>(0x06006f5c)) * G<int>(block + 0x2ac);
    const uint vy = uint(rate::half(std::int32_t(sy >> 32) >> 4)) + G<uint>(block + 40);
    const uint vz = uint(rate::half(sh2::mul_high(G<int>(block + 676), k) >> 4)) + G<uint>(block + 44);
    G<uint>(block + 40) = vy;
    G<uint>(block + 44) = vz;
    const uint ax = G<uint>(block + 12) + uint(rate::half(G<int>(block + 112) >> 4));
    const uint ay = G<uint>(block + 16) + uint(rate::half(G<int>(block + 116) >> 4));
    const uint az = G<uint>(block + 20) + uint(rate::half(G<int>(block + 120) >> 4));
    G<uint>(block + 12) = ax;
    G<uint>(block + 16) = ay;
    G<uint>(block + 20) = az;
}

// 0x06006f60: on the ground (+256) below the speed 0x17B4 (+148), turn the yaw rate +116 towards the ground normal
// pair +184 / +188 crossed with the heading +0x16c / +0x174 (bits 12..43 of the sum, high half of its product with
// 0x30413EB6, subtracted).
void f_06006f60(uint block) {
    if (G<int>(block + 256) == 0) return;
    if (G<int>(block + 148) > 0x17b4) return;
    const std::int64_t s = std::int64_t(G<int>(block + 188)) * neg32(G<int>(block + 0x16c)) +
                           std::int64_t(G<int>(block + 0x174)) * G<int>(block + 0xb8);
    const std::int32_t t = std::int32_t(std::uint32_t(std::uint64_t(s) >> 12));
    G<uint>(block + 116) = G<uint>(block + 116) - uint(rate::half(sh2::mul_high(t, 0x30413eb6)));
}

// 0x06006fa4: angle damping of the car `block` (gbr): unless +178 is 15, the pitch +12 less k x a x |a| (k 0x6B85)
// and, when the roll +20 and its rate +120 have the same sign, the roll by 0x8000 (state +250 6 or 7) or 0x13330;
// then the yaw rate +116 less bits 24..55 of the car data's (+144) +12 x +0xd8 plus +16 x +116.
// At tick 60 (D0007) each step takes half of each decrement (+0xd8 is kept as a per-tick change, 0x0600755c).
void f_06006fa4(uint block) {
    auto damp = [](std::int32_t a, std::int32_t k) {
        std::int32_t d = sh2::fixmul(a, sh2::fixmul(k, a));
        if (a < 0) d = neg32(d);
        return std::int32_t(uint(a) - uint(rate::half(d)));
    };
    if (G<std::int8_t>(block + 178) != 15) {
        G<int>(block + 12) = damp(G<int>(block + 12), 0x6b85);
        const std::int32_t roll = G<int>(block + 20);
        if ((G<int>(block + 120) ^ roll) >= 0) {
            const short state = G<short>(block + 250);
            const std::int32_t k = (state == 6 || state == 7) ? 0x8000 : 0x13330;
            G<int>(block + 20) = damp(roll, k);
        }
    }
    const uint data = G<uint>(block + 144);
    const std::int64_t s = std::int64_t(G<int>(data + 12)) * G<int>(block + 0xd8) +
                           std::int64_t(G<int>(data + 16)) * G<int>(block + 116);
    G<uint>(block + 116) = G<uint>(block + 116) - uint(rate::half(bits24(s)));
}

}  // namespace stratos::game
