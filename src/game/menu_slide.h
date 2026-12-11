// The Time Attack's panel slides on the line scroll, shared by the handlers in code_06024.cpp and code_06025.cpp.
#pragma once

namespace stratos::game {

struct MenuSlide {
    bool done = false;     // the last row move reached its limit (r0)
    bool reached = false;  // any row move did (r11 = 1)
};

MenuSlide menu_slide_rows(bool up, int limit, int delta);
void menu_slide_grow(const MenuSlide& s, bool always);

// The Car Settings slides (code_06026.cpp): 0x060A88B2 pairs of line scroll entries from `line`, `step` changed by
// `delta` a pair, to `limit`.
MenuSlide menu_slide_pairs(bool up, int line, int step, int delta, int limit);

}  // namespace stratos::game
