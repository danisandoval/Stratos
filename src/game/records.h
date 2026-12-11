// Helpers shared by the Records screen's code (code_0602c.cpp, code_0602e.cpp).
#pragma once

#include "game/functions.h"

namespace stratos::game {

// 0x0602caf8's body: the BCD time `time` at `dst` with the digit writer `writer`; `wide` and `mark` are the r11 and
// r14 that the writer 0x0602cb62 reads from its caller.
void write_time(uint dst, uint time, uint writer, int wide, int mark);

}  // namespace stratos::game
