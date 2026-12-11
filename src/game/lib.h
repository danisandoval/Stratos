// Native stand-ins for the SDK library code linked into 0RALLY.DAT (docs/porting.md rule 7). They keep the
// library's calling contract (same entry addresses, same arguments and results) and do the work natively.
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "cd/iso9660.h"
#include "cd/sector_source.h"
#include "sat/machine.h"

namespace stratos::game {

// GFS (lib_gfs.cpp) reads files from the disc the game was booted from.
void gfs_attach(cd::SectorSource& disc, const cd::Iso9660& fs);

// The BIOS's backup-library init (lib_bup.cpp): installs the native BUP vector table and writes the device
// configuration (3 x {unit id, partitions}) to `config`.
void bup_init(std::uint32_t library, std::uint32_t work, std::uint32_t config);

// Loads the internal backup memory and the backup cartridge from a save-RAM image (BizHawk/Mednafen layout: 32 KB
// internal, 512 KB cartridge), in memory only. A missing file leaves an empty internal memory and no cartridge
// (true); a malformed one is an error.
bool bup_load_image(const std::string& path, std::string& error);
bool bup_load_bytes(const std::vector<std::uint8_t>& image, std::string& error);

// The saves as a save-RAM image in the layout bup_load_image reads (for `play`'s write-back; `run` never writes).
// Each memory is laid out afresh: the format blocks and the trailing state as loaded, each save's blocks allocated
// in name order from block 2, unused blocks zero. A memory that is absent is written as zeros. False when the saves
// do not fit (Stat stops the game before that).
bool bup_save_image(std::vector<std::uint8_t>& image, std::string& error);

// Called after each Write, Delete or Format the game makes (play writes the image back from it).
void bup_on_change(std::function<void()> callback);

// Number of saves on a device (tests).
std::size_t bup_save_count(std::uint32_t device);

// The odd steps' pad words (D0007 step 4, lib_bup.cpp). At tick 60 a replay or ghost keeps the game's own word for
// each 30 Hz frame (the even step's, with the presses of the odd step before it OR'd in, so a 30 Hz playback keeps
// them); the odd step's word lives here, host side, keyed by the address of the even step's word in Work RAM Low.
// The store is copied and cleared where the game copies and clears its buffers, and travels with a save the game
// writes from them (the side file beside `play`'s save). An address without an entry plays its even word on both
// steps (a recording made at 30).
struct OddPad {
    std::uint16_t odd = 0;      // the odd step's word (until it is recorded: the even word without its presses)
    std::uint16_t merged = 0;   // the presses of the odd step before, OR'd into the even word
    bool pending = false;       // recorded at the even step, the odd step's word not yet
};
void odd_pad_record(std::uint32_t at, std::uint16_t merged, std::uint16_t fallback);
void odd_pad_set_odd(std::uint32_t at, std::uint16_t word);  // only while pending
bool odd_pad_find(std::uint32_t at, OddPad& out);
void odd_pad_clear(std::uint32_t at, std::uint32_t bytes);
void odd_pad_copy(std::uint32_t from, std::uint32_t to, std::uint32_t bytes);
// play: the side file beside the save (`path`): loaded now (an entry applies only to a save whose data still matches
// its hash), written after each change the game makes. `run` never sets it, so it never writes.
void bup_side_file(const std::string& path);

// Registers the code addresses that are slave-SH-2 jobs but not functions (slave.cpp).
void register_slave_jobs(sat::Machine& m);

// Register the libraries' native state with sat/snapshot.h (game::run_game calls them).
void gfs_state_part();
void bup_state_part();
void per_state_part();

// Copies host bytes into Saturn memory (any mapped image; devices byte by byte).
void copy_to_saturn(std::uint32_t address, const std::uint8_t* data, std::uint32_t size);

}  // namespace stratos::game
