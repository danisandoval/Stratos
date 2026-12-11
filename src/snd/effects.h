// The sound chip's effects, as native effects (docs/decisions/0003-sound-driver.md, owner's option A). The game
// loads SCSP DSP programs (microcode, coefficients, ring addresses) through the driver; the microcode is never run.
// Each program the game ships was read once (local/sound/dsp_programs.md) and is rebuilt here as a fixed graph of
// native blocks: an echo on the ring buffer (two taps, each damped by a one-pole low-pass in the feedback), a
// biquad low-pass, three-stage two-pole filter chains behind a 4 x 4 send matrix, an overdrive (a gain of about 86
// clipped at full scale), plain gains. The program is recognised by a fingerprint of its microcode; every gain and
// delay is then read live from the coefficient and ring-address registers at the indices the microcode uses, so
// the driver's coefficient presets (command 0x12 / CC80) act on the effect as on the chip.
//
// Numbers follow the chip: inputs MIXS in a 24-bit domain (a 16-bit slot output at IMXL 7 is the sample << 8),
// coefficients 13-bit signed in register bits 15-3 (4096 = 1.0, product >> 12), a write with the shifter's x2 mode
// doubles, every write saturates to 24 bits, an output EFREG is the value >> 8 (16-bit). The ring buffer holds RBL
// 8K/16K/32K/64K words; a tap MADRS reads the word written MADRS samples ago. Not modelled: the 16-bit float format
// of ring memory (its rounding), the ring buffer's place in sound RAM (a native buffer of the same size is used).
#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace stratos::snd {

// The game's DSP programs by microcode (local/sound/dsp_programs.md):
//   echo_lowpass  SDSELECT, SDORGSEL, SDORGSNG, SDENDING, SDCERE: stereo echo of MIXS0 to EFREG0/1, low-pass of
//                 MIXS1 to EFREG2.
//   race_matrix   SDDESERT, SDFOREST: MIXS0-3 through a 4 x 4 send matrix (presets) to a dry and a filtered path
//                 each side (EFREG0/1), echo of MIXS4 (EFREG2/3), overdrive of MIXS5 (EFREG4).
//   race_mix      SDDESE_N, SDFORE_N: MIXS0-3 summed to EFREG0 and 1, echo of MIXS4 (EFREG2/3), overdrive of MIXS5
//                 (EFREG4).
//   echo_drive    SDNAME: stereo echo of MIXS0 (EFREG0/1), overdrive of MIXS5 (EFREG4).
enum class DspKind : std::uint8_t { none, echo_lowpass, race_matrix, race_mix, echo_drive, unknown };

const char* dsp_kind_name(DspKind k);

class Effects {
public:
    Effects() : ring_(0x10000, 0) {}

    // Every effect silent, the ring buffer and filter states cleared.
    void reset();

    // The program memory changed: recognise it (`regs`: the chip's register file, MPRO at 0x800-0xBFF) and clear
    // the effect state, as the driver's load clears the ring and TEMP.
    void load(const std::uint8_t* regs);
    DspKind kind() const { return kind_; }
    // Tests: run kind `k` on synthetic coefficients, without its microcode.
    void use(DspKind k) {
        reset();
        kind_ = k;
    }

    // The microcode fingerprint (FNV-1a 64 of MPRO's 1024 bytes) and the kind it names (none for all zero).
    static std::uint64_t fingerprint(const std::uint8_t* mpro);
    static DspKind classify(const std::uint8_t* mpro);

    // One sample. `mixs`: the 16 input mixes (24-bit domain); `efreg`: the 16 outputs (16-bit), written. COEF,
    // MADRS and RBL are read from `regs`.
    void run(const std::uint8_t* regs, const std::int32_t* mixs, std::int32_t* efreg);

private:
    struct Echo {
        int lp, tap0, tap1, fb, in, wet, dry;  // coefficient indices
    };
    struct EchoOut {
        std::int32_t a, b;
    };
    EchoOut echo(const std::uint8_t* regs, const Echo& e, std::int32_t in);
    std::int32_t tap(const std::uint8_t* regs, int madrs, int plus) const;
    std::int32_t drive(const std::uint8_t* regs, std::int32_t v, int gain, int out) const;

    DspKind kind_ = DspKind::none;
    std::vector<std::int32_t> ring_;
    std::uint32_t mask_ = 0x1fff;
    std::uint32_t dec_ = 0;  // the ring's write position, one word down per sample
    std::int32_t lp_a_ = 0, lp_b_ = 0;   // the echo taps' damping states
    std::array<std::int32_t, 2> bx_{}, by_{};  // biquad history (x[n-1], x[n-2]; y[n-1], y[n-2])
    std::array<std::array<std::int32_t, 2>, 6> pole_{};  // the race filter chains' stages (y[n-1], y[n-2])
};

}  // namespace stratos::snd
