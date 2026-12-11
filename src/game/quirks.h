// Comparison-only stand-ins for words the original game loses to interrupt timing (docs/debts/0001-cross-product-interrupt-race.md).
//
// 0x0601B924 (the cross product) keeps each negated term one word below the stack pointer between a store and the
// multiply that reads it back. An interrupt accepted in that window pushes SR onto that word, so on the Saturn (and
// in the oracle) the multiply sometimes reads SR instead of the term. The port has no instruction timing and always
// reads the term. For a whole-run comparison, `stratos run --quirks FILE` replays such events where the oracle showed
// them; without the option nothing changes.
#pragma once

#include <cstdint>
#include <string>

namespace stratos::game {

// Loads FILE: one event a line, `race counter call slot value` (race from 1, counted where the race counter
// 0x060AA168 goes down; counter and value in hex; call = the 0x0601B924 call number since the counter last changed,
// from 1; slot 0..2 = which of its three terms). '#' starts a comment.
bool load_stack_quirks(const std::string& path, std::string& error);

// Counts a 0x0601B924 call: its number since the race counter last changed, or 0 when no events are loaded.
int stack_quirk_call();

// The negated term `term` of slot `slot` (0..2, in the order the SH-2 stores them) of call `call` as the oracle left it.
std::int32_t stack_quirk_term(int call, int slot, std::int32_t term);

// Registers the event state with sat/snapshot.h.
void quirks_state_part();

}  // namespace stratos::game
