// stratos search: the automatic driver (app/autodrive.h) with a search over its tuning, race segment by race
// segment, from snapshots (sat/snapshot.h). Only pad inputs are chosen; the run is the game's own.
//
// In each searched race, at a race frame point every `seg` race frames (counter 0x060AA168) while the player races
// (state +245 = 6), the driver's tuning for the next `seg` frames is chosen from `cands` candidates (the base tuning
// first, then random variations around it): each runs its segment, then the base tuning for the rest of `look`
// frames, and is scored by the distance travelled along the course line then (a finish scores above any distance,
// earlier better; a retirement or a stop at unported code below anything). The best candidate's segment is then
// run again for good. The pads of the whole run are recorded to OUT.inp (port fields), like run --autodrive.
#pragma once

#include <string>
#include <vector>

#include "cd/chd_disc.h"
#include "cd/iso9660.h"

namespace stratos::app {

int search(cd::ChdDisc& disc, const cd::Iso9660& iso, const std::vector<std::string>& args, const std::string& saveram);

}  // namespace stratos::app
