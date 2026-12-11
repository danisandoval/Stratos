// Ported functions at 0x06030000-0x06030FFF: the result of a race against the best-times lists, and the name entry's
// clock.
#include "game/functions.h"

namespace stratos::game {

// 0x06030cb8: the name `info` (r2: the letters in bits 0-23) through the replacement list at 0x06030CE0 (pairs of
// longwords, ended by a negative one): a name equal to an entry's first longword becomes its second, the top byte
// kept. Returns r2.
uint f_06030cb8(uint info) {
    const std::uint32_t name = info & 0xffffff;
    for (std::uint32_t p = 0x06030ce0;; p += 8) {
        const std::int32_t key = G<int>(p);
        if (key < 0) return info;
        if (name == std::uint32_t(key)) return (info & 0xff000000u) + G<uint>(p + 4);
    }
}

// 0x06030d84: place the player's time in the best-times list of the mode (0x060A8C70..0x060A8C7C cleared first):
// mode 0 the list by 0x060AA80C and 0x060AA811 at 0x06041000 (16 entries), mode 2 by course at 0x06041010 (8),
// the other modes by course, transmission, 0x060AA811 and car at 0x06041020 (5). Except in mode 6 and in mode 4
// from 0x060B00F5 = 10 on, the time 0x060B058C goes into a copy of the list (0x0602e8ea), which is copied back; the
// split times 0x060AA400 go to the record at +0x110 of the list's slot (0x06030f50) and the ghost (0x0602fcb4).
// 0x060A8C62 = the new entry's place, or -1 when the time is not good enough. Modes 4 and up also place the lap time
// 0x060B0530 in the one-entry lap list at +40 (0x060A8C63 = 0 when it went in, and then the lap's splits 0x060AA658
// to the record's +40, 0x06030f68); the others set 0x060A8C63 = 1. Then the backup save (0x0602fc40).
void f_06030d84() {
    G<uint>(0x060a8c70) = 0;
    G<uint>(0x060a8c74) = 0;
    G<uint>(0x060a8c78) = 0;
    G<uint>(0x060a8c7c) = 0;
    constexpr std::uint32_t kCopy = 0x060a8cf0;
    const int mode = G<short>(0x060aa860);
    int count = 16, longs = 32;
    std::uint32_t at;
    if (mode == 0) {
        const int index = G<char>(0x060aa80c) - 1 + int(std::uint32_t(std::int32_t(G<char>(0x060aa811))) >> 1);
        at = 0x06041000 + std::uint32_t(index) * 4;
    } else if (mode == 2) {
        count = 8;
        longs = 16;
        at = 0x06041010 + std::uint32_t(std::int32_t(G<short>(0x060aa87e))) * 4;
    } else {
        count = 5;
        longs = 10;
        const int index = G<short>(0x060aa87e) * 16 + G<char>(0x060aa80a) * 4 + G<char>(0x060aa811) * 2 +
                          G<char>(0x060aa809);
        at = 0x06041020 + std::uint32_t(index) * 4;
    }
    const std::uint32_t table = G<uint>(at);
    std::int32_t place = -1;
    if (mode != 6 && !(mode == 4 && G<char>(0x060b00f5) >= 10)) {
        const Sh2Rank r = f_0602e8ea(0x060b058c, table, count, 0);
        G<uint>(0x060a8c74) = G<uint>(0x060a8c70) - kCopy + table;
        for (int i = 0; i < longs; ++i) G<uint>(table + std::uint32_t(i) * 4) = G<uint>(kCopy + std::uint32_t(i) * 4).get();
        f_06030f50(0x060aa400, G<uint>(at + 0x110));
        f_0602fcb4();
        if (r.r7 <= 0) place = r.r9;
    }
    G<char>(0x060a8c62) = char(place);
    if ((std::uint32_t(mode) >> 2) != 0) {
        const Sh2Rank lap = f_0602e8ea(0x060b0530, table + 40, 1, 8);
        G<char>(0x060a8c63) = char(lap.r7);
        G<uint>(0x060a8c7c) = G<uint>(0x060a8c78) - kCopy + table;
        G<uint>(table + 40) = G<uint>(kCopy + 40).get();
        G<uint>(table + 44) = G<uint>(kCopy + 44).get();
        if (lap.r7 == 0) f_06030f68(0x060aa658, G<uint>(at + 0x110) + 40);
    } else {
        G<char>(0x060a8c63) = 1;
    }
    f_0602fc40(0, 0, 0, 0);
}

// 0x06030f50: save the split times at `times` (r4) into `record` (r5) for the mode (0x06030fa0, r1 = 0): mode 0 16
// of them (48 with 0x060AA80C = 3), mode 2 15 on course 0 and 12 on the others, the other modes 18 (0x06030f94).
void f_06030f50(uint times, uint record) {
    const int mode = G<short>(0x060aa860);
    if (mode == 0) {
        f_06030fa0(times, record, G<char>(0x060aa80c) == 3 ? 48 : 16, 0);
    } else if (mode == 2) {
        f_06030fa0(times, record, G<short>(0x060aa87e) == 0 ? 15 : 12, 0);
    } else {
        f_06030f94(times, record, 0);
    }
}

// 0x06030f68: save the 6 split times of a lap at `times` (r4) into `record` (r5), always (r1 = 1; 0x06030f98).
void f_06030f68(uint times, uint record) { f_06030f98(times, record, 1); }

// 0x06030f94: 18 split times (0x06030fa0, `keep` r1 as given).
void f_06030f94(uint times, uint record, int keep) { f_06030fa0(times, record, 18, keep); }

// 0x06030f98: 6 split times (0x06030fa0, `keep` r1 as given).
void f_06030f98(uint times, uint record, int keep) { f_06030fa0(times, record, 6, keep); }

// 0x06030fa0: save `count` (r6) split times from `times` (r4) into `record` (r5) as their differences (16-bit words
// after a leading longword). Nothing when two splits up to the first non-positive one are more than 6 apart in their
// high halves (or exactly 6 counts as 0). With `keep` (r1) > 0 the leading longword is `keep`; else it is the time
// 0x060B050C, and the record is only replaced when its leading longword is not positive or greater than that time.
void f_06030fa0(uint times, uint record, int count, int keep) {
    std::uint32_t prev = 0;
    std::uint32_t p = times;
    for (int n = count; n != 0; --n) {
        const std::int32_t t = G<int>(p);
        p += 4;
        if (t <= 0) break;
        std::uint32_t gap = (std::uint32_t(t) - prev) >> 16;
        if (gap == 6) gap = 0;
        if (std::int32_t(gap) > 0) return;
        prev = std::uint32_t(t);
    }
    std::int32_t lead = keep;
    if (keep <= 0) {
        lead = G<int>(0x060b050c);
        const std::int32_t old = G<int>(record);
        if (old > 0 && lead >= old) return;
    }
    G<int>(record) = lead;
    record += 4;
    prev = 0;
    for (int n = count; n != 0; --n) {
        const std::uint32_t t = G<uint>(times);
        times += 4;
        G<short>(record) = short(t - prev);
        record += 2;
        prev = t;
    }
}

// 0x06030ff4: the name entry's clock (slot callback; r14 / gbr = `slot` 0x060E5280, riding in r5): every +4 frames
// (counted in +8) the BCD seconds +56 go down by one (0x0603106c draws them); when they run out the current letter
// slot (0x060E5300 + 0x80 x 0x060A8C6C, which steps on) gets the callback 0x0603177c with letter -1, 0x060A8C6D = 1
// and sound 6 (0x06016fbc).
void f_06030ff4(uint, uint slot) {
    std::int32_t frames = G<int>(slot + 8) - 1;
    if (frames == 0) {
        std::int32_t seconds = G<int>(slot + 56) - 1;
        if (seconds < 0) {
            G<int>(slot + 56) = seconds;
            const std::int8_t letter = G<std::int8_t>(0x060a8c6c);
            G<std::int8_t>(0x060a8c6c) = std::int8_t(letter + 1);
            const std::uint32_t entry = 0x060e5300 + ((std::uint32_t(std::int32_t(letter)) << 8) >> 1);
            G<uint>(entry) = 0x0603177cu;
            G<short>(entry + 70) = -1;
            G<std::int8_t>(0x060a8c6d) = 1;
            f_06016fbc(6);
            return;
        }
        if ((seconds & 0xc) == 0xc) seconds -= 6;
        G<int>(slot + 56) = seconds;
        f_0603106c(std::uint32_t(seconds));
        frames = G<int>(slot + 4);
    }
    G<int>(slot + 8) = frames;
}

}  // namespace stratos::game
