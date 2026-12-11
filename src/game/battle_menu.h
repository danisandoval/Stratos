// The 2P select's line scroll slides, shared by its handlers in code_06029.cpp and code_0602a.cpp.
#pragma once

#include "game/functions.h"
#include "game/menu_slide.h"

namespace stratos::game {

// One of the four line scroll moves: 0x060267c6 (0x25E7FE00 up), 0x06026808 (0x25E7FE00 down), 0x060267d8
// (0x25E7FC00 up), 0x06026818 (0x25E7FC00 down); (line r1, count r2, step r4, limit r3).
using LineMove = bool (*)(int line, int count, int step, int limit);

// `rows` pairs of line scroll entries from `line` (+2 a row), moved by `step` (changed by `delta` a row) to `limit`,
// each move repeated 0x060A88CE times. `done`: the last move reached the limit; `reached`: any did (the SH-2 code sets
// r11 to 1 then; it is not 1 on entry, see menu_slide_rows).
inline MenuSlide battle_slide_rows(LineMove move, int line, int step, int delta, int limit, int rows) {
    MenuSlide s;
    for (; rows != 0; --rows, line += 2, step += delta) {
        for (int n = G<short>(0x060a88ce); n != 0; --n) {
            s.done = move(line, 2, step, limit);
            if (s.done) s.reached = true;
        }
    }
    return s;
}

// One line scroll pair (`line`) moved by `step` to `limit`, 0x060A88CE times.
inline void battle_slide_pair(LineMove move, int line, int step, int limit) {
    for (int n = G<short>(0x060a88ce); n != 0; --n) move(line, 2, step, limit);
}

// The row count `rows_var` grows by one; at `top` or more it is set to `cap`. Unless a row reached its limit the step
// `step_var` grows by one (`always`: every frame; else only when the count is at `top`).
inline void battle_slide_grow(const MenuSlide& s, bool always, int top, int cap, std::uint32_t rows_var,
                              std::uint32_t step_var) {
    const int rows = G<short>(rows_var) + 1;
    if (rows < top && !always) {
        G<short>(rows_var) = short(rows);
        return;
    }
    if (!s.reached) G<short>(step_var) = short(G<short>(step_var) - 1);
    G<short>(rows_var) = short(rows < top ? rows : cap);
}

}  // namespace stratos::game
