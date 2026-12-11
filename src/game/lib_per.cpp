// Native stand-in for the SDK's SMPC peripheral library (PER) (docs/porting.md rule 7).
//
// The library issues SMPC INTBACK and parses the result in the SMPC interrupt (0x060365aa) into fixed-size records
// in the game's work buffer; PER_GetPer (0x060363b6) rotates three record buffers and two port tables, hands the
// game the completed ones and issues the next INTBACK. Here the INTBACK that GetPer issues completes at the start of
// the next GetPer (on the Saturn its interrupt comes after the caller is done with the records), from the machine's
// pad state then. Completing it at once breaks the game: its pad reader (0x06005a18) marks the entry after the
// last one it reads as consumed, which is the first entry of the other buffer, the one being filled; filled at
// once, that buffer reaches the game with pad 1 already consumed every other read and the presses are lost.
//
// The library's variables stay where they are in RAM (the game reads some of them: 0x0603DA9C is the clock
// buffer). Layouts, observed on the oracle (local/oracle/boot_a, frame 1200):
//   port table, 2 bytes per port: port status & 0xF0 (0xF0 = direct connection), peripherals on the port;
//   record, (max_size + 2) bytes each: type nibble (0x00 standard pad), data size, data bytes (pad: 2, active low);
//   status (mode 0), 0x0603DAA0: cartridge code, area code, system status (2), SMEM (4), OREG0;
//   clock (mode 2), 7 bytes: second, minute, hour, day, weekday << 4 | month, year low, year high (BCD).
// Not modelled: the SMPC's own timing (on the oracle a GetPer sometimes finds the INTBACK unfinished and the
// records say 0x0F, no data) and multitaps or other peripherals.
#include "game/functions.h"
#include "sat/snapshot.h"

