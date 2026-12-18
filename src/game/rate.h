// The game's logic rate (D0007): `[game] tick = 30 | 60`. At 30 the race steps every second field, as on the Saturn;
// at 60 its own step runs every field and the state keeps its 30 Hz units, so each step is half a tick:
//   - an integrator adds half of its per-tick increment (half(x): half_a on the even sub-step, half_b on the odd one,
//     the two adding up to x exactly);
//   - a per-tick factor k becomes its square root (scale(k, v); ease(k, d) for an easing share);
//   - a per-tick difference used as a rate is doubled (twice(x));
//   - bookkeeping (clocks, counters, sound gates) runs on the even sub-step only (full()).
// The switch is host side (sat::Machine::rate), never in game RAM. Outside the race's one-field loop, at tick 30 and
// in the debug full step (check 2) every helper is the identity and full() is true: the 30 Hz path is unchanged.
#pragma once

#include <cstdint>

#include "game/fixed.h"
#include "sat/machine.h"

namespace stratos::game::rate {

inline sat::Machine::Rate& state() { return sat::machine().rate; }

// The race scene's one-field loop runs (tick 60, or the debug full step).
inline bool one_field() { return state().one_field; }
// Steps are half ticks: the one-field loop at tick 60 (not the full step).
inline bool halves() {
    const sat::Machine::Rate& r = state();
    return r.one_field && !r.full_step && !r.whole;
}

// While alive, work run on the even sub-step only (the objects not converted yet) takes whole 30 Hz ticks: every
// helper is the identity, as at 30.
class WholeTicks {
public:
    WholeTicks() : was_(state().whole) { state().whole = true; }
    ~WholeTicks() { state().whole = was_; }
    WholeTicks(const WholeTicks&) = delete;
    WholeTicks& operator=(const WholeTicks&) = delete;

private:
    bool was_;
};
// The sub-step: 0 on the even (full) step, 1 on the odd one; always 0 unless steps are half ticks.
inline int sub() { return halves() ? state().sub : 0; }
// The even sub-step, and every step unless steps are half ticks: where the 30 Hz bookkeeping runs.
inline bool full() { return sub() == 0; }

// The two halves of a per-tick increment: half_a(x) + half_b(x) == x exactly (x itself unless steps are halves).
inline std::int32_t half_a(std::int32_t x) { return halves() ? (x >> 1) : x; }
inline std::int32_t half_b(std::int32_t x) {
    return halves() ? std::int32_t(std::uint32_t(x) - std::uint32_t(x >> 1)) : x;
}
// This sub-step's half of the per-tick increment x.
inline std::int32_t half(std::int32_t x) { return sub() == 0 ? half_a(x) : half_b(x); }
// A per-step difference as the per-tick rate the game uses it as.
inline std::int32_t twice(std::int32_t x) { return halves() ? std::int32_t(std::uint32_t(x) << 1) : x; }

// The square root of the 16.16 factor k (0 < k < 4.0) with 32 fraction bits, computed from the game's own constant
// at its first use and cached (rate.cpp).
std::uint64_t root_q32(std::int32_t k);
// 1 - sqrt(1 - k) with 32 fraction bits (0 <= k <= 1.0): the per-step share of a per-tick easing share k.
std::uint64_t ease_q32(std::int32_t k);

// v times a factor with 32 fraction bits (floored, as the SH-2's products are).
inline std::int32_t mul_q32(std::int32_t v, std::uint64_t q) {
    const std::int64_t whole = std::int64_t(v) * std::int64_t(q >> 32);
    const std::int64_t part = (std::int64_t(v) * std::int64_t(q & 0xffffffffu)) >> 32;
    return std::int32_t(std::uint32_t(std::uint64_t(whole + part)));
}

// v damped by the per-tick factor k (16.16): sh2::fixmul(k, v) per tick, v times sqrt(k) per half step.
inline std::int32_t scale(std::int32_t k, std::int32_t v) {
    return halves() ? mul_q32(v, root_q32(k)) : sh2::fixmul(k, v);
}
// The share of the difference d an easing filter (x += d * k per tick) takes this step: sh2::fixmul(d, k) per tick.
inline std::int32_t ease(std::int32_t k, std::int32_t d) {
    return halves() ? mul_q32(d, ease_q32(k)) : sh2::fixmul(d, k);
}

// The scene loops (code_06011.cpp). A one-player race scene takes the host's tick when it starts; the rate never
// changes mid-race. The step's end flips the sub-step.
inline void enter_scene(bool one_player) {
    sat::Machine::Rate& r = state();
    r.one_field = one_player && (r.tick == 60 || r.full_step);
    r.sub = 0;
}
// A replay scene that takes the rate its recording was made at, whatever the tick now (the staff roll; D0007): the
// one-field loop for a recording made at 60 (`sixty`: it holds the odd steps' words), or in the debug full step.
inline void enter_recorded_scene(bool sixty) {
    sat::Machine::Rate& r = state();
    r.one_field = sixty || r.full_step;
    r.sub = 0;
}
inline void leave_scene() {
    sat::Machine::Rate& r = state();
    r.one_field = false;
    r.sub = 0;
}
inline void end_step() {
    if (halves()) {
        state().sub ^= 1;
        if (state().sub == 0) state().brake_direction = {};
    }
}

}  // namespace stratos::game::rate
