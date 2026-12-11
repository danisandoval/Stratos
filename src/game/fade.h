// The colour offset fade (src/game/code_06022.cpp). 0x06022564 takes ten register arguments (r4-r13), more than a
// call through the code registry carries, so its callers call this native helper directly.
#pragma once

namespace stratos::game {

// 0x06022564: start a colour offset fade on all screens: every `frames` frames, from `start` towards `target` by
// `step` (red, green, blue); the start colour is written at once.
void start_fade(short frames, const short (&start)[3], const short (&target)[3], const short (&step)[3]);

}  // namespace stratos::game