namespace stratos::game {

namespace {

// Library variables (byte addresses in the data section of 0RALLY.DAT).
constexpr std::uint32_t kStatus = 0x0603daa0;       // mode-0 SMPC status copy (9 bytes)
constexpr std::uint32_t kStatusDone = 0x0603daac;   // byte
constexpr std::uint32_t kMode = 0x0603dab3;         // byte: 0 status only, 1 pads, 2 pads and clock
constexpr std::uint32_t kInterval = 0x0603dab4;     // byte: GetPer calls between INTBACKs
constexpr std::uint32_t kMaxRecords = 0x0603dab6;   // ushort
constexpr std::uint32_t kMaxSize = 0x0603dab8;      // byte: data bytes kept per record
constexpr std::uint32_t kWork = 0x0603dabc;         // first record buffer
constexpr std::uint32_t kRecordCount = 0x0603dac0;  // int: records in the buffer being filled
constexpr std::uint32_t kCallCount = 0x0603dac4;    // int
constexpr std::uint32_t kBufNext = 0x0603dac8;      // record buffers: next, filling, previous, spare
constexpr std::uint32_t kBufFill = 0x0603dacc;
constexpr std::uint32_t kBufPrev = 0x0603dad0;
constexpr std::uint32_t kBufSpare = 0x0603dad4;
constexpr std::uint32_t kClockReady = 0x0603dae4;   // byte
constexpr std::uint32_t kClockFill = 0x0603daf4;    // clock buffers: filling, completed (read by the game)
constexpr std::uint32_t kClockDone = 0x0603da9c;
constexpr std::uint32_t kPortsFill = 0x0603db04;    // port tables: filling, completed, previous
constexpr std::uint32_t kPortsDone = 0x0603db00;
constexpr std::uint32_t kPortsPrev = 0x0603db08;

std::uint8_t bcd(unsigned v) { return std::uint8_t((v / 10) << 4 | (v % 10)); }

// The SMPC real-time clock. The oracle's starts at 2010-01-01 00:00:00 (a Friday) at power-on; port field 0 is
// about oracle frame 555 (the BIOS boot), and the clock counts NTSC fields (59.94 per second).
void clock_bytes(std::uint8_t out[7]) {
    constexpr std::uint64_t kBootFields = 555;
    const std::uint64_t seconds = (sat::machine().field + kBootFields) * 1001 / 60000;
    const unsigned s = unsigned(seconds % 60), m = unsigned(seconds / 60 % 60), h = unsigned(seconds / 3600 % 24);
    const unsigned days = unsigned(seconds / 86400);  // the oracle never runs into February
    const unsigned weekday = (5 + days) % 7;
    out[0] = bcd(s);
    out[1] = bcd(m);
    out[2] = bcd(h);
    out[3] = bcd(1 + days);
    out[4] = std::uint8_t(weekday << 4 | 1);
    out[5] = 0x10;
    out[6] = 0x20;
}

// 0x06036c9c: start a new INTBACK result (the parser's state and the port table being filled).
void reset_result() {
    for (std::uint32_t a = 0x0603db28; a <= 0x0603db2d; ++a) G<byte>(a) = byte(0);
    G<byte>(kClockReady) = byte(0);
    G<int>(kRecordCount) = 0;
    G<int>(0x0603db14) = 0;
    G<int>(0x0603db18) = 0;
    G<int>(0x0603db20) = 0;
    G<byte>(0x0603dab2) = byte(0);
    const std::uint32_t ports = G<uint>(kPortsFill);
    G<byte>(ports) = byte(0xf0);
    G<byte>(ports + 1) = byte(0);
    G<byte>(ports + 2) = byte(0xf0);
    G<byte>(ports + 3) = byte(0);
}

// An INTBACK issued by GetPer and not completed yet (see the top of the file).
bool intback_pending = false;

// INTBACK with peripheral data (and the clock in mode 2), completed: what 0x060365aa leaves behind.
void intback() {
    intback_pending = false;
    sat::Machine& m = sat::machine();
    if (G<char>(kMode) == 2) {
        std::uint8_t clock[7];
        clock_bytes(clock);
        const std::uint32_t dst = G<uint>(kClockFill);
        for (std::uint32_t i = 0; i < 7; ++i) G<byte>(dst + i) = byte(clock[i]);
        G<byte>(kClockReady) = byte(1);
    }
    const std::uint32_t ports = G<uint>(kPortsFill);
    const std::uint32_t size = G<byte>(kMaxSize);
    const std::uint32_t buffer = G<uint>(kBufFill);
    for (std::uint32_t port = 0; port < 2; ++port) {
        const bool connected = m.pad_connected[port];
        G<byte>(ports + port * 2) = byte(0xf0);
        G<byte>(ports + port * 2 + 1) = byte(connected ? 1 : 0);
        const int n = G<int>(kRecordCount);
        if (!connected || n >= int(G<ushort>(kMaxRecords).get())) continue;
        // Standard pad: id 0x02 (type 0, two data bytes), buttons active low, the low three bits of the second
        // byte always set.
        const std::uint16_t data = std::uint16_t(~m.pad[port] | 0x0007);
        const std::uint32_t rec = buffer + (size + 2) * std::uint32_t(n);
        G<byte>(rec) = byte(0x00);
        G<byte>(rec + 1) = byte(2);
        if (size > 0) G<byte>(rec + 2) = byte(data >> 8);
        if (size > 1) G<byte>(rec + 3) = byte(data & 0xff);
        G<int>(kRecordCount) = n + 1;
    }
}

}  // namespace

// 0x0603621c: PER_Init(mode, max_records, max_size, work, interval). Mode 0 reads the SMPC status once; modes 1
// and 2 read the pads (2 also the clock) on every `interval`-th GetPer into three record buffers in `work`.
void f_0603621c(char mode, ushort max_records, byte max_size, int work, undefined1 interval) {
    G<byte>(0x0603daad) = byte(0);
    G<byte>(0x0603da98) = byte(0);
    G<int>(0x0603db0c) = 0;
    G<byte>(0x0603daaf) = byte(0);
    G<byte>(0x0603dab0) = byte(0);
    G<byte>(0x0603dab1) = byte(0xf0);
    for (std::uint32_t reg : {0x20100079u, 0x2010007bu, 0x2010007fu, 0x2010007du}) G<byte>(reg) = byte(0);
    G<char>(kMode) = mode;
    // The SMPC interrupt (vector 0x47) goes to the library's parser, unmasked (BIOS set-vector and change-mask).
    call(G<uint>(0x06000300), 0x47, 0x060365aa);
    if (mode == 0) {
        G<byte>(0x0603daaf) = byte(1);
        G<byte>(kStatusDone) = byte(0);
        call(G<uint>(0x06000344), 0xffffff7f, 0);
        // INTBACK, status only, completed: cartridge 0, area 4 (North America), system status, SMEM, OREG0.
        const std::uint8_t status[9] = {0x00, 0x04, 0x7e, 0x42, 0, 0, 0, 0, 0x80};
        for (std::uint32_t i = 0; i < 9; ++i) G<byte>(kStatus + i) = byte(status[i]);
        G<byte>(kStatusDone) = byte(1);
        return;
    }
    G<byte>(0x0603daaf) = byte(mode == 2 ? 1 : 0);
    G<byte>(0x0603dab0) = byte(8 | (max_size > 0xf ? 0x50 : 0));
    if (mode == 2) G<byte>(kClockReady) = byte(0);
    G<byte>(kInterval) = byte(interval);
    G<int>(kCallCount) = 0;
    G<uint>(kClockFill) = 0x0603dae5u;
    G<uint>(kClockDone) = 0x0603daecu;
    G<uint>(kPortsFill) = 0x0603daf8u;
    G<uint>(kPortsDone) = 0x0603dafcu;
    G<byte>(0x0603dafc) = byte(0xf0);
    G<byte>(0x0603dafd) = byte(0);
    G<byte>(0x0603dafe) = byte(0xf0);
    G<byte>(0x0603daff) = byte(0);
    const std::uint32_t bytes = (std::uint32_t(max_size) + 2) * max_records;
    G<int>(kBufFill) = int(std::uint32_t(work) + bytes);
    G<int>(kBufSpare) = int(std::uint32_t(work) + bytes * 2);
    G<byte>(0x0603daae) = byte(0);
    G<ushort>(kMaxRecords) = max_records;
    G<byte>(kMaxSize) = max_size;
    G<int>(kWork) = work;
    G<int>(kBufNext) = work;
    reset_result();
    call(G<uint>(0x06000344), 0xffffff7f, 0);
    intback();
}

// 0x060363b6: PER_GetPer(&records, &ports): every `interval`-th call hands over the record buffer and port table
// the last INTBACK filled and issues the next. Returns 1 in mode 0 (no pads), else 0.
undefined4 f_060363b6(Ptr<undefined4> records, Ptr<int> ports) {
    const char mode = G<char>(kMode);
    if (mode != 1 && mode != 2) {
        *records = 0u;
        return 1;
    }
    if (G<int>(kCallCount) < int(G<byte>(kInterval).get())) {
        G<int>(kCallCount) += 1;
        return 0;
    }
    G<int>(kCallCount) = 0;
    if (intback_pending) intback();
    G<byte>(0x0603daad) = byte(0);
    const std::uint32_t filled_ports = G<uint>(kPortsFill);
    const std::uint32_t filled = G<uint>(kBufFill);
    const bool clock = G<byte>(kClockReady) == 1;
    G<byte>(0x0603daae) = byte(clock ? 1 : 0);
    if (clock) {
        const std::uint32_t done = G<uint>(kClockFill);
        G<uint>(kClockFill) = G<uint>(kClockDone).get();
        G<uint>(kClockDone) = done;
    }
    G<uint>(kPortsPrev) = filled_ports;
    G<uint>(kPortsFill) = G<uint>(kPortsDone).get();
    G<uint>(kPortsDone) = filled_ports;
    G<uint>(kBufPrev) = filled;
    G<uint>(kBufFill) = G<uint>(kBufNext).get();
    G<uint>(kBufNext) = filled;
    *records = filled;
    *ports = int(filled_ports);
    reset_result();
    intback_pending = true;
    return 0;
}

// 0x06036084: leave the game. 1 jumps to the BIOS's CD-player entry, 0 first shuts down the game's hardware
// (0x060360ba); negative hangs. The port stops the run.
void f_06036084(int how) {
    if (how < 0) sat::fatal("the game halted (0x06036084 with a negative code)");
    throw sat::Machine::StopRun{};
}

void per_state_part() { sat::add_state_value("per intback", intback_pending); }

}  // namespace stratos::game
