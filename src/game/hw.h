// Hardware sequences that recur in the game's code, named once (each is a few register accesses the SH-2 code
// repeats inline), and the game's small memory helpers that take their pointers in registers.
#pragma once

#include <cstdint>

#include "game/port.h"

namespace stratos::game {

namespace hw {

// SCU interrupt status: acknowledge (write 0xFFFFFF7C to IST), as both vblank handlers do on exit.
inline void scu_ack_interrupts() { G<undefined4>(0x25fe00a0) = 0xffffff7c; }

// Start SCU DMA level `level` (enable + go) without waiting.
inline void scu_dma_go(int level) { G<undefined4>(0x25fe0010 + 0x20 * std::uint32_t(level)) = 0x101; }

// Level-2 DMA from `src` (destination and count were set up at init), started and waited for.
inline void scu_dma2_from(std::uint32_t src) {
    G<undefined4>(0x25fe0040) = src;
    G<undefined4>(0x25fe0050) = 0x101;
    while ((G<undefined4>(0x25fe007c).get() >> 8) & 0x10) {
    }
}

// If VDP1 has not finished drawing (EDSR.CEF clear), force the end and keep the last-command address (LOPR) in
// 0x060AA87C.
inline void vdp1_force_end_if_drawing() {
    if ((G<undefined2>(0x25d00010).get() & 2) == 0) {
        G<undefined2>(0x25d0000c) = 0;
        G<undefined2>(0x060aa87c) = G<undefined2>(0x25d00014);
    }
}

// The tail at 0x06004dbc: force the VDP1 end if needed, then start level-0 DMA (the next command list).
inline void vdp1_end_and_start_draw() {
    vdp1_force_end_if_drawing();
    scu_dma_go(0);
}

// An SMPC command as the game issues it inline: wait for SF clear, set SF, write COMREG, wait for SF clear
// (0x02 SSHON, 0x06/0x07 SNDON/SNDOFF, 0x19/0x1A RESENAB/RESDISA). The SMPC completes commands at once.
inline void smpc_command(std::uint8_t command) {
    while (G<byte>(0x20100063).get() & 1) {
    }
    G<byte>(0x20100063) = byte(1);
    G<byte>(0x2010001f) = byte(command);
    while (G<byte>(0x20100063).get() & 1) {
    }
}

// The sound driver's mailbox: the game writes commands at 0x25A00700 and sets bit 7 of 0x25A004E0; the driver (on
// the sound CPU) takes them and clears the bit. Loops that wait for the bit call this: the native driver (src/snd)
// takes the pending commands at once, as the 68000 polls them continuously. With the sound CPU off nothing would
// clear the bit; the wait then ends as if it had (the SH-2 would hang).
inline void sound_driver_step() {
    sat::machine().sound.service();
    if (!sat::machine().sound.running()) G<byte>(0x25a004e0) = byte(G<byte>(0x25a004e0).get() & 0x7f);
}

// BCR1 (0xFFFFFFE0): bit 15 of its low word reads 1 on the slave SH-2 (MASTER/SLAVE pin), which the game reads to
// tell the CPUs apart (0x06018660 picks the slave's projection block by it). Slave jobs run on the master's thread
// in the port, so a slave job's port marks the CPU as the slave while it runs.
inline bool on_slave() { return (G<std::uint16_t>(0xffffffe2).get() & 0x8000) != 0; }
class AsSlave {
public:
    AsSlave() : saved_(G<std::uint16_t>(0xffffffe2).get()) { G<std::uint16_t>(0xffffffe2) = std::uint16_t(saved_ | 0x8000); }
    ~AsSlave() { G<std::uint16_t>(0xffffffe2) = saved_; }
    AsSlave(const AsSlave&) = delete;
    AsSlave& operator=(const AsSlave&) = delete;

private:
    std::uint16_t saved_;
};

}  // namespace hw

// 0x060056a0 with its register arguments: store `value` into `count` longwords below `end` (r8), downwards.
inline void fill_longs_down(std::uint32_t end, std::uint32_t value, std::uint32_t count) {
    for (std::uint32_t i = 1; i <= count; ++i) G<std::uint32_t>(end - 4 * i) = value;
}

// 0x06005674 with its register arguments: copy `count` longwords from `src` (r8) to `dst` (r9); returns the
// last longword copied (r0).
inline std::uint32_t fill_copy_longs(std::uint32_t src, std::uint32_t dst, std::uint32_t count) {
    std::uint32_t v = 0;
    for (std::uint32_t i = 0; i < count; ++i) {
        v = G<std::uint32_t>(src + 4 * i);
        G<std::uint32_t>(dst + 4 * i) = v;
    }
    return v;
}

}  // namespace stratos::game
