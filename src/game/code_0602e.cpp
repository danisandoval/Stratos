// Ported functions at 0x0602E000-0x0602EFFF.
#include "game/functions.h"
#include "game/records.h"

namespace stratos::game {

namespace {
constexpr std::uint32_t kRec = 0x06040040;  // the Records choices (code_0602d.cpp)
int rec(int i) { return G<std::int8_t>(kRec + std::uint32_t(i)); }
}  // namespace

// 0x0602e1f8: the Records lists by 0x060A8C16: 0 nothing; 2 pick the list for the choices (kind 0x060A8C1C and its
// offset or pointer 0x060A8C20; kinds 3 and 5 merge tables into 0x060A8CF0 first), clear the list area and draw it
// (0x0602eb34), then as 1: the lists' slide (0x0602e49c). Page 4: laps 4 by +10 (and +13, all of +13 4: kind 3),
// laps 5 by the course +11 (kind 1); page 5: by course +11, car +12, gearbox +14 and line +15, where 4 means "all".
// For the merged kinds 0x060A8C20 is what the merge leaves in r5 (written, not read).
void f_0602e1f8() {
    const int state = G<std::int8_t>(0x060a8c16);
    if (state == 0) return;
    if (state == 2) {
        int kind;
        std::uint32_t r5;
        const std::uint32_t course = std::uint32_t(rec(11) - 4) * 16;
        const std::uint32_t car = std::uint32_t(rec(12) - 5) * 4;
        const std::uint32_t gear = std::uint32_t(rec(14) - 5) * 2;
        const std::uint32_t line = std::uint32_t(rec(15) - 5);
        if (rec(8) == 4) {
            if (rec(9) != 4) {
                kind = 1;
                r5 = std::uint32_t(rec(11) - 4) * 4;
            } else if (rec(13) != 4) {
                kind = 0;
                r5 = std::uint32_t(rec(10) - 4) * 8 + std::uint32_t(rec(13) - 5) * 4;
            } else {
                kind = 3;
                r5 = f_0602e8ac(0x06041000 + std::uint32_t(rec(10) - 4) * 8);
            }
        } else if (rec(12) != 4) {
            kind = 5;
            if (rec(14) != 4 && rec(15) != 4) {
                kind = 2;
                r5 = (course + car + gear + line) * 4;
            } else if (rec(14) != 4) {  // all lines
                const std::uint32_t set = 0x06041020 + (course + car + gear) * 4;
                r5 = f_0602ea0e(set, set + 4, 0x060a8cf0);
            } else if (rec(15) != 4) {  // all gearboxes
                const std::uint32_t set = 0x06041020 + (course + car + line) * 4;
                r5 = f_0602ea0e(set, set + 8, 0x060a8cf0);
            } else {
                r5 = f_0602ea84(0x06041020 + (course + car) * 4);
            }
        } else {
            kind = 5;
            if (rec(14) != 4 && rec(15) != 4) {
                r5 = f_0602e968(0x06041020 + (course + gear + line) * 4, 0x060a8cf0);
            } else if (rec(14) != 4) {
                r5 = f_0602ea62(0x06041020 + (course + gear) * 4, 4);
            } else if (rec(15) != 4) {
                r5 = f_0602ea62(0x06041020 + (course + line) * 4, 8);
            } else {
                r5 = f_0602eaac(int(0x06041020 + course * 4));
            }
        }
        G<int>(0x060a8c1c) = kind;
        G<uint>(0x060a8c20) = r5;
        f_0601d986(0, P<undefined2>(0x25e38782), 0x00170020);
        f_0601d9a6(0, 0x25e32f60, 0x00120006);
        G<short>(0x060e4244) = 0;
        f_0602eb34(G<int>(0x060a8c1c), G<uint>(0x060a8c20));
    }
    f_0602e49c();
}

// 0x0602e49c: the lists' slide by 0x060A8C12 (X in 0x060A8C30, scroll pairs 0x0602e53c): 0 out (+40 a frame, step
// 48) until 0x120, then 1 from 0x260 with a new list (0x060A8C16 = 2); 1 in (-40, step -48) until 0, then 2; 2 park
// (X -192, the 24 scroll longwords below 0x25E7FC6C and 0x25E7FE6C cleared, 0x060A8C15 / 16 and the state 0).
void f_0602e49c() {
    constexpr std::uint32_t kX = 0x060a8c30;
    switch (G<std::int8_t>(0x060a8c12)) {
    case 0: {
        G<std::int8_t>(0x060a8c38) = 0;
        const int x = G<int>(kX) + 40;
        G<int>(kX) = x;
        f_0602e53c(48, x);
        if (x >= 0x120) {
            G<std::int8_t>(0x060a8c12) = 1;
            G<std::int8_t>(0x060a8c16) = 2;
            G<int>(kX) = 0x260;
        }
        break;
    }
    case 1: {
        const int x = G<int>(kX) - 40;
        G<int>(kX) = x;
        f_0602e53c(-48, x);
        if (x <= 0) G<std::int8_t>(0x060a8c12) = 2;
        break;
    }
    case 2:
        G<int>(kX) = -192;
        for (std::uint32_t i = 1; i <= 12; ++i) {
            G<uint>(0x25e7fc6c - 4 * i) = 0u;
            G<uint>(0x25e7fe6c - 4 * i) = 0u;
        }
        G<std::int8_t>(0x060a8c15) = 0;
        G<std::int8_t>(0x060a8c16) = 0;
        G<std::int8_t>(0x060a8c12) = 0;
        break;
    default: unported(G<uint>(0x0602e5e4 + std::uint32_t(G<std::int8_t>(0x060a8c12)) * 4));
    }
}

// 0x0602e53c: five pairs of scroll longwords below 0x25E7FC64: `x` (r6, stepping by `step` r4) clamped to 0..256 in
// the high half; the same negated below 0x25E7FE64, but only the fourth pair unless the screen state (+0 of
// 0x06040040) is 5, 11 or 12.
void f_0602e53c(int step, int x) {
    const int state = rec(0);
    const bool all = state == 5 || state == 11 || state == 12;
    std::uint32_t a = 0x25e7fc64, b = 0x25e7fe64;
    for (int n = 5; n != 0; --n, x += step) {
        int v = x > 0 ? (x >= 256 ? 256 : x) : 0;
        const std::uint32_t pair = std::uint32_t(v) << 16;
        G<uint>(a -= 4) = pair;
        G<uint>(a -= 4) = pair;
        if (!all && n != 2) v = 0;
        const std::uint32_t neg = std::uint32_t(-std::int32_t(v << 16));
        G<uint>(b -= 4) = neg;
        G<uint>(b -= 4) = neg;
    }
}

// 0x0602e5f0: reset the 0x0602e638 animation (work longword 0x060A8C30, state 0x060A8C10), set the VDP2 registers
// at 0x25F8009A (0x32) and 0x25F800A0 (0x12F3FF00), and clear the 32 longwords below 0x25E7FE80 (VDP2 VRAM), with
// interrupts masked on the SH-2.
void f_0602e5f0() {
    G<undefined4>(0x060a8c30) = 0;
    G<undefined1>(0x060a8c10) = 0;
    G<undefined2>(0x25f8009a) = 0x32;
    G<undefined4>(0x25f800a0) = 0x12f3ff00;
    for (std::uint32_t i = 1; i <= 32; ++i) G<undefined4>(0x25e7fe80 - 4 * i) = 0;
}

// 0x0602e638: run the handler for the state in 0x060A8C10 (table at 0x0602E668) on the VDP2 VRAM area 0x25E7FE08
// and the work block 0x060A8C30.
void f_0602e638() {
    const std::uint32_t handler = G<std::uint32_t>(0x0602e668 + std::uint32_t(std::int32_t(G<std::int8_t>(0x060a8c10))) * 4);
    call(handler, 0x25e7fe08, 0x060a8c30);
}

// The states of 0x0602e638 (state byte 0x060A8C10, frame count at `work`, 0x060A8C30): the table at `table`
// (0x25E7FE08 in VDP2 VRAM, 8-byte entries of two words) is swung open step by step (0x0602e70c), held for 120
// frames, then swung on further; state 7 turns the VDP2 register at 0x25F8009A off. Each state ends with the work
// count written (0 unless it is counting).
namespace {
constexpr std::uint32_t kState = 0x060a8c10;

void next_state() { G<byte>(kState) = byte(G<byte>(kState) + 1); }

// The tail at 0x0602e696: the next state once the swing reached its target, the frame count cleared.
void swing_then_next(int left, uint work) {
    if (left <= 0) next_state();
    G<uint>(work) = 0u;
}
}  // namespace

// 0x0602e688: state 0: state 1, and its first step at once.
void f_0602e688(uint table, uint work) {
    G<byte>(kState) = 1;
    f_0602e68e(table, work);
}

// 0x0602e68e: state 1: swing the first 10 entries towards 2.0 (0x0602e70c); the next state when there.
void f_0602e68e(uint table, uint work) { swing_then_next(f_0602e70c(table, 2, 10), work); }

// 0x0602e6a8: state 2: count 0x060AAAC6 up, then wait as state 5.
void f_0602e6a8(uint table, uint work) {
    G<byte>(0x060aaac6) = byte(G<byte>(0x060aaac6) + 1);
    f_0602e6b0(table, work);
}

// 0x0602e6b0: state 5: wait 120 frames (the count at `work`), then the next state.
void f_0602e6b0(uint, uint work) {
    std::uint32_t n = G<uint>(work) + 1;
    if (n == 120) {
        next_state();
        n = 0;
    }
    G<uint>(work) = n;
}

// 0x0602e6c8: state 3: swing the 8 entries from +28 towards 4.0; when there, state 4 and 0x060AA868 = 0x100.
void f_0602e6c8(uint table, uint work) {
    if (f_0602e70c(table + 28, 4, 8) <= 0) {
        G<byte>(kState) = 4;
        G<ushort>(0x060aa868) = ushort(0x100);
    }
    G<uint>(work) = 0u;
}

// 0x0602e6e8: state 4: swing the 8 entries from +28 towards 6.0; the next state when there.
void f_0602e6e8(uint table, uint work) { swing_then_next(f_0602e70c(table + 28, 6, 8), work); }

// 0x0602e6f6: state 6: swing the first 10 entries towards 4.0; the next state when there.
void f_0602e6f6(uint table, uint work) { swing_then_next(f_0602e70c(table, 4, 10), work); }

// 0x0602e702: state 7: the VDP2 register at 0x25F8009A cleared.
void f_0602e702(uint, uint) { G<ushort>(0x25f8009a) = ushort(0); }

// 0x0602e70c: one step of a swing (interrupts masked): the value is the first entry's word plus 24 (8.8), held to
// `target` (r3, shifted up 8 bits); written to both words of `count` (r1) entries from `table` (r4), alternating in
// sign (a run of 10 writes its first value twice, the second 12 bytes on). Returns 0 once the target is reached,
// else the target (r3).
int f_0602e70c(uint table, int target, int count) {
    int limit = int(std::uint32_t(target) << 8);
    int value = G<short>(table) + 24;
    if (!(limit > value)) {
        value = limit;
        limit = 0;
    }
    std::uint32_t at = table;
    for (int n = count; n != 0; --n) {
        G<short>(at) = short(value);
        G<short>(at + 4) = short(value);
        at += 8;
        if (n == 10) {
            G<short>(at) = short(value);
            G<short>(at + 4) = short(value);
            at += 12;
        }
        value = -value;
    }
    return limit;
}

// 0x0602e8ea: put the time at `time` (r4) into the best-times list `table` (r5: `count` (r6) entries of time and
// data) as a copy at 0x060A8CF0 + `slot` * 5 (`slot`, r8, is 0 or 8): before the first entry with a greater time
// it writes the time and the player's data (bits 30-31 0x060AA811, 28-29 0x060AA80A, 24-27 0x060AA809, three blank
// letters 0x1B) and stores the copy entry's data address in 0x060A8C70 + `slot`; the list's last entry drops out.
// Returns r7 = 0 when the time went in (1 when not) and r9 = the entries before it.
Sh2Rank f_0602e8ea(uint time, uint table, int count, int slot) {
    std::uint32_t out = 0x060a8cf0 + std::uint32_t(slot * 5);
    const std::int32_t t = G<int>(time);
    std::uint32_t src = table;
    std::int32_t next = G<int>(src);
    src += 4;
    Sh2Rank r{1, 0};
    do {
        if (r.r7 > 0 && t < next) {
            G<int>(out) = t;
            out += 4;
            const std::uint32_t info = std::uint32_t((G<char>(0x060aa811) * 4 + G<char>(0x060aa80a)) * 16 +
                                                     G<char>(0x060aa809)) << 24;
            G<uint>(out) = info + 0x1b1b1b;
            G<uint>(0x060a8c70 + std::uint32_t(slot)) = out;
            out += 4;
            r.r7 = 0;
        } else {
            G<int>(out) = next;
            out += 4;
            G<int>(out) = G<int>(src).get();
            out += 4;
            next = G<int>(src + 4);
            src += 8;
            r.r9 += r.r7;
        }
    } while (--count != 0);
    return r;
}

// 0x0602e754: the choice signs at set-up, as 0x06032d84 but all 16-bit (0x25E3C000 + offset) and without the
// "being changed" bank: the list for the page (0x0602E864 page 5, 0x0602E834 page 4 with laps 5, else 0x0602E7FC);
// kind 1 signs and sign 1 of kind 2 need their option bit; the chosen value in bank 0x4000, the others 0x5000.
void f_0602e754() {
    std::uint32_t p = 0x0602e7fc;
    if (rec(8) != 4)
        p = 0x0602e864;
    else if (rec(9) != 4)
        p = 0x0602e834;
    std::uint32_t groups = G<uint>(p);
    p += 4;
    for (; groups != 0; --groups) {
        const int count = G<std::int8_t>(p);
        const int choice = G<std::int8_t>(p + 1);
        const int kind = G<std::int8_t>(p + 2);
        const int mask = G<std::int8_t>(p + 3);
        p += 4;
        for (int n = count; n != 0; --n, p += 4) {
            const bool needs_bit = kind == 1 || (kind == 2 && n == 1);
            if (needs_bit && (G<byte>(0x06040062) & std::uint32_t(mask)) == 0) continue;
            const int bank = rec(choice & 15) - 4 == count - n ? 0x4000 : 0x5000;
            f_0602ef2e(short(G<short>(p) + bank), P<short>(0x25e3c000 + std::uint32_t(int(G<short>(p + 2)))), 12, 2);
        }
    }
}

// 0x0602e8ac: merge the two sorted lists of 8-byte entries (time, data) at [set] and [set + 4] (r4) into 16 entries
// at 0x060A8CF0, ties from the first; returns the second list's read pointer (r5).
uint f_0602e8ac(uint set) {
    std::uint32_t a = G<uint>(set), b = G<uint>(set + 4);
    std::uint32_t out = 0x060a8cf0;
    int ha = G<int>(a), hb = G<int>(b);
    a += 4;
    b += 4;
    for (int n = 16; n != 0; --n, out += 8) {
        if (ha > hb) {
            G<int>(out) = hb;
            G<int>(out + 4) = G<int>(b).get();
            hb = G<int>(b + 4);
            b += 8;
        } else {
            G<int>(out) = ha;
            G<int>(out + 4) = G<int>(a).get();
            ha = G<int>(a + 4);
            a += 8;
        }
    }
    return b;
}

// 0x0602e968: merge the best times of the record set `set` (r4): the lists of 8-byte entries (time, data) at [set],
// [set + 16] and, with the extra car unlocked (bit 2 of 0x06040062), [set + 32], each sorted by time; the 6 smallest
// times (5 from the lists, then 1 from their second parts at +40) go to `out` (r5), each entry's source (set, set + 16
// or set + 32) 48 bytes after its time. Ties keep the earlier list. Returns the first list's next time (left in r5).
uint f_0602e968(uint set, uint out) {
    const bool extra = (G<byte>(0x06040062) & 4) != 0;
    std::uint32_t list[3], second[3];
    std::int32_t head[3];
    for (int i = 0; i < 3; ++i) {
        list[i] = G<uint>(set + std::uint32_t(i) * 16);
        second[i] = list[i] + 40;
        head[i] = G<int>(list[i]);
        list[i] += 4;
    }
    for (int n = 6; n != 0; --n) {
        int k;
        if (head[0] > head[1])
            k = extra && head[1] > head[2] ? 2 : 1;
        else
            k = extra && head[0] > head[2] ? 2 : 0;
        G<int>(out) = head[k];
        G<uint>(out + 48) = set + std::uint32_t(k) * 16;
        G<int>(out + 4) = G<int>(list[k]).get();
        out += 8;
        head[k] = G<int>(list[k] + 4);
        list[k] += 8;
        if (n == 2) {
            for (int i = 0; i < 3; ++i) {
                head[i] = G<int>(second[i]);
                list[i] = second[i] + 4;
            }
        }
    }
    return std::uint32_t(head[0]);
}

// 0x0602ea0e: merge two best-time tables (at [pa] and [pb], r4 / r5; as written by 0x0602e968, sources 48 bytes
// after each time) into `out` (r6): the 6 smallest times, 5 from the first parts and 1 from the parts at +40, with
// their data and sources. Ties keep the first table. Returns the second table's read pointer (left in r5).
uint f_0602ea0e(uint pa, uint pb, uint out) {
    std::uint32_t p[2] = {G<uint>(pa), G<uint>(pb)};
    const std::uint32_t second[2] = {p[0] + 40, p[1] + 40};
    for (int n = 6; n != 0; --n) {
        const int k = G<int>(p[0]) > G<int>(p[1]) ? 1 : 0;
        G<int>(out) = G<int>(p[k]).get();
        G<uint>(out + 48) = G<uint>(p[k] + 48).get();
        G<int>(out + 4) = G<int>(p[k] + 4).get();
        out += 8;
        p[k] += 8;
        if (n == 2) {
            p[0] = second[0];
            p[1] = second[1];
        }
    }
    return p[1];
}

// 0x0602ea62: the best times of two record sets, [set] and [set + `step`] (r4, r5), each merged (0x0602e968) into
// 0x060A8DB0 / 0x060A8E10, then both into 0x060A8CF0 (as 0x0602eaac ends); returns what that leaves in r5.
uint f_0602ea62(uint set, uint step) {
    f_0602e968(set, 0x060a8db0);
    f_0602e968(set + step, 0x060a8e10);
    return f_0602ea0e(0x0602eb2c, 0x0602eb30, 0x060a8cf0);
}

// 0x0602ea84: the same from merged tables: [set] with [set + 8] into 0x060A8DB0, [set + 4] with [set + 12] into
// 0x060A8E10 (0x0602ea0e), then both into 0x060A8CF0.
uint f_0602ea84(uint set) {
    f_0602ea0e(set, set + 8, 0x060a8db0);
    f_0602ea0e(set + 4, set + 12, 0x060a8e10);
    return f_0602ea0e(0x0602eb2c, 0x0602eb30, 0x060a8cf0);
}

// 0x0602eaac: the ghost's best times for the course's record set `set` (r4; 0x06041020 + 64 a course): the sets at
// +0 and +8 merged (0x0602e968) into 0x060A8CF0 / 0x060A8D50 and those into 0x060A8DB0; the same from +4 and +12 into
// 0x060A8E10; then both into 0x060A8CF0 (0x0602ea0e; the table pointers at 0x0602EB24..).
uint f_0602eaac(int set) {
    const std::uint32_t s = std::uint32_t(set);
    f_0602e968(s, 0x060a8cf0);
    f_0602e968(s + 8, 0x060a8d50);
    f_0602ea0e(0x0602eb24, 0x0602eb28, 0x060a8db0);
    f_0602e968(s + 4, 0x060a8cf0);
    f_0602e968(s + 12, 0x060a8d50);
    f_0602ea0e(0x0602eb24, 0x0602eb28, 0x060a8e10);
    return f_0602ea0e(0x0602eb2c, 0x0602eb30, 0x060a8cf0);
}

namespace {
// The Records list rows (0x0602ec90 and its writers): whether the names are 32-bit (r11 > 0) and the highlight (r14
// not negative: palette bank 0x6000).
struct Row {
    int wide;
    int mark;
};

// 0x0602ee88: one initial `c` (r2, low byte; 0 leaves the cell) at `at` (r4, advanced by one cell).
void initial(const Row& row, std::uint32_t& at, std::uint32_t c) {
    c &= 0xff;
    if (row.wide > 0) {
        if (c != 0) {
            const std::uint32_t v = (c + 39) * 2 + 0x200200;
            G<uint>(at) = v;
            G<uint>(at + 0x100) = v + 148;
        }
        at += 4;
    } else {
        if (c != 0) {
            const std::uint32_t v = (c + 39) * 2 + (row.mark >= 0 ? 0x6000u : 0x2000u);
            G<ushort>(at) = ushort(v);
            G<ushort>(at + 128) = ushort(v + 148);
        }
        at += 2;
    }
}
}  // namespace

// 0x0602eb34: draw the Records list of `kind` (r4) from `offset` (r5): 0 (16 rows) the list at [0x06041000 +
// offset], 1 (8 rows) [0x06041010 + offset], 2 (5 rows and the best lap) [0x06041020 + offset]; 3, 4 and 5 the same
// from the merged table at 0x060A8CF0. Kinds 2 and 5 first write the list's headings, then the best lap row
// (0x25E33154, 32-bit names) after the five.
void f_0602eb34(int kind, uint offset) {
    std::uint32_t list = 0;
    switch (kind) {
    case 0: list = G<uint>(0x06041000 + offset); f_0602ec3c(list, 16); return;
    case 3: f_0602ec3c(0x060a8cf0, 16); return;
    case 1: list = G<uint>(0x06041010 + offset); f_0602ec3c(list, 8); return;
    case 4: f_0602ec3c(0x060a8cf0, 8); return;
    case 2: list = G<uint>(0x06041020 + offset); break;
    case 5: list = 0x060a8cf0; break;
    default: unported(G<uint>(0x0602ec78 + std::uint32_t(kind) * 4));
    }
    f_0602ef4a(0x00200202, P<int>(0x25e32f6c), 11, 1);
    f_0602ef4a(0x00200296, P<int>(0x25e3306c), 11, 1);
    f_0602ef4a(0x00600218, P<int>(0x25e33364), 16, 1);
    f_0602ef4a(0x006002ac, P<int>(0x25e33464), 16, 1);
    list = f_0602ec3c(list, 5);
    f_0602ec90(list, 0x25e33154, -1, 1, 6);
}

// 0x0602ec3c: draw `count` (r10) rows of the list at `list` (r7) from 0x25E38782 (rows 0x100 apart), ranked from 1
// (equal times share the rank), after clearing the highlighted row 0x060A8C39; returns the list's end (r7).
uint f_0602ec3c(uint list, int count) {
    G<std::int8_t>(0x060a8c39) = -1;
    std::uint32_t dst = 0x25e38782;
    int row = 1, rank = 1;
    do {
        const int time = G<int>(list);
        list = f_0602ec90(list, dst, rank, 0, row);
        ++row;
        dst += 0x100;
        if (G<int>(list) != time) rank = row;
    } while (--count != 0);
    return list;
}

// 0x0602ec90: one list row: the entry at `entry` (r7; time, then data: initials in bytes 0-2, flags in byte 3) at
// `dst` (r8) with rank `rank` (r9, none when negative), 32-bit names when `wide` (r11 > 0). On page 5 the entry that
// equals the course's ghost (0x002C0000 + 0x3D00 per course: time at +4, flags at +20..22) is highlighted and its row
// `row` (r12) kept in 0x060A8C39 (the first one only). Writes the rank, the time (0x0602caf8 with 0x0602cb62), the
// initials (0x0602ee68), the car icon and the gearbox; returns the next entry (r7 + 8).
uint f_0602ec90(uint entry, uint dst, int rank, int wide, int row) {
    int mark = -1;
    if (rec(8) == 5) {
        const std::uint32_t ghost = 0x002c0000 + std::uint32_t(std::uint16_t(rec(11) - 4)) * 0x3d00;
        const std::uint32_t flags = std::uint32_t(std::int32_t(G<std::int8_t>(entry + 4)));
        if (G<uint>(entry) == G<uint>(ghost + 4) && int((flags >> 4) & 3) == G<std::int8_t>(ghost + 20) &&
            int((flags & 64) >> 6) == G<std::int8_t>(ghost + 21) && int(flags & 1) == G<std::int8_t>(ghost + 22) &&
            G<std::int8_t>(0x060a8c39) < 0) {
            G<std::int8_t>(0x060a8c39) = std::int8_t(row);
            mark = row;
        }
    }
    std::uint32_t indent = 0, wide_time = 0;
    if (rec(8) == 4 && rec(9) == 4) {
        indent = 2;
        if (rec(10) == 5) wide_time = 2;
    }
    std::uint32_t at = dst + indent;
    if (rank >= 0) {
        if (rank >= 10) {
            at = f_0602cb62(at, 1, wide, mark);
            f_0602cb62(at, std::uint32_t(rank - 10), wide, mark);
        } else {
            f_0602cb62(at + 2, std::uint32_t(rank), wide, mark);
        }
    }
    const std::uint32_t time = G<uint>(entry);
    at = dst + indent + 14 + (wide > 0 ? 14 : 0);
    if (wide_time > 0 && (time & 0x00f00000u) == 0) at += 2;
    write_time(at, time, 0x0602cb62, wide, mark);
    const std::uint32_t data = G<uint>(entry + 4);
    f_0602ee68(dst + indent + 6 + (wide > 0 ? 6 : 0), data, wide, mark);
    const std::uint32_t top = data >> 24;
    const std::uint32_t icon = ((top & 64) >> 3) + ((top & 1) << 2);
    const std::uint32_t base = dst + indent + wide_time;
    if (wide <= 0) {
        const std::uint32_t v = 0x2086 + icon, a = base + 38;
        G<ushort>(a) = ushort(v);
        G<ushort>(a + 2) = ushort(v + 2);
        G<ushort>(a + 128) = ushort(v + 148);
        G<ushort>(a + 130) = ushort(v + 150);
    } else {
        const std::uint32_t v = 0x200286 + icon, a = base + 76;
        G<uint>(a) = v;
        G<uint>(a + 4) = v + 2;
        G<uint>(a + 256) = v + 148;
        G<uint>(a + 260) = v + 150;
    }
    const std::uint32_t gear = (top >> 4) & 3;
    std::uint32_t name = wide > 0 ? 0x0030032cu : 0x312cu;
    if (gear != 1) name += 12;
    if (gear != 1 && gear != 0) name += 12;
    if (wide <= 0)
        f_0602ef2e(short(name), P<short>(base + 30), 3, 2);
    else
        f_0602ef4a(int(name), P<int>(base + 60), 3, 2);
    return entry + 8;
}

// 0x0602ee68: the three initials of `data` (r5: bits 16-23, 8-15, 0-7) at `at` (r4) for the row (0x0602ee88).
uint f_0602ee68(uint at, uint data, int wide, int mark) {
    const Row r{wide, mark};
    initial(r, at, data >> 16);
    initial(r, at, data >> 8);
    initial(r, at, data);
    return at;
}

// 0x0602ef2e: fill a block of 16-bit pattern names: `rows` (r7) rows of `cols` (r6) names at `dst` (r5; rows 0x80
// bytes apart), numbered from `name` (r4) in steps of 2.
void f_0602ef2e(short name, Ptr<short> dst, int cols, int rows) {
    std::uint32_t row = dst.addr;
    std::uint16_t v = std::uint16_t(name);
    do {
        std::uint32_t p = row;
        for (int n = cols; n != 0; --n, p += 2, v = std::uint16_t(v + 2)) G<ushort>(p) = v;
        row += 0x80;
    } while (--rows != 0);
}

// 0x0602ef4a: fill a block of 32-bit pattern names: `param_4` rows of `param_3` names at `param_2` (rows 0x100
// bytes apart), numbered from `param_1` in steps of 2.
undefined4 f_0602ef4a(int param_1, Ptr<int> param_2, int param_3, int param_4) {
    std::uint32_t name = std::uint32_t(param_1);
    std::uint32_t row = param_2.addr;
    do {
        std::uint32_t p = row;
        for (int n = param_3; n != 0; --n, p += 4, name += 2) G<std::uint32_t>(p) = name;
        row += 0x100;
    } while (--param_4 != 0);
    return 0x100;
}

// 0x0602ef68: one step of the palette cycle `c` (r14; 0x060E4000, 0x060E5980): three colour sets (+4, +8, +24)
// blended in turn, phase +28 (0: +4 to +8, 1: +8 to +24, 2: +24 to +4), into +12 (+16 colours), by the weights at
// 0x0602EFBC (16-bit, ended by 0) indexed by +20; at the end of the list the next phase starts.
void f_0602ef68(uint c) {
    for (;;) {
        const int phase = G<int>(c + 28);
        uint from = G<uint>(c + 4), to = G<uint>(c + 8);
        if (phase == 1) from = G<uint>(c + 8), to = G<uint>(c + 24);
        else if (phase == 2) from = G<uint>(c + 24), to = G<uint>(c + 4);
        const int index = G<int>(c + 20);
        const int weight = G<ushort>(0x0602efbc + std::uint32_t(index) * 2);
        if (weight > 0) {
            G<int>(c + 20) = index + 1;
            f_0601db80(from, to, G<uint>(c + 12), G<int>(c + 16), weight);
            return;
        }
        G<int>(c + 20) = 0;
        G<int>(c + 28) = phase + 1 == 3 ? 0 : phase + 1;
    }
}

}  // namespace stratos::game
