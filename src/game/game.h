// Starting the ported game on the port's Saturn.
#pragma once

#include <string>

#include "cd/chd_disc.h"
#include "cd/iso9660.h"
#include "sat/machine.h"

namespace stratos::game {

// Boots like the BIOS (IP.BIN, 0RALLY.DAT), registers the ported code and runs the entry point until the machine's
// stop field, a fatal error, or forever. Returns false and sets error if booting fails.
bool run_game(sat::Machine& m, cd::ChdDisc& disc, const cd::Iso9660& fs, std::string& error);

// Snapshots (sat/snapshot.h). A run catches sat::RestoreRun thrown from the host hook, loads its snapshot and
// resumes at the snapshot's frame point. Frame points: the race scene's frame wait (0x06011170).
// True in the host hook of a field after which the frame wait at a frame point ends (a snapshot may be taken).
bool at_frame_point(sat::Machine& m);
// The race scene's loop after its frame wait, then the main loop after the scene (code_06011.cpp, code_060a0.cpp).
void resume_race_scene();
void main_loop_resume();

// The CD drive's table of contents from the disc: track 1's INDEX 01 is FAD 150; each track's pregap lies before
// its INDEX 01, whether or not the CHD stores it.
void fill_toc(sat::Machine::CdDrive& cd, const cd::ChdDisc& disc);

}  // namespace stratos::game
