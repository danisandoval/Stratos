// Comparison-only interrupt-timing events (quirks.h).
#include "game/quirks.h"

#include <fstream>
#include <sstream>
#include <vector>

#include "game/port.h"
#include "sat/snapshot.h"

namespace stratos::game {

namespace {

struct StackQuirk {
    std::uint32_t race = 0, counter = 0, call = 0, slot = 0;
    std::int32_t value = 0;
};

struct QuirkState {
    std::vector<StackQuirk> events;
    std::uint32_t race = 0, counter = 0, call = 0;
    bool seen = false;
};

QuirkState& state() {
    static QuirkState s;
    return s;
}

}  // namespace

bool load_stack_quirks(const std::string& path, std::string& error) {
    std::ifstream in(path);
    if (!in) return error = "cannot read " + path, false;
    QuirkState& s = state();
    for (std::string line; std::getline(in, line);) {
        if (const std::size_t hash = line.find('#'); hash != std::string::npos) line.resize(hash);
        std::istringstream items(line);
        StackQuirk q;
        std::string counter, value;
        if (!(items >> q.race >> counter >> q.call >> q.slot >> value)) {
            if (line.find_first_not_of(" \t\r") == std::string::npos) continue;
            return error = path + ": bad line: " + line, false;
        }
        if (q.slot > 2) return error = path + ": slot out of range: " + line, false;
        q.counter = std::uint32_t(std::stoul(counter, nullptr, 16));
        q.value = std::int32_t(std::stoul(value, nullptr, 16));
        s.events.push_back(q);
    }
    return true;
}

int stack_quirk_call() {
    QuirkState& s = state();
    if (s.events.empty()) return 0;
    const std::uint32_t counter = G<uint>(0x060aa168);
    if (!s.seen || counter < s.counter) ++s.race;
    if (!s.seen || counter != s.counter) s.call = 0;
    s.seen = true;
    s.counter = counter;
    return int(++s.call);
}

std::int32_t stack_quirk_term(int call, int slot, std::int32_t term) {
    if (call == 0) return term;
    const QuirkState& s = state();
    for (const StackQuirk& q : s.events)
        if (q.race == s.race && q.counter == s.counter && q.call == std::uint32_t(call) && q.slot == std::uint32_t(slot))
            return q.value;
    return term;
}

void quirks_state_part() { sat::add_state_value("quirks", state()); }

}  // namespace stratos::game
