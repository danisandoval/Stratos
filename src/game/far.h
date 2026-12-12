// The host-drawn geometry (wide.h set_host_draw) as the capture (wide.cpp) calls it. Internal to src/game.
#pragma once

#include "game/wide.h"

namespace stratos::game::wide::far {

void reset();                                // the capture turned on or off
void taken(Polygon* p);                      // the current course block polygon is drawn by the game (its clipper
                                             // or near-plane path); `p` (when not null) gets its model and index
void seal(Frame& frame, bool two_views);     // the frame's host polygons into frame.host
bool side_run_off();                         // full distance: worker Z's side run is not needed
// The game's course block selection (wide::selection) ran for `view` (0: the list at 0x060AA104, 1: at 0x060AA198).
void selection(int view, std::uint8_t sector, std::uint32_t base, std::uint8_t limit, std::int32_t size_cap);
void side(bool on);                          // worker Z's side run is running the game's code (hooks ignore it)
// For the capture's polygons: the game is drawing an animated object the host replaces (anim_begin), and the
// object's check tag (0: none).
bool replacing();
std::uint32_t anim_tag();
bool solid_car_model(std::uint32_t model);  // wide.h solid_car_model
bool wheel_car_model(std::uint32_t model);  // wide.h wheel_car_model

}  // namespace stratos::game::wide::far
