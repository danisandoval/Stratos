// Practice's course select (code_06020.cpp, code_06021.cpp).
#pragma once

namespace stratos::game {

// The loop 0x06020ea4 restores the handler saved at 0x060A8808 when the handler it ran leaves r3 negative; only
// the map scroll 0x06021570 does, on the frame it reaches its target. True once after that frame.
bool course_scroll_ended();

}  // namespace stratos::game
