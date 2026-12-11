// Game code at 0x06034000-0x06034FFF: the Options screen's key config pictures and names (0x06034280, 0x060342f4;
// approved as game code in the library range), its text writer (0x0603436c) and the save-data module (it
// drives the BIOS backup library, lib_bup.cpp).
#include "game/functions.h"
#include "game/hw.h"
#include "game/lib.h"

namespace stratos::game {

namespace {

// The BUP vector table entry at `offset` (0x06000354 holds the table's address).
std::uint32_t bup(std::uint32_t offset) { return G<uint>(G<uint>(0x06000354) + offset); }

constexpr std::uint32_t kBupFormat = 0x08, kBupStat = 0x0c, kBupRead = 0x14, kBupDelete = 0x18;
constexpr std::uint32_t kRecordsName = 0x0603d97c;  // "SEGARALLY_0"
constexpr std::uint32_t kGhostName = 0x0603d988;    // "SEGARALLY_1"

// Stat(device, size): how many saves of `size` still fit (the sixth longword of the result).
std::uint32_t saves_that_fit(std::uint32_t device, std::uint32_t size) {
    SatStack frame;
    const Ptr<uint> stat = frame.alloc<uint>(6);
    call(bup(kBupStat), device, size, stat.addr);
    return stat[5];
}

// Three tries to read `name` from `device` into `data`, accepted when `check` passes; 0 when loaded, else the
// last result (the read's, or the check's 99).
std::uint32_t read_checked(std::uint32_t device, std::uint32_t name, std::uint32_t data, undefined4 (*check)()) {
    std::uint32_t r = 0;
    for (int attempt = 0; attempt < 3; ++attempt) {
        r = call(bup(kBupRead), device, name, data) & 0xff;
        if (r == 0) {
            r = check() & 0xff;
            if (r == 0) return 0;
        }
    }
    return r;
}

// Three tries to format `device`: message `ok` and 0 when one works, else message `failed` and 1.
char format_device(std::uint32_t device, int ok, int failed) {
    for (int attempt = 0; attempt < 3; ++attempt) {
        if (call(bup(kBupFormat), device) == 0) {
            f_0602fdec(ok);
            return 0;
        }
    }
    f_0602fdec(failed);
    return 1;
}

// The Options screen's registers in the key config (code_06033.cpp): r12 the screen's state, r13 the saved options
// (+7: the pads' layouts, pad 1 in the low nibble, pad 2 in the high one), r11 the source bias at the state's +8.
constexpr std::uint32_t kOptionsState = 0x060a8cc0;  // r12
constexpr std::uint32_t kSavedOptions = 0x06042a38;  // r13
std::uint32_t options_bias() { return G<uint>(kOptionsState + 8); }

void write_save(std::uint32_t name, std::uint32_t comment, std::uint32_t size, std::uint32_t device, std::uint32_t data);

}  // namespace

// 0x06034280: the key config's layout names, for pad 1 then pad 2, from the table at 0x06033E04: per pad a heading
// (source + r11, destination; names + 0x2000) and a count of names (source, destination pairs), each put with 0x3000,
// or the pad's chosen one (its nibble of r13 +7) with 0x7000 when that pad is connected (r12 +6 for pad 1, +7 for pad
// 2; 0x3000 when not). Uses r8-r10 and r14 (the caller keeps r14).
void f_06034280() {
    std::uint32_t t = 0x06033e04;
    for (int pass = 2; pass != 0; --pass) {
        f_0601d938(G<uint>(t) + options_bias(), G<uint>(t + 4), 0x2000);
        const std::int32_t count = G<int>(t + 8);
        t += 12;
        if (count <= 0) continue;
        for (std::int32_t left = count; left != 0; --left, t += 8) {
            std::uint32_t chosen = G<byte>(kSavedOptions + 7);
            if (pass == 1) chosen >>= 4;
            std::uint32_t add = 0x3000;
            if (std::uint32_t(count - left) == (chosen & 0xf) &&
                G<byte>(kOptionsState + std::uint32_t(8 - pass)) != 0)
                add = 0x7000;
            f_0601d938(G<uint>(t) + options_bias(), G<uint>(t + 4), add);
        }
    }
}

// 0x060342f4: the key config's layout pictures: for each connected pad (r12 +6 pad 1, +7 pad 2: 1 one kind of pad,
// 2 the other), the picture of its layout (r13 +7's nibble) from the table at 0x06033E5C (0x06033E6C for kind 2),
// source + r11, at 0x25E38424 / 0x25E38520 (pad 1) or 0x25E38924 / 0x25E38A20 (pad 2), names + 0x6000.
void f_060342f4() {
    const std::uint32_t layouts = G<byte>(kSavedOptions + 7);
    const std::int8_t pad1 = G<std::int8_t>(kOptionsState + 6);
    if (pad1 != 0) {
        const bool other = pad1 == 2;
        const std::uint32_t table = other ? 0x06033e6c : 0x06033e5c;
        f_0601d938(G<uint>(table + (layouts & 0xf) * 4) + options_bias(), other ? 0x25e38520 : 0x25e38424, 0x6000);
    }
    const std::int8_t pad2 = G<std::int8_t>(kOptionsState + 7);
    if (pad2 != 0) {
        const bool other = pad2 == 2;
        const std::uint32_t table = other ? 0x06033e6c : 0x06033e5c;
        f_0601d938(G<uint>(table + ((layouts & 0xf0) >> 2)) + options_bias(), other ? 0x25e38a20 : 0x25e38924,
                   0x6000);
    }
}

// 0x0603436c: write the text at `text` (digits and capitals, zero-ended) as two-line characters to the VDP2 map at
// `dst`: each character's top cell (character - '0', capitals 7 further on, times 2, + `add` + 0x700) one longword,
// its bottom cell (+0x4A) 0x100 bytes below; a space clears both.
void f_0603436c(uint dst, uint text, uint add) {
    for (;;) {
        int c = G<std::int8_t>(text++);
        if (c == 0) return;
        uint top = 0, bottom = 0;
        if (c != 0x20) {
            if (c >= 0x41) c -= 7;
            top = uint((c - 0x30) * 2) + add + 0x700;
            bottom = top + 0x4a;
        }
        G<uint>(dst) = top;
        G<uint>(dst + 0x100) = bottom;
        dst += 4;
    }
}

// 0x06034614: the save module's backup operations for the save-check scene (0x0602F64E), by `command` (r7; `data`,
// r6, the buffer). Device 0 is the internal memory, 1 the cartridge. Commands that do not decide fall through to
// the next one, in address order 20 -> 21 -> 30 and 31 -> 40 -> 41.
//   0 / 10: Stat of the internal memory / the cartridge; result 2 (unformatted): message 1 / 5, return 1, else 0.
//   1 / 11: format it (three tries): message 3 / 6 and 0, or message 4 / 7 and 1.
//   20: read the records from the cartridge: 0 loaded, 1 no cartridge, 2 not there; damaged: message 16, delete
//       it, 3.
//   21: read the records from the internal memory: 0 loaded; not there: 1 when one fits, else message 9 and 2;
//       damaged: message 8, delete it, 3.
//   30: 0 when a records save fits on the cartridge, else 1.
//   31: as 21, but message 11 (0 when loaded, 1 when one fits), 12 (2: none fits).
//   40: as 21 without messages: 0 loaded, 1 not there, damaged: message 8, delete, 2.
//   41: read the ghost data (SEGARALLY_1, 0x0602F5E8 checks it) from the cartridge: 0 loaded; not there: 1 when
//       one fits (0xF400 bytes), else message 14 and 2; damaged: message 17, delete, 3; else the read's result.
char f_06034614(undefined4, undefined4, undefined4 data, char command) {
    const std::uint32_t r6 = data;
    std::uint32_t r = 0;
    switch (std::uint8_t(command)) {
    case 0:
    case 10: {
        const std::uint32_t device = command == 0 ? 0 : 1;
        SatStack frame;
        const Ptr<uint> stat = frame.alloc<uint>(6);
        if (call(bup(kBupStat), device, 0x13c0, stat.addr) == 2) {
            f_0602fdec(command == 0 ? 1 : 5);
            return 1;
        }
        return 0;
    }
    case 1: return format_device(0, 3, 4);
    case 11: return format_device(1, 6, 7);
    case 20:
        r = read_checked(1, kRecordsName, r6, f_0602f5bc);
        if (r == 0) return 0;
        if (r == 1) return 1;
        if (r == 5) return 2;
        if (r == 8 || r == 99) {
            f_0602fdec(16);
            call(bup(kBupDelete), 1, kRecordsName);
            return 3;
        }
        [[fallthrough]];
    case 21:
        r = read_checked(0, kRecordsName, r6, f_0602f5bc);
        if (r == 0) return 0;
        if (r == 5) {
            if (saves_that_fit(0, 0x13c0) != 0) return 1;
            f_0602fdec(9);
            return 2;
        }
        if (r == 8 || r == 99) {
            f_0602fdec(8);
            call(bup(kBupDelete), 0, kRecordsName);
            return 3;
        }
        [[fallthrough]];
    case 30: return saves_that_fit(1, 0x13c0) != 0 ? 0 : 1;
    case 31:
        r = read_checked(0, kRecordsName, r6, f_0602f5bc);
        if (r == 0) {
            f_0602fdec(11);
            return 0;
        }
        if (r == 5) {
            if (saves_that_fit(0, 0x13c0) != 0) {
                f_0602fdec(11);
                return 1;
            }
            f_0602fdec(12);
            return 2;
        }
        if (r == 8 || r == 99) {
            f_0602fdec(8);
            call(bup(kBupDelete), 0, kRecordsName);
            return 3;
        }
        [[fallthrough]];
    case 40:
        r = read_checked(0, kRecordsName, r6, f_0602f5bc);
        if (r == 0) return 0;
        if (r == 5) return 1;
        if (r == 8 || r == 99) {
            f_0602fdec(8);
            call(bup(kBupDelete), 0, kRecordsName);
            return 2;
        }
        [[fallthrough]];
    case 41:
        r = read_checked(1, kGhostName, r6, f_0602f5e8);
        if (r == 0) return 0;
        if (r == 5) {
            if (saves_that_fit(1, 0xf400) != 0) return 1;
            f_0602fdec(14);
            return 2;
        }
        if (r != 8 && r != 99) return char(r);
        f_0602fdec(17);
        call(bup(kBupDelete), 1, kGhostName);
        return 3;
    default: return command;
    }
}

// 0x06034c04: start the backup library (reset button off meanwhile) and load the records save into `data`, from
// the cartridge first, then internal memory, three tries each; a load counts when 0x0602f5bc accepts it.
// Returns 0 when loaded, 1 when there is no valid save.
undefined4 f_06034c04(undefined4 library, undefined4 work, undefined4 data) {
    SatStack frame;
    const Ptr<undefined1> config = frame.alloc<undefined1>(12);
    hw::smpc_command(0x1a);  // RESDISA
    bup_init(library, work, config.addr);
    hw::smpc_command(0x19);  // RESENAB
    for (std::uint32_t device : {1u, 0u}) {
        for (int attempt = 0; attempt < 3; ++attempt) {
            if (call(bup(kBupRead), device, kRecordsName, data) == 0 && f_0602f5bc() == 0) return 0;
        }
    }
    return 1;
}

// 0x06034d68: write the records save (SEGARALLY_0, comment "RECORDS", 0x13C0 bytes from `data`) to `device`: its
// date from the clock buffer [0x0603DA9C] (BCD year, month, day, hour, minute; BUP SetDate), then BUP Write (reset
// button off meanwhile). Returns 0 (the SMPC flag it waited on).
byte f_06034d68(undefined4 data, undefined1 device) {
    write_save(kRecordsName, 0x0603d994, 0x13c0, std::uint8_t(device), data);
    return 0;
}

// 0x06034f40: write the ghost save (SEGARALLY_1, comment "GHOSTS", 0xF400 bytes from `data`) to the cartridge, dated
// and written as 0x06034d68 does. Returns 0 (the SMPC flag it waited on).
byte f_06034f40(undefined4 data) {
    write_save(kGhostName, 0x0603d9a0, 0xf400, 1, data);
    return 0;
}

namespace {
// The body 0x06034d68 and 0x06034f40 share (each compiled out in full): the directory entry (`name`, `comment`,
// language 0), its date from the clock buffer [0x0603DA9C] (BCD year, month, day, hour, minute; BUP SetDate), the
// size, then BUP Write to `device` with the reset button off meanwhile.
void write_save(std::uint32_t name, std::uint32_t comment, std::uint32_t size, std::uint32_t device, std::uint32_t data) {
    SatStack frame;
    const Ptr<undefined1> date = frame.alloc<undefined1>(8);
    const Ptr<undefined1> dir = frame.alloc<undefined1>(64);
    const auto copy = [&](std::uint32_t at, std::uint32_t text) {
        for (std::uint32_t i = 0;; ++i) {
            const std::uint8_t c = G<byte>(text + i);
            G<byte>(dir.addr + at + i) = c;
            if (c == 0) break;
        }
    };
    copy(0, name);
    copy(12, comment);
    G<byte>(dir.addr + 23) = 0;
    const std::uint32_t clock = G<uint>(0x0603da9c);
    const auto bcd = [&](std::uint32_t at) {
        const int v = G<byte>(clock + at);
        return (v >> 4) * 10 + (v & 0xf);
    };
    const int year_hi = G<byte>(clock + 6);
    G<byte>(date.addr) = byte((year_hi >> 4) * 1000 + (year_hi & 0xf) * 100 + bcd(5) - 1980);
    G<byte>(date.addr + 1) = byte(G<byte>(clock + 4) & 0xf);
    G<byte>(date.addr + 2) = byte(bcd(3));
    G<byte>(date.addr + 3) = byte(bcd(2));
    G<byte>(date.addr + 4) = byte(bcd(1));
    G<uint>(dir.addr + 24) = call(bup(0x28), date.addr);
    G<uint>(dir.addr + 28) = size;
    hw::smpc_command(0x1a);  // RESDISA
    call(bup(0x10), device, dir.addr, data, 0);
    hw::smpc_command(0x19);  // RESENAB
}
}  // namespace

}  // namespace stratos::game
