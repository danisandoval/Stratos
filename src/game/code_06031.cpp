// Ported functions at 0x06031000-0x06031FFF: the best-times table drawn as VDP2 pattern names.
#include "game/functions.h"

namespace stratos::game {

namespace {
// 0x06031408 with its register output: when the byte `value` is not 0, write a 2x2 cell character for it (32-bit
// names from 0x400938) at `dst` and move `dst` past it.
undefined4 write_letter(std::uint32_t& dst, std::uint32_t value) {
    const std::uint32_t c = value & 0xff;
    if (c == 0) return 0;
    const std::uint32_t v = c * 4 + 0x400938;
    G<std::uint32_t>(dst + 0) = v;
    G<std::uint32_t>(dst + 4) = v + 2;
    G<std::uint32_t>(dst + 0x100) = v + 0x6c;
    G<std::uint32_t>(dst + 0x104) = v + 0x6e;
    dst += 8;
    return 0x400938;
}
}  // namespace

// 0x0603106c: draw the two BCD digits of `seconds` (r11) on VDP2 at 0x25E390CA and 0x25E390D0: 3 x 3 cells of each
// digit's names (18 bytes a digit at 0x0283E970 plus the set's bias 0x060A8CC8), plus 0x1000 (0x0601d93c).
void f_0603106c(uint seconds) {
    const std::uint32_t base = G<uint>(0x060a8cc8);
    f_0601d93c(((seconds & 0xfffffff0u) >> 4) * 18 + 0x0283e970 + base, 0x25e390ca, 0x1000, 3, 3);
    f_0601d93c((seconds & 15) * 18 + 0x0283e970 + base, 0x25e390d0, 0x1000, 3, 3);
}

namespace {
// 0x060310d8: draw the best-times list at `entries` (r7): 8 entries (16 in mode 0) as rows 0x100 bytes apart from
// 0x25E3C48E (0x06031144), ranked with ties sharing a rank; the list scrolled to -128 (0x060AA876 / 0x060AA87A).
void draw_list(std::uint32_t entries) {
    const std::uint32_t end = entries + (G<short>(0x060aa860) == 0 ? 128 : 64);
    G<short>(0x060aa876) = -128;
    G<short>(0x060aa87a) = -128;
    std::uint32_t row = 0x25e3c48e;
    int position = 1, rank = 1;
    std::uint32_t at = entries;
    do {
        const std::uint32_t time = G<uint>(at);
        at = f_06031144(at, row, rank);
        row += 0x100;
        ++position;
        if (G<uint>(at) != time) rank = position;
    } while (at != end);
}
}  // namespace

// 0x060310d4: draw the best-times list of the race from the copy at 0x060A8CF0 (0x060310d8).
void f_060310d4() { draw_list(0x060a8cf0); }

// 0x06031134: draw the best-times list of the race from the list itself (0x0602c9e8 with 0; 0x060310d8).
void f_06031134() { draw_list(std::uint32_t(f_0602c9e8(0))); }

// 0x06031144: draw one best-times entry (`entry` r7: the BCD time, then the letters, car and transmission as at
// 0x06031314) as 16-bit names on the row `row` (r8): the rank `rank` (r9) when >= 0 (0x0602cbd8), the time at +26
// (+28 for times under ten minutes in mode 0 with 0x060AA80C = 3; 0x0602caf8, digits 0x0602cba4), the letters at
// +10 (0x0603120c), the car at +56 (2 x 3 cells from 2, or 14 for bit 24) and the transmission at +44 (6 x 2 cells
// from 0x101A, 0x1032 for bits 28-29). Returns r7 past the entry.
uint f_06031144(uint entry, uint row, int rank) {
    if (rank >= 0) f_0602cbd8(P<short>(row), rank);
    const std::uint32_t time = G<uint>(entry);
    std::uint32_t at = row;
    if (G<short>(0x060aa860) == 0 && G<char>(0x060aa80c) == 3 && (time & 0xf00000) == 0) at += 2;
    f_0602caf8(at + 26, time, Ptr<code>(0x0602cba4));
    const std::uint32_t info = G<uint>(entry + 4);
    f_0603120c(row + 10, info);
    const std::uint32_t car = ((info >> 24) & 1) * 12 + 2;
    for (std::uint32_t i = 0; i < 3; ++i) {
        G<ushort>(row + 56 + i * 2) = ushort(car + i * 2);
        G<ushort>(row + 184 + i * 2) = ushort(car + 6 + i * 2);
    }
    const short gearbox = ((info >> 28) & 3) != 0 ? short(0x101a + 24) : short(0x101a);
    f_0602ef2e(gearbox, P<short>(row + 44), 6, 2);
    return entry + 8;
}

// 0x0603120c: write the three letters of `info` (r5: bits 16-23, 8-15, 0-7) from `dst` (r4) as 16-bit names
// (0x06031230); returns r4 past them.
uint f_0603120c(uint dst, uint info) {
    dst = f_06031230(dst, info >> 16);
    dst = f_06031230(dst, info >> 8);
    return f_06031230(dst, info);
}

// 0x06031230: one letter (`letter` r2, its low byte; 0 is skipped): 2 x 2 cells of 16-bit names from
// letter x 4 + 0x10E (the row below + 108) at `dst` (r4); returns r4 past it.
uint f_06031230(uint dst, uint letter) {
    const std::uint32_t c = letter & 0xff;
    if (c == 0) return dst;
    const std::uint32_t v = c * 4 + 0x10e;
    G<ushort>(dst) = ushort(v);
    G<ushort>(dst + 2) = ushort(v + 2);
    G<ushort>(dst + 128) = ushort(v + 108);
    G<ushort>(dst + 130) = ushort(v + 110);
    return dst + 4;
}

// 0x06031438: one letter slot of the name entry's wheel (slot callback; r14 / gbr = `slot` in 0x060E4400..0x060E5200,
// riding in r5). Letter step 8 (0x060A8C6D) sets +60 = 40, step 9 the slot's state +68 = 3. The colour +4 from the
// words at 0x060316D8 by the slot's distance from the current one (0x060A8C68). The matrix: identity (0x06017d18),
// moved by 0x060316CC, turned X 0x280 and Z -0xC00, about Y by +28 plus the wheel angle 0x060A8C64, moved by +12,
// turned back, then X by +24 - 0x280. Then the state +68 (table at 0x06031550): 0 set up (+8 the index x 4, the model
// +36 from 0x06048074, the place on the wheel +28 = index x 4 x 0x235, the neighbours +72 / +76 around the 29 slots,
// +20 = -0x36000, +60 = 1, state 1); 1 nothing; 2 the facing slot: unless a letter animates, the colour cycles
// through the table by 0x060A8C34 (0..55, even entries); 3 (the entry ends): +60 frames, sound 4 from slot 0 when it
// runs out, then the slot flies off (+20 by -0x6800, +24 by -0x380) for 160 frames; 4: slot off, letter step 11.
// Unless state 2 returned, the matrix scaled by 0x9E00 and, when on screen (0x0601d8d4, radius 1.0), the model drawn
// (0x0601db20).
void f_06031438(uint, uint slot) {
    const std::int8_t step = G<std::int8_t>(0x060a8c6d);
    if (step == 8) G<int>(slot + 60) = 40;
    if (step == 9) G<short>(slot + 68) = 3;
    constexpr std::uint32_t kColours = 0x060316d8;
    std::int32_t at = std::int32_t(((G<uint>(0x060a8c68) - 0x060e4400) << 2) >> 8) - G<short>(slot + 70) * 2 - 2;
    if (at < 0) at += 58;
    G<int>(slot + 4) = G<short>(kColours + std::uint32_t(at));
    const std::uint32_t m = f_06017d18();
    const Ptr<int> mat = P<int>(m);
    f_06017dd0(mat, P<int>(0x060316cc));
    f_06017f76(mat, 0x280);
    f_06018012(mat, -0xc00);
    f_06017fc2(mat, G<int>(slot + 28) + G<int>(0x060a8c64));
    f_06017dd0(mat, P<int>(slot + 12));
    f_06017fc2(mat, -(G<int>(slot + 28) + G<int>(0x060a8c64)));
    f_06018012(mat, 0xc00);
    f_06017f76(mat, G<int>(slot + 24) - 0x280);
    switch (G<short>(slot + 68)) {
    case 0: {
        const std::uint32_t index4 = std::uint32_t(std::int32_t(G<short>(slot + 70))) * 4;
        G<uint>(slot + 8) = index4;
        G<uint>(slot + 36) = G<uint>(0x06048074 + index4).get();
        G<int>(slot + 28) = std::int32_t(short(index4)) * 0x235;
        std::uint32_t next = slot + 0x80;
        if (next == 0x060e5280) next = 0x060e4400;
        G<uint>(slot + 72) = next;
        std::uint32_t prev = slot - 0x80;
        if (prev == 0x060e4380) prev = 0x060e5200;
        G<uint>(slot + 76) = prev;
        G<int>(slot + 56) = 0;
        G<int>(slot + 12) = 0;
        G<int>(slot + 16) = 0;
        G<int>(slot + 24) = 0;
        G<int>(slot + 32) = 0;
        G<int>(slot + 20) = -0x36000;
        G<int>(slot + 60) = 1;
        G<short>(slot + 68) = 1;
        break;
    }
    case 1: break;
    case 2: {
        if (step > 0) return;
        std::int32_t cycle = G<int>(0x060a8c34);
        if (step >= 0 || cycle > 0) ++cycle;
        if (cycle == 56) cycle = 0;
        G<int>(0x060a8c34) = cycle;
        G<int>(slot + 4) = G<short>(kColours + (std::uint32_t(cycle) & ~1u));
        break;
    }
    case 3: {
        std::int32_t wait = G<int>(slot + 60);
        if (wait > 0) {
            --wait;
            if (wait == 0 && G<short>(slot + 70) == 0) f_06016fbc(4);
            G<int>(slot + 60) = wait;
            break;
        }
        G<int>(slot + 20) = G<int>(slot + 20) - 0x6800;
        G<int>(slot + 24) = G<int>(slot + 24) - 0x380;
        const std::int32_t n = G<int>(slot + 56) + 1;
        G<int>(slot + 56) = n;
        if (n < 0xa0) break;
        G<short>(slot + 68) = 4;
        [[fallthrough]];
    }
    case 4:
        G<uint>(slot) = 0;
        G<std::int8_t>(0x060a8c6d) = 11;
        G<short>(slot + 68) = 0;
        break;
    default: sat::fatal("0x06031438: letter slot state outside its table");
    }
    f_06017ebc(mat, 0x9e00, 0x9e00, 0x9e00);
    if (f_0601d8d4(mat, 0x10000)) f_0601db20(P<undefined4>(m), G<uint>(slot + 36), G<uint>(slot + 4));
}

// 0x06031714 (slave job): the player's car on the name entry screen: the object 0x060E4000 (r14 / gbr) gets the car
// model +92 = transmission 0x060AA80A (10 for 2), +94 = 0, position +24 = 0x1800, +28 = -0x10000, +32 = 0x54000 and
// angles +12 = +20 = 0, +16 = 0x7F80 plus the wheel angle 0x060A8C64; drawn with matrix 0x060D1000, kind 1
// (0x060104fc).
void f_06031714() {
    constexpr std::uint32_t car = 0x060e4000;
    const std::int8_t model = G<std::int8_t>(0x060aa80a);
    G<std::int8_t>(car + 92) = model == 2 ? std::int8_t(10) : model;
    G<std::int8_t>(car + 94) = 0;
    G<int>(car + 24) = 0x1800;
    G<int>(car + 28) = -0x10000;
    G<int>(car + 32) = 0x54000;
    G<int>(car + 12) = 0;
    G<int>(car + 20) = 0;
    G<int>(car + 16) = G<int>(0x060a8c64) + 0x7f80;
    f_060104fc(P<int>(0x060d1000), 1, car);
}

namespace {
// 0x06031b18 (r3): whether the name entered so far (0x060A8C6C letters: 1, 2, or all three of the +70 words of the
// entered-letter slots, each + 1, a byte each) is in the list at 0x06031B68 (longwords, ended by a negative one).
bool name_listed() {
    const std::int8_t count = G<std::int8_t>(0x060a8c6c);
    std::uint32_t name = 0;
    std::uint32_t at = 0x060e5346;
    for (int i = 1; i <= 3; ++i, at += 0x80) {
        if (count == i) break;
        if (i > 1) name <<= 8;
        name += std::uint32_t(std::int32_t(G<short>(at)) + 1);
    }
    for (std::uint32_t p = 0x06031b68;; p += 4) {
        const std::int32_t v = G<int>(p);
        if (v < 0) return false;
        if (std::uint32_t(v) == name) return true;
    }
}

// The draw of an entered-letter slot (0x0603178e): identity (0x06017d18), moved by +12 and 0x06031B7C, turned X
// 0x280, moved by 0x06031B88 and 0x06031BA0, turned X by +28, moved by 0x06031B94, turned X by +24 - 0x280, scaled
// by 0x9E00 and, when on screen (0x0601d8d4, radius 1.0), the model +36 drawn in colour 0x14DF (0x0601db20).
void draw_entered(std::uint32_t slot) {
    const std::uint32_t m = f_06017d18();
    const Ptr<int> mat = P<int>(m);
    f_06017dd0(mat, P<int>(slot + 12));
    f_06017dd0(mat, P<int>(0x06031b7c));
    f_06017f76(mat, 0x280);
    f_06017dd0(mat, P<int>(0x06031b88));
    f_06017dd0(mat, P<int>(0x06031ba0));
    f_06017f76(mat, G<int>(slot + 28));
    f_06017dd0(mat, P<int>(0x06031b94));
    f_06017f76(mat, G<int>(slot + 24) - 0x280);
    f_06017ebc(mat, 0x9e00, 0x9e00, 0x9e00);
    if (f_0601d8d4(mat, 0x10000)) f_0601db20(P<undefined4>(m), G<uint>(slot + 36), 0x14df);
}

// The slot taken off (0x06031ab6): state +68 = 0 and no callback; not drawn.
void entered_off(std::uint32_t slot) {
    G<short>(slot + 68) = 0;
    G<uint>(slot) = 0;
}
}  // namespace

// 0x0603177c: an entered-letter slot (slot callback; r14 / gbr = `slot` 0x060E5300 + 0x80 x n, riding in r5), by its
// state +68 (table at 0x06031BAC):
// 0 just entered: the facing wheel slot's letter (+70) and model (0x06048000 by its +8). Letter 27 (back) takes the
//   last letter back (or, with one entered, none); letter 28 (END) or a clock run-out (+70 < 0) ends the entry: the
//   clock stops, letter step 9 (8 when the clock ran out), the slot and the ones after it blank (-1) - or, on the
//   first slot, all three slots get letter 26 and model 0x0604C660 laid out in a row. Any other letter: sound 5 and
//   state 2.
// 1 entered: on the frame an END is chosen (step 1, facing 0x060E5200) with the clock running (r13 > 0), a name
//   in the list at 0x06031B68 (0x06031b18) is refused: the slot flies off (state 4), and the last letter's slot also
//   drops the END slot and resets the count (0x060A8C6C = 0, step 1 - the old count; sound 3).
// 2 / 3 the letter flies into place (32 then 48 frames; step 2, then 0); 4 it flies off (84 frames; then step + 1,
//   0x060A8C6E = 0 and off); 5 off.
// `clock` is the r13 the loop leaves at 0x060308d2: the clock slot's seconds (+56 of 0x060E5280); the slots run
// before this one in the pass leave it so on the frames where state 1 reads it.
void f_0603177c(uint, uint slot) {
    switch (G<short>(slot + 68)) {
    case 0: {
        std::int32_t letter = G<short>(slot + 70);
        if (letter >= 0) {
            const std::uint32_t facing = G<uint>(0x060a8c68);
            G<uint>(slot + 36) = G<uint>(0x06048000 + G<uint>(facing + 8)).get();
            letter = G<short>(facing + 70);
            G<short>(slot + 70) = short(letter);
            if (letter == 27) {
                const std::int8_t count = G<std::int8_t>(0x060a8c6c);
                if (count == 1) {
                    G<std::int8_t>(0x060a8c6c) = 0;
                    G<std::int8_t>(0x060a8c6d) = 0;
                } else {
                    const std::uint32_t last = slot - 0x80;
                    G<int>(last + 56) = 0;
                    G<int>(last + 60) = 0x1e00;
                    G<short>(last + 68) = 4;
                    G<std::int8_t>(0x060a8c6c) = std::int8_t(count - 2);
                    G<std::int8_t>(0x060a8c6d) = -1;
                    f_06016fbc(3);
                }
                entered_off(slot);
                return;
            }
        } else {
            letter = 28;
        }
        for (std::uint32_t o = 12; o <= 32; o += 4) G<int>(slot + o) = 0;
        if (letter != 28) {
            G<int>(slot + 56) = 0;
            f_06016fbc(5);
            G<short>(slot + 68) = 2;
            break;
        }
        constexpr std::uint32_t kClockSlot = 0x060e5280;
        G<uint>(kClockSlot) = 0;
        G<std::int8_t>(0x060a8c6d) = G<int>(kClockSlot + 56) < 0 ? 8 : 9;
        if (slot != 0x060e5300) {
            G<short>(slot + 70) = -1;
            if (slot == 0x060e5380) G<short>(slot + 0xc6) = -1;
            entered_off(slot);
            return;
        }
        std::uint32_t s = slot;
        for (std::int32_t i = -1; i < 2; ++i, s += 0x80) {
            G<uint>(s) = 0x0603177cu;
            G<short>(s + 70) = 26;
            G<uint>(s + 36) = 0x0604c660u;
            G<int>(s + 12) = (i * 0xc0) << 8;
            G<int>(s + 16) = 0x4800;
            G<int>(s + 20) = 0x38000;
            G<int>(s + 24) = -0x8000;
            G<int>(s + 28) = -0x8000;
            G<short>(s + 68) = 1;
        }
        break;
    }
    case 1: {
        const std::int32_t clock = G<int>(0x060e5338);
        if (G<std::int8_t>(0x060a8c6d) != 1 || clock <= 0 || G<uint>(0x060a8c68) != 0x060e5200) break;
        if (!name_listed()) break;
        G<short>(slot + 68) = 4;
        G<int>(slot + 56) = 0;
        G<int>(slot + 60) = 0x1e00;
        const std::int8_t count = G<std::int8_t>(0x060a8c6c);
        if (slot != 0x060e5300 + ((std::uint32_t(std::int32_t(count - 2)) << 8) >> 1)) break;
        G<uint>(slot + 0x80) = 0;
        G<std::int8_t>(0x060a8c6c) = 0;
        G<std::int8_t>(0x060a8c6d) = std::int8_t(-(count - 1));
        f_06016fbc(3);
        break;
    }
    case 2: {
        const std::int32_t from = G<std::int8_t>(0x060a8c6c) - 2;
        G<int>(slot + 12) = G<int>(slot + 12) + std::int32_t(short(from)) * 0x500;
        G<int>(slot + 24) = G<int>(slot + 24) - 0x100;
        G<int>(slot + 28) = G<int>(slot + 28) - 0x400;
        G<int>(slot + 16) = G<int>(slot + 16) - 0x240;
        const std::int32_t n = G<int>(slot + 56) + 1;
        G<int>(slot + 56) = n;
        if (n == 32) {
            G<short>(slot + 68) = 3;
            G<std::int8_t>(0x060a8c6d) = 2;
        }
        break;
    }
    case 3: {
        const std::int32_t from = G<std::int8_t>(0x060a8c6c) - 2;
        G<int>(slot + 12) = G<int>(slot + 12) + std::int32_t(short(from)) * 0x240;
        G<int>(slot + 24) = G<int>(slot + 24) - 0x600;
        G<int>(slot + 16) = G<int>(slot + 16) + 0xa00;
        G<int>(slot + 20) = G<int>(slot + 20) + 0x3600;
        const std::int32_t n = G<int>(slot + 56) + 1;
        G<int>(slot + 56) = n;
        if (n == 48) {
            G<short>(slot + 68) = 1;
            G<std::int8_t>(0x060a8c6d) = 0;
        }
        break;
    }
    case 4: {
        const std::int32_t from = G<std::int8_t>(0x060a8c6c) - 1;
        G<int>(slot + 12) = G<int>(slot + 12) + std::int32_t(short(from)) * 0x400;
        G<int>(slot + 24) = G<int>(slot + 24) - 0x400;
        const std::int32_t rise = G<int>(slot + 60) - 0x140;
        G<int>(slot + 16) = G<int>(slot + 16) + rise;
        G<int>(slot + 60) = rise;
        G<int>(slot + 20) = G<int>(slot + 20) + 0x9000;
        const std::int32_t n = G<int>(slot + 56) + 1;
        G<int>(slot + 56) = n;
        if (n == 84) {
            G<std::int8_t>(0x060a8c6d) = std::int8_t(G<std::int8_t>(0x060a8c6d) + 1);
            G<byte>(0x060a8c6e) = 0;
            entered_off(slot);
            return;
        }
        break;
    }
    case 5: entered_off(slot); return;
    default: sat::fatal("0x0603177c: entered-letter state outside its table");
    }
    draw_entered(slot);
}

// 0x0603125a: draw the best-times screen: the two header blocks on both planes (0x25E2C000 and 0x25E2E000), then
// the 16 entries of the table at 0x06041220 (0x06041320 for the second set, 0x06042A3A == 1), ranked with ties
// sharing a rank; rows 0x200 apart with a gap after the 8th.
undefined4 f_0603125a() {
    f_0602ef4a(0x300a44, P<int>(0x25e2c238), 0x10, 4);
    f_0602ef4a(0x300b84, P<int>(0x25e2c718), 0x1f, 2);
    f_0602ef4a(0x300a44, P<int>(0x25e2e238), 0x10, 4);
    f_0602ef4a(0x300b84, P<int>(0x25e2e718), 0x1f, 2);
    std::uint32_t entry = G<char>(0x06042a3a) == 1 ? 0x06041320 : 0x06041220;
    std::uint32_t row = 0x25e2c91c;
    int position = 1, rank = 1;
    for (int left = 16; left != 0; --left) {
        const std::uint32_t time = G<std::uint32_t>(entry);
        f_06031314(P<uint>(entry), int(row), rank);
        entry += 8;
        row += 0x200;
        if (left == 9) row += 0x1000;
        ++position;
        if (G<std::uint32_t>(entry) != time) rank = position;
    }
    return 9;
}

// 0x06031314: draw one entry (two longwords at `entry`: the BCD time, then three letters in bits 0-23, the car in
// bit 24 and the transmission in bits 28-29) on the row at `base`, with its rank when `rank` >= 0.
undefined4 f_06031314(Ptr<uint> entry, int base, int rank) {
    const std::uint32_t row = std::uint32_t(base);
    if (rank >= 0) f_0602cc0a(P<undefined4>(row), rank);
    const std::uint32_t time = G<std::uint32_t>(entry.addr);
    std::uint32_t at = row;
    // Times under ten minutes move one character right (mode 0, second set).
    if (G<short>(0x060aa860) == 0 && G<char>(0x06042a3a) == 1 && (time & 0xf00000) == 0) at += 4;
    f_0602caf8(at + 0x34, time, Ptr<code>(0x0602cbba));
    const std::uint32_t info = G<std::uint32_t>(entry.addr + 4);
    f_060313e4(P<int>(row + 0x14), info);
    const std::uint32_t car = 0x3008f4 + ((info >> 24) & 1) * 12;
    G<std::uint32_t>(row + 0x70) = car;
    G<std::uint32_t>(row + 0x74) = car + 2;
    G<std::uint32_t>(row + 0x78) = car + 4;
    G<std::uint32_t>(row + 0x170) = car + 6;
    G<std::uint32_t>(row + 0x174) = car + 8;
    G<std::uint32_t>(row + 0x178) = car + 10;
    const int gearbox = ((info >> 28) & 3) != 0 ? 0x300924 : 0x30090c;
    return f_0602ef4a(gearbox, P<int>(row + 0x58), 6, 2);
}

// 0x060313e4: write the three letters of `value` (bits 16-23, 8-15, 0-7) at `dst`; a 0 byte is skipped.
undefined4 f_060313e4(Ptr<int> dst, uint value) {
    std::uint32_t p = dst.addr;
    write_letter(p, value >> 16);
    write_letter(p, value >> 8);
    return write_letter(p, value);
}

// 0x06031408: one letter (see write_letter).
undefined4 f_06031408(Ptr<int> dst, uint value) {
    std::uint32_t p = dst.addr;
    return write_letter(p, value);
}

// 0x06031bc4: the best-times screen after a race (scene; the next one is 0x06032378, 0x0601f978 with 0x060AA821 =
// 1, 0x06015408 with 0x060B00F5 = 12): 0x060A8CA1 = 0 and the course reset in mode 0; without a name entry first its
// screen (0x06031c88); the VDP2 registers 0x06032360 (0x0602d370); the palette cycle 0x060E4000 (colour sets
// 0x060B8600 / 0x060B8800 / 0x060B8A00 into 0x060B8C00, 18 colours); then the loop (0x06031e40) from state 0.
void f_06031bc4() {
    G<uint>(0x060a001c) = 0x06032378u;
    G<byte>(0x060a8ca1) = 0;
    if (G<short>(0x060aa860) == 0) G<short>(0x060aa87e) = 0;
    if (G<char>(0x060aa821) == 1) G<uint>(0x060a001c) = 0x0601f978u;
    if (G<char>(0x060b00f5) == 12) G<uint>(0x060a001c) = 0x06015408u;
    if (G<char>(0x060a8c6f) == 1) f_06031c88();
    f_0602d370(0x06032360);
    constexpr std::uint32_t cycle = 0x060e4000;
    G<uint>(cycle + 4) = 0x060b8600u;
    G<uint>(cycle + 8) = 0x060b8800u;
    G<uint>(cycle + 12) = 0x060b8c00u;
    G<int>(cycle + 16) = 18;
    G<int>(cycle + 20) = 0;
    G<uint>(cycle + 24) = 0x060b8a00u;
    G<int>(cycle + 28) = 0;
    G<byte>(0x060a8c61) = 0;
    f_06031e40();
}

// 0x06031c88: the name-entry screen's set-up without the name entry (as 0x0602ffda's): the NAME set (disc file list
// 0x06031CC0 with the bias 0x038A7D00, or the cartridge: 0x0602d2b8 from 0x06032300), the colours 0x0603231C
// (0x0602d330), bytes 0x060AA80D / 0x060AA80B, 0x060173ac, sound 8 / 15, the bias at 0x060A8CC8, the VDP2 blocks
// (the last one in palette 0x6000) and the scroll words 0x060AA8B0..0x060AA8B4 cleared.
void f_06031c88() {
    f_06004600();
    f_06015e40();
    std::uint32_t bias = 0x038a7d00;
    if ((G<byte>(0x060aa803) & 0x10) != 0) {
        f_0600f550(0x06031cc0);
    } else {
        bias = 0;
        f_0602d2b8(0x06032300, 0);
    }
    f_0602d330(0x0603231c, bias);
    G<byte>(0x060aa80d) = 1;
    G<byte>(0x060aa80b) = 1;
    f_060173ac(1, 0);
    G<byte>(0x060aa80d) = 1;
    G<short>(0x060aaa24) = 0;
    f_0600f756(8, 15);
    G<uint>(0x060a8cc8) = bias;
    f_0601d694(P<undefined4>(0x25e18040), P<undefined4>(0x25e20040), 0x16c0);
    f_0601d986(0, P<undefined2>(0x25e28000), 0x002c001c);
    f_0601d938(bias + 0x0283ea3c, 0x25e40000, 0x7000);
    f_0601d938(bias + 0x0283e65c, 0x25e3830c, 0);
    std::uint32_t title = bias + 0x0283e6dc;
    if (G<short>(0x060aa860) == 2) title += std::uint32_t((G<short>(0x060aa87e) + 1) * 0x84);
    f_0601d938(title, 0x25e3809c, 0);
    f_0601d938(bias + 0x0283e634, 0x25e38c9a, 0x3000);
    f_0601d938(bias + 0x0283ea24, 0x25e38cac, 0x3000);
    f_0601d938(bias + 0x0283e620, 0x25e38cb6, 0x6000);
    G<short>(0x060aa8b0) = 0;
    G<short>(0x060aa8b2) = 0;
    G<short>(0x060aa8b4) = 0;
}

namespace {
constexpr std::uint32_t kBtState = 0x060a8c61;   // byte: the best-times screen's state (table at 0x06031EA8)
constexpr std::uint32_t kBtFade = 0x060a8c28;    // longword: colour offset level
constexpr std::uint32_t kBtScroll = 0x060a8c2c;  // longword: the list's scroll target
constexpr std::uint32_t kBtSteps = 0x060322fc;   // longword (in the program image): scroll steps taken

void bt_offset(std::uint32_t reg, std::int32_t v) {
    G<short>(reg) = short(v);
    G<short>(reg + 2) = short(v);
    G<short>(reg + 4) = short(v);
}

// 0x060321b2 / 0x060321d8: one scroll step of the list by `delta` (+2 down, -2 up; 0x060AA876 / 0x060AA87A), 8
// steps, then state 3.
void bt_scroll(std::int32_t delta) {
    const std::int32_t steps = G<int>(kBtSteps) + 1;
    G<int>(kBtSteps) = steps;
    const std::int32_t v = G<int>(kBtScroll) + delta;
    G<short>(0x060aa876) = short(v);
    G<short>(0x060aa87a) = short(v);
    G<int>(kBtScroll) = v;
    if (steps == 8) G<byte>(kBtState) = 3;
}

// 0x060321f2: state 4, the fade-out: by 20 a frame or at once on a press of 0x0E00, then the scene ends.
void bt_state4() {
    G<short>(0x25f80112) = 0;
    std::int32_t v = 0;
    if ((G<ushort>(0x060aa994) & 0xe00) != 0 || (v = G<int>(kBtFade) + 20) >= 0xff) {
        G<byte>(0x060aa803) = byte(G<byte>(0x060aa803) | 2);
        f_06005560();
        v = 0;
    }
    bt_offset(0x25f80114, v);
    G<int>(kBtFade) = v;
}

// 0x06032044: state 1: 20 frames, then state 2 (the count left holding 0x060A8C61, as the SH-2 code does).
void bt_state1() {
    std::uint32_t n = G<uint>(0x060a8c30) + 1;
    if (n == 20) {
        n = 0x060a8c61;
        G<byte>(kBtState) = 2;
    }
    G<uint>(0x060a8c30) = n;
}
}  // namespace

// 0x06031e40: the loop of the best-times screen (0x06031bc4), once a frame: 0x06017580, the state's code (table at
// 0x06031EA8 by 0x060A8C61), the palette cycle 0x060E4000 (0x0602ef68), the frame wait (state 0x2E), until bit 1 of
// 0x060AA803. `scroll` is r14, carried between frames: the list's scroll target. States:
// 0 (modes 0-3; others go to 4) the windows and the list (0x06031134 after a name entry's screen, else 0x060310d4),
//   a new entry also on the highlight plane (0x06031144 at 0x25E3A48E with its shared rank); the scroll target from
//   the place (mode 0, places 5-11: (place - 4) x 16, later 0x80); without the name entry's screen fade it in (7),
//   else state 1 at once.
// 1 20 frames. 2 the list scrolls in (steps of 4..1 by distance) to the target, then the CONTINUE marks (3).
// 3 Left / Right (0xC000) toggle continuing (0x060A8CA1: the next scene 0x06015408 with 0x060AA810 = 2, or back
//   to 0x06032378); in mode 0 up / down (held 0x1048 / 0x2090) scroll the list by 16 (states 6 / 5); 0x0E00 fades
//   out (4). 4 fade out, end. 5 / 6 scroll steps. 7 fade in by 20. 8 the second offset down by 22 to -88, then 2.
void f_06031e40() {
    std::int32_t scroll = 0;
    for (;;) {
        f_06017580();
        std::uint8_t state = G<byte>(kBtState);
        switch (state) {
        case 0: {
            if (G<short>(0x060aa860) > 3) {
                bt_state4();
                break;
            }
            constexpr std::uint32_t win = 0x060aa8a0, reg = 0x25f800c0;
            const short values[6][2] = {{0, 0}, {2, 72}, {4, 0x2d0}, {6, 0xc9}, {16, 0}, {18, 0x303}};
            for (const auto& v : values) {
                G<short>(win + std::uint32_t(v[0])) = v[1];
                G<short>(reg + std::uint32_t(v[0])) = v[1];
            }
            G<int>(0x060a8c30) = 0;
            if (G<char>(0x060a8c6f) == 1) f_06031134();
            else f_060310d4();
            G<short>(0x25f800f8) = 0x406;
            G<short>(0x25f800fa) = 0x606;
            G<short>(0x25f800fc) = 2;
            const std::int32_t place = G<char>(0x060a8c62);
            if (place >= 0) {
                std::uint32_t at = G<uint>(0x060a8c70) - 4;
                const std::uint32_t time = G<uint>(at);
                std::int32_t rank = place;
                do {
                    --rank;
                    at -= 8;
                } while (G<uint>(at) == time);
                f_06031144(0x060a8cf0 + std::uint32_t(place) * 8, 0x25e3a48e + std::uint32_t(place) * 0x100,
                           rank + 2);
            }
            scroll = 0;
            if (G<short>(0x060aa860) == 0 && place > 4) scroll = place > 11 ? 0x80 : (place - 4) * 16;
            G<int>(kBtScroll) = scroll;
            G<byte>(kBtState) = 1;
            if (G<char>(0x060a8c6f) != 1) {
                bt_state1();
                break;
            }
            G<byte>(kBtState) = 7;
            G<short>(0x25f80112) = 0;
            G<int>(kBtFade) = 0xff;
            bt_offset(0x25f80114, 0xff);
            bt_offset(0x25f8011a, 0);
            G<short>(0x060aa870) = -8;
            f_0600553c();
            break;
        }
        case 1: bt_state1(); break;
        case 2: {
            const std::int32_t v = G<short>(0x060aa876) - scroll;
            std::int32_t next = v + 4;
            if (next > -36) {
                next = v + 3;
                if (next > -24) {
                    next = v + 2;
                    if (next > -12) {
                        next = v + 1;
                        if (next >= 0) {
                            G<byte>(kBtState) = 3;
                            f_0601d938(G<uint>(0x060a8cc8) + 0x0283e620, 0x25e38cb6, 0x6000);
                        }
                    }
                }
            }
            G<short>(0x060aa876) = short(next + scroll);
            G<short>(0x060aa87a) = short(next + scroll);
            break;
        }
        case 3: {
            if ((G<ushort>(0x060aa994) & 0xc000) != 0) {
                const std::uint32_t bias = G<uint>(0x060a8cc8);
                if (G<char>(0x060a8ca1) == 1) {
                    G<byte>(0x060a8ca1) = 0;
                    G<uint>(0x060a001c) = 0x06032378u;
                    if (G<char>(0x060b00f5) == 12) G<uint>(0x060a001c) = 0x06015408u;
                    G<byte>(0x060aa810) = 0;
                    f_0601d938(bias + 0x0283ea24, 0x25e38cac, 0x3000);
                    f_0601d938(bias + 0x0283e620, 0x25e38cb6, 0x6000);
                } else {
                    G<byte>(0x060a8ca1) = 1;
                    G<uint>(0x060a001c) = 0x06015408u;
                    G<byte>(0x060aa810) = 2;
                    f_0601d938(bias + 0x0283ea24, 0x25e38cac, 0x6000);
                    f_0601d938(bias + 0x0283e620, 0x25e38cb6, 0x3000);
                }
            }
            const std::int32_t target = G<int>(kBtScroll);
            if (G<short>(0x060aa860) <= 0) {
                const std::uint32_t held = G<ushort>(0x060aa990);
                if ((held & 0x1048) != 0) {
                    if (target != 0) {
                        G<int>(kBtSteps) = 0;
                        G<byte>(kBtState) = 6;
                        bt_scroll(-2);
                        break;
                    }
                } else if ((held & 0x2090) != 0 && target != 0x80) {
                    G<int>(kBtSteps) = 0;
                    G<byte>(kBtState) = 5;
                    bt_scroll(2);
                    break;
                }
            }
            if ((G<ushort>(0x060aa994) & 0xe00) != 0) {
                G<int>(kBtFade) = 0;
                G<byte>(kBtState) = 4;
            }
            break;
        }
        case 4: bt_state4(); break;
        case 5: bt_scroll(2); break;
        case 6: bt_scroll(-2); break;
        case 7: {
            std::int32_t v = G<int>(kBtFade) - 20;
            if (v < 0) {
                G<byte>(kBtState) = 8;
                G<short>(0x25f80112) = 8;
                scroll = G<int>(kBtScroll);
                v = 0;
            }
            bt_offset(0x25f80114, v);
            G<int>(kBtFade) = v;
            break;
        }
        case 8: {
            std::int32_t v = G<int>(kBtFade) - 22;
            if (v == -88) G<byte>(kBtState) = 2;
            bt_offset(0x25f8011a, v);
            G<int>(kBtFade) = v;
            break;
        }
        default: sat::fatal("0x06031e40: best-times state outside its table");
        }
        f_0602ef68(0x060e4000);
        G<short>(0x060aa994) = 0;
        f_0600521c(0x2e);
        if ((G<byte>(0x060aa803) & 2) != 0) {
            G<byte>(0x060aa803) = byte(G<byte>(0x060aa803) & 0xfd);
            return;
        }
    }
}

}  // namespace stratos::game
