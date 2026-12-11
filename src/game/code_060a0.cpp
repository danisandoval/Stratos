// 0x060A0000: the main loop, a 40-byte stub the entry point copies into RAM. The game patches two immediates in
// it (0x060A0001: the vblank-out state each frame starts; 0x060A0013: the vblank-in state the frame waits on) and
// stores the current scene function at 0x060A001C.
#include "game/functions.h"
#include "game/game.h"

namespace stratos::game {

void f_060a0000() {
    for (;;) {
        G<std::uint8_t>(0x060aa801) = G<std::uint8_t>(0x060a0001);
        call(G<std::uint32_t>(0x060a001c));
        f_0600520c(char(G<std::uint8_t>(0x060a0013)));
    }
}

// The rest of a main-loop pass after its scene function returned, then the loop (a snapshot resume: game.h).
void main_loop_resume() {
    f_0600520c(char(G<std::uint8_t>(0x060a0013)));
    f_060a0000();
}

}  // namespace stratos::game
