#include "app/search.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <memory>
#include <random>
#include <set>
#include <sstream>

#include "app/autodrive.h"
#include "app/input_script.h"
#include "game/game.h"
#include "game/lib.h"
#include "game/quirks.h"
#include "sat/machine.h"
#include "sat/snapshot.h"

namespace stratos::app {

namespace {

constexpr std::uint32_t kScene = 0x060a001c, kRaceScene = 0x06011170, kMode = 0x060aa807, kCounter = 0x060aa168;
constexpr std::uint32_t kPlayer = 0x060b0000;

std::string tuning_text(const AutoDriveTuning& t) {
    char buf[200];
    std::snprintf(buf, sizeof buf, "ahead=%g,aheadv=%g,kp=%g,kd=%g,dead=%g,lift=%g,curve=%g,turn=%g,vmax=%g,offset=%g",
                  t.ahead, t.aheadv, t.kp, t.kd, t.dead, t.lift, t.curve, t.turn, t.vmax, t.offset);
    return buf;
}

// A variation of `base`: each value scaled (or shifted) with probability one half, within sane bounds.
AutoDriveTuning vary(const AutoDriveTuning& base, std::mt19937& rng) {
    std::uniform_real_distribution<double> u(0, 1);
    auto scale = [&](double v, double lo, double hi) {
        if (u(rng) < 0.5) return v;
        return std::clamp(v * std::exp((u(rng) * 2 - 1) * 0.6), lo, hi);
    };
    AutoDriveTuning t = base;
    t.ahead = scale(base.ahead, 8, 120);
    t.aheadv = scale(base.aheadv, 0, 60);
    t.kp = scale(base.kp, 2, 30);
    t.kd = scale(base.kd, 0, 6);
    t.turn = scale(base.turn, 0.3, 2.0);
    t.vmax = u(rng) < 0.15 ? 9.0 : scale(base.vmax, 0.8, 3.0);
    t.lift = scale(base.lift, 0.3, 3.0);
    if (u(rng) < 0.5) t.offset = (u(rng) * 2 - 1) * 12;
    return t;
}

// Race tracking the search restores with each snapshot.
struct Track {
    int race = 0;          // races entered so far (1 = the first)
    bool in_race = false;  // the race scene was running at the last field
};

}  // namespace

int search(cd::ChdDisc& disc, const cd::Iso9660& iso, const std::vector<std::string>& args, const std::string& saveram_default) {
    std::string out_path, log_path, saveram = saveram_default;
    std::uint64_t max_fields = 0;
    int seg = 60, look = 150, cands = 12;
    unsigned seed = 1;
    std::set<int> races;
    AutoDriveTuning base;
    InputScript prefix;
    std::int64_t prefix_end = -1;
    std::uint64_t tick_at = 0;  // --tick-at F,T (0: none); the tick is host state, so a restore keeps it
    int tick_at_value = 30;
    auto& m = sat::machine();
    for (std::size_t i = 1; i < args.size(); ++i) {
        const std::string& a = args[i];
        const bool has = i + 1 < args.size();
        std::string error;
        if (a == "--out" && has) out_path = args[++i];
        else if (a == "--log" && has) log_path = args[++i];
        else if (a == "--fields" && has) max_fields = std::stoull(args[++i]);
        else if (a == "--seg" && has) seg = std::stoi(args[++i]);
        else if (a == "--look" && has) look = std::stoi(args[++i]);
        else if (a == "--cands" && has) cands = std::max(1, std::stoi(args[++i]));
        else if (a == "--seed" && has) seed = unsigned(std::stoul(args[++i]));
        else if (a == "--saveram" && has) saveram = args[++i];
        else if (a == "--races" && has) {
            std::stringstream items(args[++i]);
            for (std::string item; std::getline(items, item, ',');) races.insert(std::stoi(item));
        } else if (a == "--tuning" && has) {
            if (!AutoDrive::parse_tuning(args[++i], base, error)) return std::fprintf(stderr, "search: %s\n", error.c_str()), 1;
        } else if (a == "--prefix" && has) {  // pads (port fields) to replay before the driver takes over
            if (!load_input_script(args[++i], prefix, error)) return std::fprintf(stderr, "search: %s\n", error.c_str()), 1;
            if (!prefix.frames.empty()) prefix_end = std::int64_t(prefix.frames.rbegin()->first);
        } else if (a == "--prefix-end" && has) {  // the last prefix field (default: its last pressed field)
            prefix_end = std::stoll(args[++i]);
        } else if (a == "--tick-at" && has) {  // D0007: the tick T from field F (as `run --tick-at F,T`)
            std::stringstream items(args[++i]);
            std::string f, t;
            std::getline(items, f, ',');
            std::getline(items, t, ',');
            tick_at = std::stoull(f);
            tick_at_value = std::stoi(t) == 60 ? 60 : 30;
        } else if (a == "--quirks" && has) {
            if (!game::load_stack_quirks(args[++i], error)) return std::fprintf(stderr, "search: %s\n", error.c_str()), 1;
        } else {
            std::fputs("usage: stratos search --out OUT.inp [--races 1,2,3] [--fields N] [--seg S] [--look L] [--cands K]\n"
                       "       [--seed N] [--tuning k=v,...] [--prefix IN.inp [--prefix-end F]] [--quirks FILE] [--log FILE]\n"
                       "       [--tick-at F,T]\n",
                       stderr);
            return 2;
        }
    }
    if (out_path.empty()) return std::fputs("search: --out is required\n", stderr), 2;
    if (log_path.empty()) log_path = out_path + ".log";
    if (std::string error; !game::bup_load_image(saveram, error)) return std::fprintf(stderr, "search: %s\n", error.c_str()), 1;
    std::ofstream log(log_path);

    AutoDrive driver(base);
    Track track;
    sat::add_state_value("search driver", driver);
    sat::add_state_value("search track", track);

    enum class Mode { drive, candidate, commit } mode = Mode::drive;
    std::shared_ptr<const sat::Snapshot> start;  // the segment's start
    std::vector<AutoDriveTuning> tunings;
    std::vector<double> scores;
    std::size_t cand = 0, best = 0;
    std::uint32_t seg_start = 0, seg_end = 0, look_end = 0, seg_next = 0;
    std::uint64_t segments = 0, branches = 0;
    std::string last_fatal;

    auto race_state = [&](sat::Machine& mm) { return std::int8_t(mm.mem.r8(kPlayer + 245)); };
    auto counter_of = [&](sat::Machine& mm) { return mm.mem.r32(kCounter); };
    // Pads for the field about to run, recorded.
    auto drive = [&](sat::Machine& mm) {
        if (std::int64_t(mm.field) <= prefix_end) {
            mm.pad = prefix.at(mm.field);
            driver.decide(mm.mem);  // keeps the driver's own state going
        } else {
            mm.pad = {driver.decide(mm.mem), 0};
        }
        driver.record(mm.field, mm.pad[0], mm.pad[1]);
    };
    auto write = [&] {
        std::string error;
        if (!driver.write(out_path, error)) std::fprintf(stderr, "search: %s\n", error.c_str());
    };
    auto score_now = [&](sat::Machine& mm) {
        const std::int8_t s = race_state(mm);
        if (s == 10) return -1e12;
        if (s == 8) return 1e9 - double(counter_of(mm));
        return driver.travel();
    };
    // Ends the candidate with `score` and goes to the next one, or to the commit of the best.
    auto next_branch = [&](double score) -> std::shared_ptr<const sat::Snapshot> {
        scores.push_back(score);
        ++branches;
        if (++cand < tunings.size()) return start;
        best = std::size_t(std::max_element(scores.begin(), scores.end()) - scores.begin());
        char line[400];
        std::snprintf(line, sizeof line, "race %d seg %u-%u: best %zu score %.2f (base %.2f) place %d field %llu %s%s\n",
                      track.race, seg_start, seg_end, best, scores[best], scores[0], int(m.mem.r8(kPlayer + 182)),
                      static_cast<unsigned long long>(start->field), tuning_text(tunings[best]).c_str(),
                      last_fatal.empty() ? "" : (" [" + last_fatal + "]").c_str());
        std::fputs(line, stdout);
        log << line;
        log.flush();
        last_fatal.clear();
        mode = Mode::commit;
        return start;
    };

    m.on_restore = [&](sat::Machine& mm) {
        driver.set_tuning(mode == Mode::candidate ? tunings[cand] : tunings[best]);
        drive(mm);
    };
    sat::fatal_throws = true;
    m.on_fatal = [&](const std::string& message) -> std::shared_ptr<const sat::Snapshot> {
        if (mode != Mode::candidate) {
            std::fprintf(stderr, "search: %s (field %llu)\n", message.c_str(), static_cast<unsigned long long>(m.field));
            log << "stopped: " << message << '\n';
            return nullptr;
        }
        last_fatal = message;
        return next_branch(-1e15);
    };

    m.on_field = [&](sat::Machine& mm) {
        if (tick_at != 0 && mm.field == tick_at) mm.rate.tick = std::uint8_t(tick_at_value);
        const bool race_scene = mm.mem.r32(kScene) == kRaceScene;
        if (race_scene && !track.in_race) {
            ++track.race;
            seg_next = 0;
        }
        track.in_race = race_scene;
        const bool point = race_scene && game::at_frame_point(mm);
        const std::uint32_t counter = counter_of(mm);
        if (mode == Mode::candidate) {
            const std::int8_t s = race_state(mm);
            if (!race_scene || s == 8 || s == 10 || (point && counter >= look_end))
                throw sat::RestoreRun{next_branch(score_now(mm))};
            if (counter >= seg_end) driver.set_tuning(base);
        } else if (mode == Mode::commit && counter >= seg_end) {
            driver.set_tuning(base);  // where the candidate changed too
        }
        if (mode == Mode::commit && point && counter >= seg_end) {
            mode = Mode::drive;
            seg_next = seg_end;
            ++segments;
            if (segments % 5 == 0) write();
        }
        if (mode == Mode::drive) {
            if (max_fields && mm.field >= max_fields) throw sat::Machine::StopRun{};
            if (point && races.count(track.race) && std::int64_t(mm.field) > prefix_end && mm.mem.r8(kMode) == 0 &&
                race_state(mm) == 6 && counter >= seg_next) {
                start = std::make_shared<const sat::Snapshot>(sat::save_snapshot(mm));
                std::mt19937 rng(seed * 7919u + unsigned(track.race) * 104729u + counter);
                tunings.assign(1, base);
                while (tunings.size() < std::size_t(cands)) tunings.push_back(vary(base, rng));
                scores.clear();
                cand = 0;
                seg_start = counter;
                seg_end = counter + std::uint32_t(seg);
                look_end = counter + std::uint32_t(std::max(seg, look));
                mode = Mode::candidate;
                driver.set_tuning(tunings[0]);
            }
        }
        drive(mm);
    };

    std::string error;
    const bool ok = game::run_game(m, disc, iso, error);
    write();
    std::printf("search: stopped at field %llu; %llu segments, %llu branches\n", static_cast<unsigned long long>(m.field),
                static_cast<unsigned long long>(segments), static_cast<unsigned long long>(branches));
    if (!ok) return std::fprintf(stderr, "search: %s\n", error.c_str()), 1;
    return 0;
}

}  // namespace stratos::app
