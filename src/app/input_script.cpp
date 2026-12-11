#include "app/input_script.h"

#include <filesystem>
#include <fstream>
#include <regex>
#include <sstream>

namespace stratos::app {

namespace {

// sat::Machine::pad bits.
int button_bit(const std::string& name) {
    static const std::map<std::string, int> bits = {
        {"Right", 15}, {"Left", 14}, {"Down", 13}, {"Up", 12}, {"Start", 11}, {"A", 10}, {"C", 9},
        {"B", 8},      {"R", 7},     {"X", 6},     {"Y", 5},  {"Z", 4},      {"L", 3}};
    const auto it = bits.find(name);
    return it == bits.end() ? -1 : it->second;
}

}  // namespace

bool load_input_script(const std::string& path, InputScript& out, std::string& error) {
    std::ifstream in(path);
    if (!in) {
        error = "cannot open input script " + path;
        return false;
    }
    static const std::regex line_re(R"(^\s*(\d+)(?:-(\d+)(?:/(\d+)x(\d+))?)?\s+(\S+)\s*$)");
    std::string line;
    int number = 0;
    while (std::getline(in, line)) {
        ++number;
        if (number == 1 && line.rfind("# Recorded by stratos", 0) == 0) out.port_fields = true;
        if (const auto hash = line.find('#'); hash != std::string::npos) line.erase(hash);
        if (line.find_first_not_of(" \t\r") == std::string::npos) continue;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::smatch m;
        if (!std::regex_match(line, m, line_re)) {
            error = path + ":" + std::to_string(number) + ": bad line";
            return false;
        }
        const std::uint64_t first = std::stoull(m[1]);
        const std::uint64_t last = m[2].matched ? std::stoull(m[2]) : first;
        const std::uint64_t period = m[3].matched ? std::stoull(m[3]) : 1;
        const std::uint64_t hold = m[4].matched ? std::stoull(m[4]) : 1;
        std::array<std::uint16_t, 2> set{};
        std::stringstream names(m[5].str());
        for (std::string name; std::getline(names, name, ',');) {
            int port = -1;
            if (name.rfind("P1_", 0) == 0) port = 0;
            if (name.rfind("P2_", 0) == 0) port = 1;
            const int bit = port < 0 ? -1 : button_bit(name.substr(3));
            if (bit < 0) {
                error = path + ":" + std::to_string(number) + ": unknown button " + name;
                return false;
            }
            set[std::size_t(port)] |= std::uint16_t(1u << bit);
        }
        if (period == 0) {
            error = path + ":" + std::to_string(number) + ": period 0";
            return false;
        }
        for (std::uint64_t f = first; f <= last; ++f) {
            if ((f - first) % period >= hold) continue;
            auto& cur = out.frames[f];
            cur[0] |= set[0];
            cur[1] |= set[1];
        }
    }
    return true;
}

namespace {

// Adds each "frame old new" line's new state (with `prefix`) to `states`; false if the file cannot be read.
bool read_events(const std::filesystem::path& path, const std::string& prefix,
                 std::map<std::string, std::vector<std::uint64_t>>& states) {
    std::ifstream in(path);
    if (!in) return false;
    std::string line;
    std::getline(in, line);  // header
    while (std::getline(in, line)) {
        std::istringstream fields(line);
        std::uint64_t frame = 0;
        std::string old_state, new_state;
        if (!(fields >> frame >> old_state >> new_state)) continue;
        states[prefix + new_state].push_back(frame);
    }
    return true;
}

}  // namespace

bool EventClock::load(const std::string& scenes_tsv, std::string& error) {
    if (!read_events(scenes_tsv, "", oracle_)) return error = "cannot read " + scenes_tsv, false;
    const std::filesystem::path dir = std::filesystem::path(scenes_tsv).parent_path();
    read_events(dir / "handlers.tsv", kHandlerPrefix, oracle_);
    // The race frame counter's changes (trace.lua's counters.tsv beside scenes.tsv, when the run has one).
    if (std::ifstream ctr{dir / "counters.tsv"}) {
        std::string line;
        std::getline(ctr, line);  // header
        while (std::getline(ctr, line)) {
            std::istringstream fields(line);
            std::uint64_t frame = 0;
            std::string key;
            if (fields >> frame >> key) oracle_[key].push_back(frame);
        }
    }
    loaded_ = true;
    return true;
}

void EventClock::port_state(const std::string& state, std::uint64_t field) {
    const std::size_t n = seen_[state]++;
    const auto it = oracle_.find(state);
    if (it == oracle_.end() || n >= it->second.size()) return;  // not in the oracle run: keep the last offset
    offset_ = std::int64_t(it->second[n]) - std::int64_t(field);
}

}  // namespace stratos::app
