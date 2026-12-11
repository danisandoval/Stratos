#include "snd/effects.h"

#include <algorithm>

namespace stratos::snd {

namespace {
// Fingerprints of the four microcode images the game ships (FNV-1a 64 of MPRO; local/sound/dsp_programs.md).
constexpr std::uint64_t kEchoLowpass = 0x28d193820b672689ull;
constexpr std::uint64_t kRaceMatrix = 0x52eb1a292d71456eull;
constexpr std::uint64_t kRaceMix = 0x6f2865d1e8a26bd6ull;
constexpr std::uint64_t kEchoDrive = 0x537000ac74780188ull;

std::int32_t sat(std::int64_t v) { return std::int32_t(std::clamp<std::int64_t>(v, -0x800000, 0x7fffff)); }
// A coefficient register: 13 bits signed in bits 15-3.
int coef(const std::uint8_t* regs, int k) {
    return std::int16_t(std::uint16_t(regs[0x700 + 2 * k] << 8 | regs[0x701 + 2 * k])) >> 3;
}
std::uint32_t madrs(const std::uint8_t* regs, int k) { return std::uint32_t(regs[0x780 + 2 * k] << 8 | regs[0x781 + 2 * k]); }
// X x Y >> 12, as the multiplier: 24-bit X, 13-bit Y.
std::int64_t mul(std::int32_t x, int c) { return (std::int64_t(x) * c) >> 12; }
// An output register: the 24-bit value >> 8.
std::int32_t out16(std::int32_t v) { return v >> 8; }
}  // namespace

const char* dsp_kind_name(DspKind k) {
    switch (k) {
    case DspKind::none: return "none";
    case DspKind::echo_lowpass: return "echo+lowpass";
    case DspKind::race_matrix: return "race matrix+filters, echo, overdrive";
    case DspKind::race_mix: return "race mix, echo, overdrive";
    case DspKind::echo_drive: return "echo, overdrive";
    default: return "unknown";
    }
}

std::uint64_t Effects::fingerprint(const std::uint8_t* mpro) {
    std::uint64_t h = 0xcbf29ce484222325ull;
    for (int i = 0; i < 0x400; ++i) {
        h ^= mpro[i];
        h *= 0x100000001b3ull;
    }
    return h;
}

DspKind Effects::classify(const std::uint8_t* mpro) {
    if (std::all_of(mpro, mpro + 0x400, [](std::uint8_t b) { return b == 0; })) return DspKind::none;
    switch (fingerprint(mpro)) {
    case kEchoLowpass: return DspKind::echo_lowpass;
    case kRaceMatrix: return DspKind::race_matrix;
    case kRaceMix: return DspKind::race_mix;
    case kEchoDrive: return DspKind::echo_drive;
    default: return DspKind::unknown;
    }
}

void Effects::reset() {
    kind_ = DspKind::none;
    std::fill(ring_.begin(), ring_.end(), 0);
    dec_ = 0;
    lp_a_ = lp_b_ = 0;
    bx_ = {};
    by_ = {};
    pole_ = {};
}

void Effects::load(const std::uint8_t* regs) {
    reset();
    kind_ = classify(regs + 0x800);
}

// The word written `madrs + plus` samples ago (the chip reads MADRS + the per-sample down counter).
std::int32_t Effects::tap(const std::uint8_t* regs, int k, int plus) const {
    return ring_[(dec_ + madrs(regs, k) + std::uint32_t(plus)) & mask_];
}

// The echo every program builds the same way: two taps (MADRS1, MADRS2), each read as a pair of neighbouring words
// weighted tap0/tap1 and damped by a one-pole low-pass (lp: the previous output's weight); the ring is written
// (at MADRS0 = 0) with fb x (damped A + damped B) + in; outputs: wet x the tap's first word + dry x in.
Effects::EchoOut Effects::echo(const std::uint8_t* regs, const Echo& e, std::int32_t in) {
    const auto c = [&](int k) { return coef(regs, k); };
    const std::int32_t a0 = tap(regs, 1, 0), a1 = tap(regs, 1, 1), b0 = tap(regs, 2, 0), b1 = tap(regs, 2, 1);
    lp_a_ = sat(mul(lp_a_, c(e.lp)) + mul(a0, c(e.tap0)) + mul(a1, c(e.tap1)));
    lp_b_ = sat(mul(lp_b_, c(e.lp)) + mul(b0, c(e.tap0)) + mul(b1, c(e.tap1)));
    ring_[(dec_ + madrs(regs, 0)) & mask_] = sat(mul(lp_a_, c(e.fb)) + mul(lp_b_, c(e.fb)) + mul(in, c(e.in)));
    return {sat(mul(a0, c(e.wet)) + mul(in, c(e.dry))), sat(mul(b0, c(e.wet)) + mul(in, c(e.dry)))};
}

// The overdrive: 11 doublings of v x gain, each saturated to full scale, then x out.
std::int32_t Effects::drive(const std::uint8_t* regs, std::int32_t v, int gain, int out) const {
    const int g = coef(regs, gain);
    for (int i = 0; i < 11; ++i) v = sat(2 * mul(v, g));
    return sat(mul(v, coef(regs, out)));
}

void Effects::run(const std::uint8_t* regs, const std::int32_t* mixs, std::int32_t* efreg) {
    std::fill(efreg, efreg + 16, 0);
    if (kind_ == DspKind::none || kind_ == DspKind::unknown) return;
    const auto c = [&](int k) { return coef(regs, k); };
    const int rbl = ((regs[0x402] << 8 | regs[0x403]) >> 7) & 3;  // RBL: bits 8-7 of the word at 0x402
    mask_ = (0x2000u << rbl) - 1;

    switch (kind_) {
    case DspKind::echo_lowpass: {
        const std::int32_t in = sat(mul(mixs[0], c(5)));
        const EchoOut e = echo(regs, {8, 6, 7, 9, 0, 10, 11}, in);
        efreg[0] = out16(sat(mul(e.a, c(12))));
        efreg[1] = out16(sat(mul(e.b, c(13))));
        // Biquad on MIXS1: y = 2 (C15 x + C16 x' + C17 x'' + C18 y' + C19 y''), output + 2 C2 x.
        const std::int32_t x = sat(mul(sat(mul(mixs[1], c(14))), c(0)));
        const std::int64_t acc = mul(bx_[1], c(17)) + mul(bx_[0], c(16)) + mul(x, c(15)) + mul(by_[0], c(18)) +
                                 mul(by_[1], c(19));
        const std::int32_t y = sat(2 * acc);
        const std::int32_t o = sat(2 * (acc + mul(x, c(2))));
        bx_ = {x, bx_[0]};
        by_ = {y, by_[0]};
        efreg[2] = out16(sat(mul(o, c(20))));
        break;
    }
    case DspKind::race_matrix: {
        std::array<std::int32_t, 6> m{};
        for (int i = 0; i < 6; ++i) m[std::size_t(i)] = sat(mul(mixs[i], c(5 + i)));
        // The send matrix: input g to A (filtered, left) C11+4g, B (dry, left) C12+4g, C (dry, right) C13+4g,
        // D (filtered, right) C14+4g. The presets (command 0x12, group g) rewrite these four.
        std::int64_t sa = 0, sb = 0, sc = 0, sd = 0;
        for (int g = 0; g < 4; ++g) {
            sa += mul(m[std::size_t(g)], c(11 + 4 * g));
            sb += mul(m[std::size_t(g)], c(12 + 4 * g));
            sc += mul(m[std::size_t(g)], c(13 + 4 * g));
            sd += mul(m[std::size_t(g)], c(14 + 4 * g));
        }
        // Two chains of three two-pole stages, y = 2 (b x + a1 y' + a2 y''): C27-C35 on A, C36-C44 on D.
        const auto stage = [&](int s, std::int32_t x, int k) {
            auto& p = pole_[std::size_t(s)];
            const std::int32_t y = sat(2 * (mul(p[1], c(k + 2)) + mul(p[0], c(k + 1)) + mul(x, c(k))));
            p = {y, p[0]};
            return y;
        };
        const std::int32_t fa = stage(2, stage(1, stage(0, sat(sa), 27), 30), 33);
        const std::int32_t fd = stage(5, stage(4, stage(3, sat(sd), 36), 39), 42);
        const std::int32_t left = sat(mul(fa, c(0)) + mul(sat(sb), c(0)));
        const std::int32_t right = sat(mul(fd, c(0)) + mul(sat(sc), c(0)));
        const EchoOut e = echo(regs, {47, 45, 46, 48, 0, 49, 50}, m[4]);
        const std::int32_t od = drive(regs, m[5], 51, 52);
        efreg[0] = out16(sat(mul(left, c(53))));
        efreg[1] = out16(sat(mul(right, c(54))));
        efreg[2] = out16(sat(mul(e.a, c(55))));
        efreg[3] = out16(sat(mul(e.b, c(56))));
        efreg[4] = out16(sat(mul(od, c(57))));
        break;
    }
    case DspKind::race_mix: {
        std::array<std::int32_t, 6> m{};
        for (int i = 0; i < 6; ++i) m[std::size_t(i)] = sat(mul(mixs[i], c(5 + i)));
        const std::int32_t sum = sat(mul(m[0], c(11)) + mul(m[1], c(12)) + mul(m[2], c(13)) + mul(m[3], c(14)));
        const EchoOut e = echo(regs, {17, 15, 16, 18, 0, 19, 20}, m[4]);
        const std::int32_t od = drive(regs, m[5], 21, 22);
        efreg[0] = out16(sat(mul(sum, c(23))));
        efreg[1] = out16(sat(mul(sum, c(24))));
        efreg[2] = out16(sat(mul(e.a, c(25))));
        efreg[3] = out16(sat(mul(e.b, c(26))));
        efreg[4] = out16(sat(mul(od, c(27))));
        break;
    }
    case DspKind::echo_drive: {
        const std::int32_t d = sat(mul(mixs[5], c(5)));
        const std::int32_t in = sat(mul(mixs[0], c(6)));
        const EchoOut e = echo(regs, {9, 7, 8, 10, 0, 11, 12}, in);
        efreg[0] = out16(sat(mul(e.a, c(13))));
        efreg[1] = out16(sat(mul(e.b, c(14))));
        efreg[4] = out16(sat(mul(drive(regs, d, 15, 16), c(17))));
        break;
    }
    default: break;
    }
    --dec_;
}

}  // namespace stratos::snd
