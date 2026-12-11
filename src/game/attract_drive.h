// The attract demo at tick 60 (D0007 decision 5, the owner's choice of 2026-12-06: closed loop). At 30 the attract
// race's two cars play recorded car state, an 80-byte record a car a 30 Hz frame (0x0600d684), indexed by the
// director's frame (0x0600df6c). At 60 both cars run the converted player physics (0x06006c4c) every step, and each
// is steered live, every step, towards its record for the matching time: the analog steering byte from the record's
// wheel angle plus heading and lateral corrections, the pedals from the record's speed plus the along-track error.
// The picture is always the physics car; the record is only the controller's reference. The demo is a montage: each
// shot plays another part of the recording, so at a cut the car takes the record's state, as the original's cars do.
// Enhanced mode only (tick 60 is forced to 30 at the original resolution). The controller keeps no state of its own:
// it reads game RAM and the records, so a snapshot restore resumes it exactly.
#pragma once

#include "game/port.h"

namespace stratos::game::attract {

// The attract race's one-field loop at tick 60 (half steps): the cars are driven by physics once the course's
// collision is loaded.
bool sixty();
bool driven();

// The course's collision for the physics (0x0600e088 at tick 60, before the replay data): the attract's AD file has
// no fine grid (0x00240000) and no wall and ground polygons (0x00248000.., where the replay records go), so the race's
// BG file of the course is loaded first and its work RAM-L 0x00240000..0x0028FFFF kept host side. Each physics step
// swaps it in and back out, so between steps work RAM-L holds the attract's data as at 30.
void load_collision();

// Car `object`'s first step (0x0600d5fc state 0) after its record was taken: the player physics' set-up, the state
// from the record.
void start_car(uint object);

// One step of car `object` (0x0600d5fc state 2): the controls towards the record, then the physics. Car 1's step
// ends with the two cars' contact (0x0600c628).
void step_car(uint object);

}  // namespace stratos::game::attract
