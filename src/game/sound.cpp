// Sound start-up on the game side. The driver is loaded into sound RAM exactly as on the Saturn; SNDON then starts
// the native driver (src/snd, docs/decisions/0003-sound-driver.md), which reads its area maps from there.
#include "game/functions.h"
#include "game/hw.h"

namespace stratos::game {

// 0x06016b74: load the sound driver: stop the sound CPU (SMPC SNDOFF), set the SCSP to 4 Mbit memory mode, clear
// the driver area of sound RAM, load SDDRVS.DAT (its header places the parts), restart the sound CPU (SNDON) and
// set the driver's stereo/mono flag from the saved options (0x06040062 bit 5).
undefined4 f_06016b74() {
    f_060051fc();
    f_06017a82();
    f_060051fc();
    G<byte>(0x25b00400) = byte(2);
    fill_longs_down(0x25a0b000, 0, 0x2c00);
    f_0600f354(P<char>(0x06016ccc));
    G<byte>(0x060aa82c) = byte(1);
    f_060051fc();
    f_06017a5c();
    f_060051fc();
    G<byte>(0x25a004e1) |= 0x80;
    G<byte>(0x25a00483) &= 0x7f;
    if (G<byte>(0x06040062) & 0x20) G<byte>(0x25a00483) |= 0x80;
    G<byte>(0x060aa80b) = byte(0);
    G<byte>(0x060aa80d) = byte(1);
    G<byte>(0x060aaad8) = byte(0);
    return 0;
}

}  // namespace stratos::game
