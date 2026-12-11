// Native stand-ins for the CD block calls of the SDK's CDC library (docs/porting.md rule 7). They answer from the
// drive model in sat::Machine::cd instead of commanding a CD block.
//
// Status record (layout observed in the oracle's RAM at 0x060AAAC8 and in the library's own unpacking): status byte
// (low nibble the drive state: 1 pause, 3 play, 4 seek, 6 tray open; 0x20 = periodic response), three unused
// bytes, the repeat count, CONTROL/ADR of the current track (0x41 data, 0x01 audio), track number, index number and
// the 24-bit frame address in the low bytes of a longword.
// Play/seek positions: a longword type (1 = frame address in the next longword, 2 = track and index bytes at +4 and
// +5, 0xFF = unchanged), 8 bytes per position; a play request is start position, end position (a track as an end
// means through that track), then the play mode byte at +0x10 (low nibble: repeats, 0x0F forever).
#include "game/functions.h"
#include "sat/machine.h"

namespace stratos::game {

namespace {
constexpr std::uint8_t kPeriodic = 0x20, kPause = 0x01, kPlay = 0x03;
constexpr std::uint32_t kTrackPosition = 2, kFadPosition = 1;

void write_status(std::uint32_t a, std::uint8_t status) {
    const sat::Machine::CdDrive& cd = sat::machine().cd;
    G<byte>(a) = byte(status);
    G<byte>(a + 4) = byte(cd.repeat);
    G<byte>(a + 5) = byte(cd.track == 1 ? 0x41 : 0x01);  // track 1 is the data track, the rest CD-DA
    G<byte>(a + 6) = byte(cd.track);
    G<byte>(a + 7) = byte(cd.index);
    G<uint>(a + 8) = cd.fad & 0xffffffu;
}

// The FAD a position record at `a` names: a track's INDEX 01 (later indexes are not modelled), its end when
// `end` is set, or a frame address; `keep` for a type that leaves the position unchanged.
std::uint32_t position_fad(std::uint32_t a, bool end, std::uint32_t keep) {
    const sat::Machine::CdDrive& cd = sat::machine().cd;
    const std::uint32_t type = G<uint>(a);
    if (type == kTrackPosition) {
        const auto& t = cd.toc[G<byte>(a + 4) % cd.toc.size()];
        if (t.end == 0) return keep;  // no such track
        return end ? t.end : t.start;
    }
    if (type == kFadPosition) return G<uint>(a + 4) & 0xffffffu;
    return keep;
}

void seek_to(std::uint32_t a) {
    sat::Machine::CdDrive& cd = sat::machine().cd;
    cd.fad = position_fad(a, false, cd.fad);
    cd.track = cd.track_at(cd.fad);
    cd.index = 1;
    cd.sector_phase = 0;
}
}  // namespace

// 0x06037e9e: track number `track` on the disc: shifted by the byte at 0x060020CD when the byte at 0x060020CC is
// 1 (fields of the IP.BIN loaded at 0x06002000).
int f_06037e9e(int track) {
    return G<byte>(0x060020cc) == 1 ? int(G<byte>(0x060020cd)) + track : track;
}

// 0x06038a20: CDC current status (a command response, so no periodic flag) into `status`. Returns 0.
undefined4 f_06038a20(undefined4 status) {
    write_status(status, sat::machine().cd.state);
    return 0;
}

// 0x06038a6a: CDC periodic status into `status`. Returns 0, or -8 when the report is not a periodic one.
int f_06038a6a(Ptr<byte> status) {
    write_status(status.addr, std::uint8_t(kPeriodic | sat::machine().cd.state));
    return 0;
}

// 0x06038dd8: play from the start position at `request` to the end position at +8, repeat count at +0x10.
void f_06038dd8(int request) {
    sat::Machine::CdDrive& cd = sat::machine().cd;
    const std::uint32_t a = std::uint32_t(request);
    seek_to(a);
    cd.play_start = cd.fad;
    cd.play_end = position_fad(a + 8, true, cd.toc[cd.track].end != 0 ? cd.toc[cd.track].end : cd.fad + 1);
    cd.repeat = std::uint8_t(G<byte>(a + 0x10) & 0x0f);
    cd.state = kPlay;
}

// 0x06038e96: seek to the position at `position` and pause there (done at once). Returns 0.
undefined4 f_06038e96(undefined4 position) {
    sat::Machine::CdDrive& cd = sat::machine().cd;
    seek_to(position);
    cd.state = kPause;
    return 0;
}

}  // namespace stratos::game
