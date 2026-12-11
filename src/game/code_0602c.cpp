// Ported functions at 0x0602C000-0x0602CFFF: writing numbers (times, ranks) as VDP2 pattern names.
#include "game/functions.h"
#include "game/records.h"

namespace stratos::game {

namespace {
// The digit writers 0x0602caf8 calls with the digit in r2 and the destination in r4. Each writes one character
// (two cells, one above the other) and leaves r4 on the next character; they are passed by address. 0x0602cb62 also
// reads its caller's r11 (`wide`) and r14 (`mark`).
void write_digit(std::uint32_t writer, std::uint32_t& dst, std::uint32_t digit, int wide = 0, int mark = -1) {
    switch (writer) {
    case 0x0602cb62: dst = f_0602cb62(dst, digit, wide, mark); break;
    case 0x0602cb48: {  // 16-bit names, palette bank 0x2000, glyphs from 0xBC
        const std::uint32_t v = ((digit << 1) + 94) * 2 + 0x2000;
        G<std::uint16_t>(dst) = std::uint16_t(v);
        G<std::uint16_t>(dst + 128) = std::uint16_t(v + 2);
        dst += 2;
        break;
    }
    case 0x0602cba4: {  // 16-bit names from 0x1EA
        const std::uint32_t v = (digit << 1) + 0x1ea;
        G<std::uint16_t>(dst) = std::uint16_t(v);
        G<std::uint16_t>(dst + 128) = std::uint16_t(v + 24);
        dst += 2;
        break;
    }
    case 0x0602cbba: {  // 32-bit names from 0x300A14
        const std::uint32_t v = (digit << 1) + 0x300a14;
        G<std::uint32_t>(dst) = v;
        G<std::uint32_t>(dst + 0x100) = v + 24;
        dst += 4;
        break;
    }
    case 0x0602cc44:    // 16-bit names, palette bank 0x3000
    case 0x0602cc5c: {  // the same in palette bank 0x4000 (a highlighted time)
        const std::uint32_t v = ((digit + 2) << 1) + (writer == 0x0602cc5c ? 0x4000u : 0x3000u);
        G<std::uint16_t>(dst) = std::uint16_t(v);
        G<std::uint16_t>(dst + 128) = std::uint16_t(v + 26);
        dst += 2;
        break;
    }
    default:  // the others are not reached yet
        sat::fatal("0x0602caf8: digit writer not ported");
    }
}
}  // namespace

namespace {
// The pair 0x0602c9e8 leaves in r0 and r1.
struct TimeTables {
    std::uint32_t r0, r1;
};
TimeTables time_tables(int which) {
    const std::uint64_t v = f_0602c9e8(which);
    return {std::uint32_t(v), std::uint32_t(v >> 32)};
}
}  // namespace

// 0x0602c6c0: the race settings from the saved options (0x06042A38..) for the mode 0x060AA860: unless 0x060A8C17 is
// 1, the course data pointer 0x060AAA5C = 0x002CF800, the two difficulty bytes 0x060AA80F / 0x060AA814 (nibbles of
// 0x06042A3F through the table at 0x0602C7AC, +4 with bits 2 / 3 of 0x060AA803), the car's grip 0x060AA817 /
// 0x060AA81C (unless 0x060AA811 is 1), 0x0604000C, 0x060AA828 (by the course from 0x06042A42 through 0x0602C7A4).
// By mode: Championship (0) and 2 the lap and car bytes and the time tables to 0x060B0524..; 4 and 6 the ghost
// (records at 0x002C0000 + 0x3D00 per course). Then the target times, cumulated, to 0x060AA538 (0x0602c9c0).
void f_0602c6c0() {
    const short mode0 = G<short>(0x060aa860);
    if (mode0 == 0) G<undefined2>(0x060aa87e) = 0;
    constexpr std::uint32_t kSaved = 0x06042a38, kOut = 0x060b0500;
    if (G<char>(0x060a8c17) != 1) {
        G<uint>(0x060aaa5c) = 0x002cf800u;
        const std::uint32_t level = G<byte>(kSaved + 7);
        G<byte>(0x060aa80f) = G<byte>(0x0602c7ac + (level & 0xf) + ((G<byte>(0x060aa803) & 4) != 0 ? 4u : 0u)).get();
        G<byte>(0x060aa814) = G<byte>(0x0602c7ac + ((level & 0xf0) >> 4) + ((G<byte>(0x060aa803) & 8) != 0 ? 4u : 0u)).get();
        if (G<char>(0x060aa811) != 1) {
            const byte grip = byte(G<byte>(kSaved) + (G<byte>(0x060aa80a) >> 1));
            G<byte>(0x060aa817) = grip;
            G<byte>(0x060aa81c) = grip;
        }
        G<byte>(0x0604000c) = byte(G<byte>(kSaved + 9) << 5);
        const std::int32_t pick = G<std::int8_t>(kSaved + 10 + std::uint32_t(G<short>(0x060aa87e)));
        G<byte>(0x060aa828) = G<byte>(0x0602c7a4 + std::uint32_t(pick)).get();
        const short mode = G<short>(0x060aa860);
        if (mode == 0 || mode == 2) {
            if (mode == 0) {
                G<byte>(0x060aa828) = byte(0);
                G<undefined2>(0x060aa87e) = 0;
            }
            G<byte>(0x060aa815) = byte(0);
            G<byte>(0x060aa80e) = byte(G<char>(kSaved + 3) == 0 ? 1 : 0);
            G<byte>(0x060aa808) = G<byte>(kSaved + 1).get();
            G<byte>(0x060aa80c) = byte(G<byte>(kSaved + 2) * 2 + 1);
            const std::uint32_t t = time_tables(0x0602c7ac).r0;
            G<uint>(kOut + 36) = G<uint>(t).get();
            G<uint>(kOut + 40) = G<uint>(t + 8).get();
            G<uint>(kOut + 44) = G<uint>(t + 16).get();
        } else if (mode == 6) {
            G<byte>(0x060aa815) = byte(0);
            G<byte>(0x060aa80e) = byte(0);
            G<uint>(kOut + 48) = G<uint>(time_tables(0).r0 + 40).get();
            if (G<char>(kSaved + 5) == 0) G<byte>(0x060aa80e) = byte(2);
        } else if (mode == 4) {
            G<byte>(0x060aa815) = byte(0);
            G<byte>(0x060aa80e) = byte(G<char>(kSaved + 5) == 0 ? 1 : 0);
            const std::uint32_t t = time_tables(0).r0;
            G<uint>(kOut + 36) = G<uint>(t).get();
            G<uint>(kOut + 40) = G<uint>(t + 8).get();
            G<uint>(kOut + 44) = G<uint>(t + 16).get();
            G<uint>(kOut + 48) = G<uint>(t + 40).get();
            const std::uint32_t ghost_time = G<uint>(time_tables(1).r0);
            G<uint>(kOut + 112) = ghost_time;
            G<uint>(0x060aa184) = ghost_time;
            G<uint>(0x060aa188) = ghost_time;
            G<uint>(0x060aa18c) = ghost_time;
            const std::uint32_t record = 0x002c0000u + std::uint32_t(G<ushort>(0x060aa87e)) * 0x3d00u;
            G<uint>(0x060aaa60) = record + 104;
            if (G<uint>(record) != 0) {
                if (G<char>(kSaved + 4) == 0) G<byte>(0x060aa815) = byte(4);
                f_0601d694(P<undefined4>(record + 32), P<undefined4>(0x060aa538), 18);
                for (std::uint32_t i = 0; i < 5; ++i) G<byte>(0x060aa81c + i) = G<byte>(record + 24 + i).get();
                G<byte>(0x060aa813) = G<byte>(record + 20).get();
                G<byte>(0x060aa816) = G<byte>(record + 21).get();
                G<byte>(0x060aa812) = G<byte>(record + 22).get();
            }
            if (G<char>(0x060aa810) == 2) {
                G<byte>(0x060aa80e) = byte(0);
                G<byte>(0x060aa815) = byte(0);
                G<uint>(0x060aaa60) = 0x002cf800u;
            }
        } else {
            return;
        }
    }
    // 0x0602c902: one cumulated table, picked by the mode (each 0x0602c9c0 call returns from here).
    const std::uint32_t src = time_tables(0).r1 + 4;
    std::uint32_t dst = 0x060aa538;
    switch (G<short>(0x060aa860)) {
    case 0:
        f_0602c9c0(P<ushort>(src), P<int>(dst), G<char>(0x060aa80c) != 3 ? 16 : 48);
        return;
    case 2:
        f_0602c9c0(P<ushort>(src), P<int>(dst), G<short>(0x060aa87e) == 0 ? 15 : 12);
        return;
    case 4:
        if (G<char>(0x060aa815) == 4) return;
        f_0602c9c0(P<ushort>(src), P<int>(dst), 18);
        return;
    default:
        f_0602c9c0(P<ushort>(src), P<int>(dst + 0x120), 6);
        return;
    }
}

// 0x0602c9c0: cumulate `count` 16-bit times from `src` into longwords at `dst`, a BCD carry (+0x60000) once the sum
// reaches 0xA0000, then a 0 longword. On the SH-2 it leaves through 0x0602c6c0's return.
void f_0602c9c0(Ptr<ushort> src, Ptr<int> dst, int count) {
    std::uint32_t sum = 0, carry_at = 0xa0000;
    std::uint32_t s = src.addr, d = dst.addr;
    do {
        sum += G<ushort>(s);
        s += 2;
        if (std::int32_t(sum) >= std::int32_t(carry_at)) {
            sum += 0x60000;
            carry_at = 0x06000000;
        }
        G<uint>(d) = sum;
        d += 4;
    } while (--count != 0);
    G<uint>(d) = 0u;
}

// 0x0602c9e8: the time tables of the race (r0, low half) and their target times (r1, high half): Championship by the
// laps (0x060AA80C) and 0x060AA811 from 0x06041000; mode 2 by the course from 0x06041010; else by course, car
// (0x060AA80A, 0x060AA811, 0x060AA809) from 0x06041020, or with `which` (r4) 1 the ghost's (0x0602eaac); the
// targets at +0x110 from the entry (+40 in mode 6).
std::uint64_t f_0602c9e8(int which) {
    const short mode = G<short>(0x060aa860);
    std::uint32_t entry = 0, r1 = 0, r0 = 0;
    if (mode == 0) {
        const std::uint32_t i = std::uint32_t(G<byte>(0x060aa80c) - 1 + (G<byte>(0x060aa811) >> 1));
        entry = 0x06041000 + i * 4;
        r1 = G<uint>(entry + 0x110);
        r0 = G<uint>(entry);
    } else if (mode == 2) {
        entry = 0x06041010 + std::uint32_t(G<short>(0x060aa87e)) * 4;
        r1 = G<uint>(entry + 0x110);
        r0 = G<uint>(entry);
    } else if (which != 1) {
        const std::uint32_t i = std::uint32_t(G<short>(0x060aa87e)) * 16 + G<byte>(0x060aa80a) * 4u +
                                G<byte>(0x060aa811) * 2u + G<byte>(0x060aa809);
        entry = 0x06041020 + i * 4;
        r1 = G<uint>(entry + 0x110);
        if (mode == 6) r1 += 40;
        r0 = G<uint>(entry);
    } else {
        f_0602eaac(int(0x06041020 + std::uint32_t(G<short>(0x060aa87e)) * 64));
        r1 = G<uint>(G<uint>(0x060a8d20) + 0x110);
        if (mode == 6) r1 += 40;
        r0 = 0x060a8cf0;
    }
    return std::uint64_t(r0) | (std::uint64_t(r1) << 32);
}

// 0x0602caf8: write the BCD time `param_2` (minutes in bits 16-23, seconds in 8-15, hundredths in 0-7) at
// `param_1` with the digit writer `param_3`: the tens of minutes only when not zero, separators 10 and 11.
undefined4 f_0602caf8(undefined4 param_1, uint param_2, Ptr<code> param_3) {
    write_time(param_1, param_2, param_3.addr, 0, -1);
    return 0;
}

// 0x0602cbd8: write rank `rank` (r2; 3 cells by 2, 16-bit names from 0x220E, 12 per rank) at `dst` (r4).
void f_0602cbd8(Ptr<short> dst, int rank) {
    const std::uint32_t d = dst.addr;
    const std::uint32_t v = std::uint32_t(rank) * 12 + 0x220e;
    for (std::uint32_t i = 0; i < 3; ++i) {
        G<std::uint16_t>(d + i * 2) = std::uint16_t(v + i * 2);
        G<std::uint16_t>(d + 128 + i * 2) = std::uint16_t(v + 6 + i * 2);
    }
}

// 0x0602caf8's body; `wide` and `mark` are the r11 / r14 the digit writer 0x0602cb62 reads.
void write_time(uint dst, uint time, uint writer, int wide, int mark) {
    const std::uint32_t minutes = (time >> 16) & 0xff, seconds = (time >> 8) & 0xff, cents = time & 0xff;
    if ((minutes >> 4) != 0) write_digit(writer, dst, minutes >> 4, wide, mark);
    write_digit(writer, dst, minutes & 15, wide, mark);
    write_digit(writer, dst, 10, wide, mark);
    write_digit(writer, dst, seconds >> 4, wide, mark);
    write_digit(writer, dst, seconds & 15, wide, mark);
    write_digit(writer, dst, 11, wide, mark);
    write_digit(writer, dst, cents >> 4, wide, mark);
    write_digit(writer, dst, cents & 15, wide, mark);
}

// 0x0602cb62: digit writer for the Records lists: `digit` (r2) at `dst` (r4, advanced): with `wide` (r11 > 0)
// 32-bit names from 0x200238, else 16-bit names in palette bank 0x2000 (0x6000 when `mark`, r14, is not negative);
// the lower cell 148 names on. Returns the next character's destination.
uint f_0602cb62(uint dst, uint digit, int wide, int mark) {
    if (wide > 0) {
        const std::uint32_t v = digit * 2 + 0x200238;
        G<std::uint32_t>(dst) = v;
        G<std::uint32_t>(dst + 0x100) = v + 148;
        return dst + 4;
    }
    const std::uint32_t v = digit * 2 + (mark >= 0 ? 0x6038u : 0x2038u);
    G<std::uint16_t>(dst) = std::uint16_t(v);
    G<std::uint16_t>(dst + 128) = std::uint16_t(v + 148);
    return dst + 2;
}

// 0x0602cc0a: write rank `rank` (3 cells by 2, 32-bit names from 0x200AB8, 12 per rank) at `param_1`.
void f_0602cc0a(Ptr<undefined4> param_1, int rank) {
    const std::uint32_t dst = param_1.addr;
    const std::uint32_t v = std::uint32_t(rank) * 12 + 0x200ab8;
    G<std::uint32_t>(dst + 0) = v;
    G<std::uint32_t>(dst + 4) = v + 2;
    G<std::uint32_t>(dst + 8) = v + 4;
    G<std::uint32_t>(dst + 0x100) = v + 6;
    G<std::uint32_t>(dst + 0x104) = v + 8;
    G<std::uint32_t>(dst + 0x108) = v + 10;
}

namespace {
constexpr std::uint32_t kRecordTasks[3] = {0x060e4100, 0x060e4180, 0x060e4200};

// 0x0602d06c (inside 0x0602ced8): watch the ghost of the course chosen on page 5 (+11 of 0x06040040), if one is saved
// (0x002C0000 + 0x3D00 per course, +0 not zero): the course data 0x060AAA5C, course 0x060AA87E, car, gearbox and
// settings bytes from its +20..+28, mode 4, the target times (+4..+16 to 0x060B058C), the time tables (0x0602c9e8 0
// and 1 to 0x060B0524..), scene 0x06015408 and state 2. Returns false when there is no ghost.
bool watch_ghost() {
    const std::uint32_t course = std::uint32_t(std::uint16_t(G<std::int8_t>(0x0604004b) - 4));
    const std::uint32_t ghost = 0x002c0000 + course * 0x3d00;
    if (G<uint>(ghost) == 0) return false;
    G<uint>(0x060aaa5c) = ghost + 104;
    G<short>(0x060aa87e) = short(course);
    G<byte>(0x060aa80a) = G<byte>(ghost + 20).get();
    G<byte>(0x060aa811) = G<byte>(ghost + 21).get();
    G<byte>(0x060aa809) = G<byte>(ghost + 22).get();
    G<short>(0x060aa860) = 4;
    for (std::uint32_t i = 0; i < 5; ++i) G<byte>(0x060aa817 + i) = G<byte>(ghost + 24 + i).get();
    for (std::uint32_t i = 0; i < 4; ++i) G<uint>(0x060b058c + 4 * i) = G<uint>(ghost + 4 + 4 * i).get();
    const std::uint32_t t0 = std::uint32_t(f_0602c9e8(0));
    G<uint>(0x060b0524) = G<uint>(t0).get();
    G<uint>(0x060b0528) = G<uint>(t0 + 8).get();
    G<uint>(0x060b052c) = G<uint>(t0 + 16).get();
    G<uint>(0x060b0530) = G<uint>(t0 + 40).get();
    const std::uint32_t t1 = std::uint32_t(f_0602c9e8(1));
    G<uint>(0x060b0570) = G<uint>(t1).get();
    G<byte>(0x060aa80e) = byte(0);
    G<byte>(0x060aa810) = byte(2);
    G<byte>(0x060aa815) = byte(0);
    G<byte>(0x060a8c17) = byte(1);
    G<uint>(0x060a001c) = 0x06015408u;
    G<byte>(0x060a8c10) = byte(2);
    return true;
}
}  // namespace

// 0x0602cc74: the Records screen (main menu entry 4; scene, the next one is the menus 0x06022894). Set-up: display
// wait (0x06005310), 0x060183d4, the state longword 0x060A8C10 cleared, the palette cycle block 0x060E4000 (0x060B8860,
// 0x060B88C0, 0x060B8E00, 128 colours, 0x060B8A60), back from a ghost run 0x0602ce30, the list area cleared, the VDP2
// registers from 0x0602D28C, the window words (0x060AA8A0.. and 0x25F800C0..), the three tasks (sign, laps, list:
// 0x0602f02c, 0x0602f194, 0x0602f2b4), the choices' state cleared, the lists to slide in (0x060A8C12 1, 0x060A8C16
// 2, X 0x220), a frame, the choice signs (0x06032d84), 0x060A8C38 / 0x060AA994 cleared, the pad repeat (0x0602d504),
// a frame; then the loop (0x0602ced8).
void f_0602cc74() {
    G<uint>(0x060a001c) = 0x06022894u;
    f_06005310();
    f_060183d4();
    G<uint>(0x060a8c10) = 0u;
    constexpr std::uint32_t c = 0x060e4000;
    G<uint>(c + 4) = 0x060b8860u;
    G<uint>(c + 8) = 0x060b88c0u;
    G<uint>(c + 12) = 0x060b8e00u;
    G<uint>(c + 16) = 0x80u;
    G<uint>(c + 20) = 0u;
    G<uint>(c + 24) = 0x060b8a60u;
    G<uint>(c + 28) = 0u;
    if (G<std::int8_t>(0x060a8c17) == 1) f_0602ce30();
    f_0601d986(0, P<undefined2>(0x25e38000), 0x002c001c);
    f_0602d370(0x0602d28c);
    for (std::uint32_t base : {0x060aa8a0u, 0x25f800c0u}) {
        G<ushort>(base + 0) = ushort(0);
        G<ushort>(base + 4) = ushort(0x180);
        G<ushort>(base + 2) = ushort(0x78);
        G<ushort>(base + 6) = ushort(199);
        G<ushort>(base + 16) = ushort(0x300);
        G<ushort>(base + 18) = ushort(0);
    }
    G<ushort>(0x060aa868) = ushort(0x300);
    G<uint>(0x060a8c30) = 0xffffff40u;
    f_0601bb5c(0x0602f02c, kRecordTasks[0], 1);
    f_0601bb5c(0x0602f194, kRecordTasks[1], 1);
    f_0601bb5c(0x0602f2b4, kRecordTasks[2], 1);
    G<uint>(0x06040040) = 0u;
    G<uint>(0x06040044) = 0u;
    G<uint>(0x060a8c2c) = 0u;
    G<std::int8_t>(0x060a8c14) = 1;
    G<std::int8_t>(0x060a8c16) = 2;
    G<std::int8_t>(0x060a8c12) = 1;
    G<uint>(0x060a8c30) = 0x220u;
    f_060051fc();
    f_06032d84();
    f_0601d986(0, P<undefined2>(0x25e3c29c), 0x002a0008);
    G<std::int8_t>(0x060a8c38) = 0;
    G<ushort>(0x060aa994) = ushort(0);
    f_0602d504();
    f_060051fc();
    f_0602ced8();
}

// 0x0602ce30: back in Records from a ghost run (0x060A8C17 = 1): sound on (0x060AA80D = 1) and the menu's sound set
// (0x060173ac(3, 0x47)), 0x0601add8, 0x06004600, 0x06015e40; the VDP2 word 0x25F80038 = 0 and the eight words at
// 0x0602CEC8 to 0x25F80050; 0x0602d388; the screen again (0x06023a08); colour calculation 0x25F80110 = 0x7F / 0; the
// colour offsets 0x25F80114..18 and 0x060A8C28 = 0xFF (black); 0x25F800F8.. = 0x406, 0x604, 2; a frame
// (0x060051fc); the choice signs (0x06032d84), 0x0600553c; 0x060A8C17 = 0 and the state 0x060A8C10 = 1 (fade in).
void f_0602ce30() {
    G<undefined1>(0x060aa80d) = 1;
    f_060173ac(3, 0x47);
    f_0601add8();
    f_06004600();
    f_06015e40();
    G<undefined2>(0x25f80038) = 0;
    for (std::uint32_t i = 0; i < 16; i += 2) G<undefined2>(0x25f80050 + i) = G<undefined2>(0x0602cec8 + i);
    f_0602d388();
    f_06023a08();
    G<undefined2>(0x25f80110) = 0x7f;
    G<undefined2>(0x25f80112) = 0;
    G<uint>(0x060a8c28) = 0xffu;
    for (std::uint32_t r : {0x25f80114u, 0x25f80116u, 0x25f80118u}) G<undefined2>(r) = 0xff;
    G<undefined2>(0x25f800f8) = 0x406;
    G<undefined2>(0x25f800fa) = 0x604;
    G<undefined2>(0x25f800fc) = 2;
    f_060051fc();  // with interrupts enabled (SR = 0) on the SH-2
    f_06032d84();
    f_0600553c();
    G<undefined1>(0x060a8c17) = 0;
    G<undefined1>(0x060a8c10) = 1;
}

// 0x0602ced8: the Records loop. Each frame: 0x06017580, the pad with repeat (0x0602d524; 0x060AA994 cleared),
// 0x06018634, then by the state 0x060A8C10: 0 the choices (0x0602d5a0); a redraw request (0x060A8C14) redraws the
// signs (0x06032d84); C and its kept value follow +1 when +2 is idle; with nothing being changed, a list entry
// highlighted (0x060A8C39) and A or C (0x600): the decide sound, and on page 5 with that course's ghost saved, the
// ghost run (race settings from the ghost record, scene 0x06015408, state 2); B (0x100): the cancel sound and
// state 2; then the three tasks, the lists (0x0602e1f8) and the highlight blink (0x25E7FE4C/50: 0xFEE00000 for 32
// frames, else 0 when a row is highlighted). 1 fades the colour offsets in (0x060A8C28 down by 10). 2 the tasks, and
// fades out (+20 to 0xFF, or at once with Start, A or C), then ends the scene (bit 1 of 0x060AA803, 0x06005560). Then
// the VDP1 list, 0x0601b284, the palette cycle and the frame wait (state 0x2E); bit 1 of 0x060AA803 ends it.
void f_0602ced8() {
    constexpr std::uint32_t kState = 0x060a8c10;
    constexpr std::uint32_t kFlags = 0x060a8c14;  // r13 after 0x0602d5a0
    constexpr std::uint32_t kFade = 0x060a8c28;
    const auto run_tasks = [] {
        for (std::uint32_t t : kRecordTasks) f_0601bb02(t, 1);
    };
    const auto set_offsets = [](int v) {
        G<ushort>(0x25f80114) = ushort(v);
        G<ushort>(0x25f80116) = ushort(v);
        G<ushort>(0x25f80118) = ushort(v);
    };
    for (;;) {
        f_06017580();
        const int pad = f_0602d524(0);
        G<ushort>(0x060aa994) = ushort(0);
        f_06018634();
        switch (G<std::int8_t>(kState)) {
        case 0: {
            f_0602d5a0(pad);
            if (G<std::int8_t>(kFlags) > 0) {
                G<std::int8_t>(kFlags) = 0;
                f_06032d84();
            }
            if (G<std::int8_t>(kFlags + 2) <= 0 && G<std::int8_t>(kFlags + 1) > 0)
                G<std::int8_t>(kFlags + 2) = G<std::int8_t>(kFlags + 1).get();
            bool ghost = false;
            if (G<std::int8_t>(kFlags + 2) <= 0 && G<std::int8_t>(0x060a8c39) >= 0 &&
                (std::uint32_t(pad) & 0x600) != 0) {
                f_06016fbc(0x4e);
                ghost = G<std::int8_t>(0x06040048) == 5 && watch_ghost();
            }
            if (ghost) break;
            if ((std::uint32_t(pad) & 0x100) != 0) {
                f_06016fbc(0x4d);
                G<std::int8_t>(kState) = 2;
            }
            run_tasks();
            f_0602e1f8();
            int blink = G<std::int8_t>(0x060a8c38) + 1;
            std::uint32_t v = 0xfee00000u;
            if ((std::uint32_t(blink) >> 5) != 0) {
                if ((std::uint32_t(blink) >> 5) != 1) blink = 0;
                if (G<std::int8_t>(0x060a8c39) >= 0) v = 0;
            }
            G<uint>(0x25e7fe50) = v;
            G<uint>(0x25e7fe4c) = v;
            G<std::int8_t>(0x060a8c38) = std::int8_t(blink);
            break;
        }
        case 1: {
            int v = G<int>(kFade) - 10;
            if (v < 0) {
                G<std::int8_t>(kState) = 0;
                v = 0;
            }
            set_offsets(v);
            G<int>(kFade) = v;
            break;
        }
        case 2: {
            run_tasks();
            int v = G<int>(kFade) + 20;
            if ((std::uint32_t(pad) & 0xe00) != 0 || v >= 0xff) {
                G<byte>(0x060aa803) = byte(G<byte>(0x060aa803) | 2);
                f_06005560();
                G<uint>(0x060aa8a0) = 0u;
                G<uint>(0x060aa8a4) = 0u;
                G<uint>(0x060aa8b0) = 0u;
                v = 0;
            }
            set_offsets(v);
            G<int>(kFade) = v;
            break;
        }
        default: unported(G<uint>(0x0602cfb0 + std::uint32_t(G<std::int8_t>(kState)) * 4));
        }
        f_06017bac();
        f_0601b284();
        f_0602ef68(0x060e4000);
        f_0600521c(0x2e);
        if ((G<byte>(0x060aa803) & 2) != 0) {
            G<byte>(0x060aa803) = byte(G<byte>(0x060aa803) & 0xfd);
            return;
        }
    }
}

}  // namespace stratos::game
