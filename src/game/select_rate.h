// The selects' and the course intro's loops at tick 60 (D0007): the game select 0x0601fac4, the car select
// 0x0602015c, the course select 0x06020ea4 and the course intro 0x06015510 take one field a step. Vblank-in state 0x0E
// (or 0x28) then also does state 4's work (code_06004.cpp), so a step needs one wait.
#pragma once

#include "game/port.h"
#include "game/rate.h"

namespace stratos::game {

// Enter the scene's rate: the one-field loop at tick 60 only. The debug full step (D0007 check 2) keeps these
// screens on their 30 Hz loop, as at tick 30. True when the one-field loop runs; rate::leave_scene() ends it.
inline bool enter_select_scene() {
    const sat::Machine::Rate& r = rate::state();
    rate::enter_scene(r.tick == 60 && !r.full_step);
    return rate::one_field();
}

// The step's end in the one-field loop: the sub-step flips and one field passes (the state set at the step's start
// runs in that field's vblank-in).
inline void select_step_end() {
    rate::end_step();
    while (G<std::uint8_t>(0x060aa800) != 0) wait_field();
}

}  // namespace stratos::game
