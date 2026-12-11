// Question: do the key recordings still reach their milestones in the same scene order with the same game state?
// Each case runs `stratos run` headless on a recording, then checks against local/baselines/milestones/<case>.tsv:
// - the run ends without a stop (exit 0) and enters each milestone scene or menu handler;
// - the scene/mode states of scenes.tsv come in the stored order (fields may move: reported, not failed);
// - SHA-1 of work RAM-H (key regions and whole) and RAM-L at each milestone + K fields equal the stored ones.
// `test_milestones_data [menus | long | all]` runs one group (default menus; ctest runs menus and long as two tests,
// so each stays well under its timeout).
// STRATOS_BASELINE=write stores new expectations (CLAUDE.md: only after a milestone merge; the exe is copied beside
// them). Skips (77) without the disc, a recording, the oracle run a case aligns to, or the stored expectations.
#include <process.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "cd/sha1.h"

namespace fs = std::filesystem;

namespace {

struct Milestone {
    const char* event;  // a scene/mode state prefix ("0601e4e8") or a menu handler ("h:0602767e")
    int after;          // RAM hashed this many fields after the event
};

struct Case {
    const char* name;
    const char* group;
    const char* input;  // recording, from the repository root
    const char* align;  // --input-align scenes.tsv, or nullptr (recording in port fields)
    int fields;
    std::vector<Milestone> milestones;
};

const std::vector<Case>& cases() {
    static const std::vector<Case> all = {
        {"race_drive", "menus", "tools/oracle/inputs/race_drive.inp", "local/oracle/drive_a/scenes.tsv", 6000,
         {{"06011170", 600}, {"06011170", 2000}}},
        {"records", "menus", "tools/oracle/inputs/records.inp", "local/oracle/b3_rec1/scenes.tsv", 5000,
         {{"0602cc74", 30}, {"0602cc74", 600}, {"0602cc74", 1200}}},
        {"options", "menus", "tools/oracle/inputs/options.inp", "local/oracle/c1_opt/scenes.tsv", 5100,
         {{"06032f60", 100}, {"06032f60", 600}, {"06032f60", 1300}}},
        {"practice_retire", "menus", "local/run/b4_prac_drive.inp", nullptr, 9800,
         {{"06011170", 1000}, {"06032378", 10}}},
        {"k3_ending", "long", "local/run/a3/k3.inp", nullptr, 21000,
         {{"06011170", 3000}, {"0602ff84", 1}, {"0601e4e8", 30}}},
        {"ta_result", "long", "local/run/d1/ta5.inp", nullptr, 19300, {{"060262a4", 30}, {"0602425c", 10}}},
        {"battle_result", "long", "local/run/d1/bat3.inp", nullptr, 17600, {{"0602b7e4", 30}, {"0602b7e4", 400}}},
    };
    return all;
}

struct Row {
    long long field;
    std::string state;
};

std::vector<Row> read_log(const fs::path& path) {
    std::vector<Row> rows;
    std::ifstream in(path);
    std::string line;
    std::getline(in, line);
    while (std::getline(in, line)) {
        std::istringstream s(line);
        Row r;
        std::string old;
        if (s >> r.field >> old >> r.state) rows.push_back(r);
    }
    return rows;
}

std::vector<std::uint8_t> read_file(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// The first field at which the event was entered, or -1.
long long event_field(const std::vector<Row>& scenes, const std::vector<Row>& handlers, const std::string& event) {
    const bool handler = event.rfind("h:", 0) == 0;
    const std::string key = handler ? event.substr(2) : event;
    for (const Row& r : handler ? handlers : scenes)
        if (r.state.rfind(key, 0) == 0) return r.field;
    return -1;
}

struct Region {
    const char* name;
    std::size_t start, end;  // offsets in the dump
    bool low;                // work RAM-L
};

const Region kRegions[] = {
    {"menu", 0xA8800, 0xA8E00, false},  // menu handler, menu and record state
    {"game", 0xAA000, 0xAB000, false},  // vblank state, mode, race words, pads
    {"cars", 0xB0000, 0xB4000, false},  // car objects
    {"wramh", 0, 0x100000, false},      // all of work RAM-H outside tools/oracle/ram_masks.tsv
    {"wraml", 0, 0x100000, true},       // all of work RAM-L outside the masks
};

// Zeroes the ranges of tools/oracle/ram_masks.tsv (stacks, BIOS and library work areas: not modelled byte for byte,
// so a refactor of the port's stand-ins may change them without changing the game).
void apply_masks(const fs::path& root, std::vector<std::uint8_t>& high, std::vector<std::uint8_t>& low) {
    std::ifstream in(root / "tools/oracle/ram_masks.tsv");
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream s(line);
        std::string a, b;
        if (!(s >> a >> b)) continue;
        const std::uint32_t start = std::stoul(a, nullptr, 16), end = std::stoul(b, nullptr, 16);
        const bool is_high = (start & 0xFFF00000u) == 0x06000000u;
        auto& data = is_high ? high : low;
        const std::uint32_t base = is_high ? 0x06000000u : 0x00200000u;
        for (std::uint32_t x = start; x < end && x - base < data.size(); ++x) data[x - base] = 0;
    }
}

// Lines "hash <event+K> <field> <region> <sha1>" for the run in `out`, or an error.
bool hashes(const Case& c, const fs::path& root, const fs::path& out, std::vector<std::string>& lines, std::string& error) {
    const auto scenes = read_log(out / "scenes.tsv"), handlers = read_log(out / "handlers.tsv");
    for (const Milestone& m : c.milestones) {
        const long long at = event_field(scenes, handlers, m.event);
        if (at < 0) {
            error = std::string("never reached ") + m.event;
            return false;
        }
        const long long field = at + m.after;
        auto high = read_file(out / ("wramh_" + std::to_string(field) + ".bin"));
        auto low = read_file(out / ("wraml_" + std::to_string(field) + ".bin"));
        if (high.size() != 0x100000 || low.size() != 0x100000) {
            error = "no dump at field " + std::to_string(field) + " (" + m.event + ")";
            return false;
        }
        apply_masks(root, high, low);
        for (const Region& r : kRegions) {
            const auto& data = r.low ? low : high;
            const std::string hex = stratos::cd::Sha1::hex_of({data.data() + r.start, r.end - r.start});
            lines.push_back("hash\t" + std::string(m.event) + "+" + std::to_string(m.after) + "\t" +
                            std::to_string(field) + "\t" + r.name + "\t" + hex);
        }
    }
    return true;
}

// 1 = failed, 0 = passed, 77 = skipped.
int run_case(const Case& c, const fs::path& root, bool write) {
    const fs::path input = root / c.input;
    if (!fs::exists(input) || (c.align && !fs::exists(root / c.align))) {
        std::printf("%s: skipped (no %s)\n", c.name, fs::exists(input) ? c.align : c.input);
        return 77;
    }
    const fs::path base = root / "local/baselines/milestones";
    const fs::path expect_path = base / (std::string(c.name) + ".tsv");
    if (!write && !fs::exists(expect_path)) {
        std::printf("%s: skipped (no %s; STRATOS_BASELINE=write stores it)\n", c.name, expect_path.string().c_str());
        return 77;
    }
    // One folder per process: builds in other worktrees run the same cases at the same time.
    const fs::path out = fs::temp_directory_path() /
                         ("stratos_milestones_" + std::to_string(_getpid()) + "_" + std::string(c.name));
    fs::remove_all(out);
    std::string events;
    for (const Milestone& m : c.milestones) events += (events.empty() ? "" : ",") + std::string(m.event) + "+" + std::to_string(m.after);
    std::string command = "\"\"" + std::string(STRATOS_EXE) + "\" run --input \"" + input.string() + "\"";
    if (c.align) command += " --input-align \"" + (root / c.align).string() + "\"";
    // STRATOS_RUN_ARGS: extra flags for every run, e.g. "--aspect 16:9" (the enhanced widescreen's capture must leave
    // the game's state as it is, D0005).
    if (const char* extra = std::getenv("STRATOS_RUN_ARGS"); extra && *extra) command += " " + std::string(extra);
    command += " --fields " + std::to_string(c.fields) + " --dump-at-event " + events + " --out \"" + out.string() +
               "\" > \"" + (out.string() + ".log") + "\" 2>&1\"";
    const int status = std::system(command.c_str());
    if (status != 0) {
        std::printf("%s: stratos run exit %d (log %s.log)\n", c.name, status, out.string().c_str());
        return 1;
    }
    std::vector<std::string> lines;
    std::string error;
    if (!hashes(c, root, out, lines, error)) {
        std::printf("%s: %s\n", c.name, error.c_str());
        return 1;
    }
    const auto scenes = read_log(out / "scenes.tsv");
    if (write) {
        fs::create_directories(base);
        std::ofstream f(expect_path);
        f << "# " << c.name << ": stratos run --input " << c.input << (c.align ? std::string(" --input-align ") + c.align : "")
          << " --fields " << c.fields << " --dump-at-event " << events << "\n";
        for (const Row& r : scenes) f << "state\t" << r.field << "\t" << r.state << "\n";
        for (const std::string& l : lines) f << l << "\n";
        std::printf("%s: stored %zu states, %zu hashes\n", c.name, scenes.size(), lines.size());
        return 0;
    }
    std::vector<Row> want_states;
    std::map<std::string, std::string> want_hash;  // "<event> <region>" -> "<field> <sha1>"
    std::ifstream in(expect_path);
    std::string line;
    while (std::getline(in, line)) {
        std::istringstream s(line);
        std::string kind;
        s >> kind;
        if (kind == "state") {
            Row r;
            s >> r.field >> r.state;
            want_states.push_back(r);
        } else if (kind == "hash") {
            std::string event, field, region, hex;
            s >> event >> field >> region >> hex;
            want_hash[event + " " + region] = field + " " + hex;
        }
    }
    int failed = 0;
    long long most_moved = 0;
    for (std::size_t i = 0; i < want_states.size() || i < scenes.size(); ++i) {
        if (i >= want_states.size() || i >= scenes.size() || want_states[i].state != scenes[i].state) {
            std::printf("%s: scene %zu is %s, expected %s\n", c.name, i, i < scenes.size() ? scenes[i].state.c_str() : "(none)",
                        i < want_states.size() ? want_states[i].state.c_str() : "(none)");
            failed = 1;
            break;
        }
        most_moved = std::max(most_moved, std::llabs(scenes[i].field - want_states[i].field));
    }
    for (const std::string& l : lines) {
        std::istringstream s(l);
        std::string kind, event, field, region, hex;
        s >> kind >> event >> field >> region >> hex;
        const auto it = want_hash.find(event + " " + region);
        if (it == want_hash.end() || it->second != field + " " + hex) {
            std::printf("%s: %s %s at field %s differs from the baseline (%s)\n", c.name, event.c_str(), region.c_str(),
                        field.c_str(), it == want_hash.end() ? "none" : it->second.c_str());
            failed = 1;
        }
    }
    std::printf("%s: %s (%zu states, scene fields moved at most %lld, %zu hashes)\n", c.name, failed ? "FAIL" : "ok",
                scenes.size(), most_moved, lines.size());
    if (!failed) {  // a failing run's folder and log are kept for the report
        std::error_code ec;
        fs::remove_all(out, ec);
        fs::remove(out.string() + ".log", ec);
    }
    return failed;
}

}  // namespace

int main(int argc, char** argv) {
    const fs::path root = STRATOS_SOURCE_DIR;
    if (!fs::exists(root / "local/Sega Rally Championship (USA).chd")) {
        std::printf("skipped: no disc image\n");
        return 77;
    }
    const std::string group = argc > 1 ? argv[1] : "menus";  // "all" runs every case
    const char* mode = std::getenv("STRATOS_BASELINE");
    const bool write = mode && std::string(mode) == "write";
    int ran = 0, failed = 0;
    for (const Case& c : cases()) {
        if (group != "all" && group != c.group) continue;
        const int r = run_case(c, root, write);
        if (r == 77) continue;
        ++ran;
        failed += r;
    }
    if (write && ran) {
        const fs::path base = root / "local/baselines/milestones";
        std::error_code ec;
        fs::copy_file(STRATOS_EXE, base / "stratos.exe", fs::copy_options::overwrite_existing, ec);
    }
    if (!ran) return 77;
    return failed ? 1 : 0;
}
