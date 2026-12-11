#include "app/autodrive.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <numbers>
#include <sstream>

#include "sat/memory.h"

namespace stratos::app {

namespace {

constexpr std::uint16_t kRight = 1u << 15, kLeft = 1u << 14, kStart = 1u << 11, kA = 1u << 10, kB = 1u << 8;
constexpr double kPi = std::numbers::pi;

double wrap(double a) {
    while (a > kPi) a -= 2 * kPi;
    while (a < -kPi) a += 2 * kPi;
    return a;
}

std::int32_t s32(sat::Memory& mem, std::uint32_t a) { return std::int32_t(mem.r32(a)); }

std::string pad_names(std::uint32_t pads) {
    static const char* names[16] = {nullptr, nullptr, nullptr, "L", "Z", "Y", "X", "R",
                                    "B",     "C",     "A",     "Start", "Up", "Down", "Left", "Right"};
    std::string out;
    for (int port = 0; port < 2; ++port) {
        const std::uint32_t bits = (pads >> (16 * port)) & 0xffff;
        for (int bit = 3; bit < 16; ++bit) {
            if (!(bits & (1u << bit))) continue;
            if (!out.empty()) out += ',';
            out += (port == 0 ? "P1_" : "P2_");
            out += names[bit];
        }
    }
    return out;
}

}  // namespace

bool AutoDrive::parse_tuning(const std::string& text, AutoDriveTuning& out, std::string& error) {
    std::stringstream items(text);
    for (std::string item; std::getline(items, item, ',');) {
        const std::size_t eq = item.find('=');
        if (eq == std::string::npos) return error = "autodrive tuning: bad item " + item, false;
        const std::string key = item.substr(0, eq);
        const double v = std::atof(item.c_str() + eq + 1);
        if (key == "ahead") out.ahead = v;
        else if (key == "aheadv") out.aheadv = v;
        else if (key == "kp") out.kp = v;
        else if (key == "kd") out.kd = v;
        else if (key == "dead") out.dead = v;
        else if (key == "lift") out.lift = v;
        else if (key == "curve") out.curve = v;
        else if (key == "turn") out.turn = v;
        else if (key == "vmax") out.vmax = v;
        else if (key == "offset") out.offset = v;
        else if (key == "hairpin") out.hairpin = v;
        else if (key == "brake") out.brake = v;
        else return error = "autodrive tuning: unknown key " + key, false;
    }
    return true;
}

std::uint16_t AutoDrive::decide(sat::Memory& mem) {
    // The race scene, or the 2-player one (0x06011108: player 1 is driven; player 2 by its own driver, else left alone).
    const std::uint32_t scene = mem.r32(0x060a001c);
    const bool race_scene = car_ == 0x060b0000u ? scene == 0x06011170u || scene == 0x06011108u : scene == 0x06011108u;
    if (!race_scene && car_ != 0x060b0000u) {
        in_race_ = false;
        return 0;
    }
    if (race_scene) {
        tap_ = 0;
        if (mem.r8(0x060aa807) != 0) return 0;  // pause or quit: never pressed by the driver
        const std::uint32_t counter = mem.r32(0x060aa168);
        if (!in_race_ || counter < counter_) {  // a new race
            in_race_ = true;
            idx_ = -1;
            have_prev_ = have_perr_ = false;
            acc_ = 0;
            line_at_ = 0;
            travel_ = 0;
            travel_at_ = -1;
            current_ = race(mem);
            counter_ = counter;
        } else if (counter != counter_) {
            counter_ = counter;
            current_ = race(mem);
        }
        return current_;
    }
    in_race_ = false;
    tap_ = (tap_ + 1) % 60;
    return tap_ < 4 ? kStart : 0;
}

std::uint16_t AutoDrive::race(sat::Memory& mem) {
    std::uint32_t line = mem.r32(0x060b02b8);
    // Time Attack has no CPU cars, so the grid start (0x0600c664) leaves the pointer 0: take the course's line from
    // the table it reads (0x0600CDB8 by the course offset 0x060AA882).
    if (line == 0) line = mem.r32(0x0600cdb8 + std::uint32_t(std::int32_t(std::int16_t(mem.r16(0x060aa882)))));
    // Read every race frame: the line can be read before the course has loaded.
    {
        for (int i = 0; i < 300; ++i) {
            lx_[i] = s32(mem, line + std::uint32_t(i) * 16) / 65536.0;
            lz_[i] = s32(mem, line + std::uint32_t(i) * 16 + 8) / 65536.0;
        }
        double sum = 0;
        for (int i = 0; i < 300; ++i) sum += std::hypot(lx_[(i + 1) % 300] - lx_[i], lz_[(i + 1) % 300] - lz_[i]);
        spacing_ = std::fmax(1.0, sum / 300);
        line_at_ = line;
    }
    const double x = s32(mem, car_ + 0x18) / 65536.0, z = s32(mem, car_ + 0x20) / 65536.0;
    // The nearest line point: near the last one, or a full search at the start and whenever that is far off (the
    // car is put on the grid after the race starts, and the line can load late).
    for (int pass = 0; pass < 2; ++pass) {
        const bool full = idx_ < 0 || pass == 1;
        int best = full ? 0 : idx_, from = full ? 0 : idx_ - 12, to = full ? 299 : idx_ + 12;
        double bd = 1e300;
        for (int d = from; d <= to; ++d) {
            const int i = ((d % 300) + 300) % 300;
            const double dx = lx_[i] - x, dz = lz_[i] - z, dd = dx * dx + dz * dz;
            if (dd < bd) bd = dd, best = i;
        }
        idx_ = best;
        if (full || bd < 40.0 * 40.0) break;
    }
    {
        // Line position with the fraction along the segment to the next point; steps of more than 20 points (the
        // grid placement, a late line) are not travel.
        const int n = (idx_ + 1) % 300;
        const double sx = lx_[n] - lx_[idx_], sz = lz_[n] - lz_[idx_], len2 = sx * sx + sz * sz;
        const double f = len2 > 0 ? std::fmax(-1.0, std::fmin(1.0, ((x - lx_[idx_]) * sx + (z - lz_[idx_]) * sz) / len2)) : 0;
        const double pos = std::fmod(idx_ + f + 300.0, 300.0);
        if (travel_at_ >= 0) {
            double d = pos - travel_at_;
            if (d > 150) d -= 300;
            if (d < -150) d += 300;
            if (std::fabs(d) < 20) travel_ += d;
        }
        travel_at_ = pos;
    }
    std::uint16_t pad = kB;
    if (have_prev_) {
        const double vx = x - px_, vz = z - pz_, speed = std::sqrt(vx * vx + vz * vz);
        // Moving, but not placed: the grid start puts the car on its slot in one step, which is no speed to steer by.
        if (speed > 1e-3 && speed < 5) {
            const int span = std::max(2, int(std::lround(t_.curve / spacing_)));
            const int a = idx_, b = (idx_ + span / 2) % 300, c = (idx_ + span) % 300;
            const double turn = std::fabs(wrap(std::atan2(lz_[c] - lz_[b], lx_[c] - lx_[b]) -
                                               std::atan2(lz_[b] - lz_[a], lx_[b] - lx_[a])));
            // hairpin: the aim comes nearer in a sharp bend, so that it is not across the bend's inside.
            const double reach = (t_.ahead + t_.aheadv * speed) / (1.0 + t_.hairpin * turn);
            const int ahead = std::max(1, int(std::lround(reach / spacing_)));
            const int target = (idx_ + ahead) % 300;
            // The aim point, moved `offset` across the line (positive to the left of its direction).
            double tx = lx_[target], tz = lz_[target];
            if (t_.offset != 0) {
                const int nx = (target + 1) % 300;
                const double dx = lx_[nx] - tx, dz = lz_[nx] - tz, len = std::hypot(dx, dz);
                if (len > 0) tx -= t_.offset * dz / len, tz += t_.offset * dx / len;
            }
            const double want = std::atan2(tz - z, tx - x);
            const double have = kPi / 2 + s32(mem, car_ + 0x10) / 65536.0;
            const double err = wrap(want - have);
            if (turn > t_.turn && speed > t_.vmax) pad = 0;
            // brake: above this speed a sharp bend brakes (A) as well.
            if (t_.brake > 0 && turn > t_.turn && speed > t_.brake) pad = kA;
            // A PD term turned into a duty cycle (sigma-delta): steering in proportion, not bang-bang.
            double u = t_.kp * err + t_.kd * (err - (have_perr_ ? perr_ : err));
            u = std::fmax(-1.0, std::fmin(1.0, u));
            if (std::fabs(err) < t_.dead) u = 0;
            acc_ += u;
            if (acc_ > 0.5) {
                pad |= kLeft;
                acc_ -= 1;
            } else if (acc_ < -0.5) {
                pad |= kRight;
                acc_ += 1;
            }
            if (std::fabs(err) > t_.lift) pad &= std::uint16_t(~kB);
            perr_ = err;
            have_perr_ = true;
        }
    }
    px_ = x, pz_ = z;
    have_prev_ = true;
    return pad;
}

void AutoDrive::record(std::uint64_t field, std::uint16_t pad1, std::uint16_t pad2) {
    const std::uint32_t both = std::uint32_t(pad1) | std::uint32_t(pad2) << 16;
    if (both) recorded_[field] = both;
    if (field > last_field_) last_field_ = field;
}

bool AutoDrive::write(const std::string& path, std::string& error) const {
    std::ofstream out(path);
    if (!out) return error = "cannot write " + path, false;
    out << "# Recorded by stratos run --autodrive (src/app/autodrive.cpp), in port fields: one line per run of\n"
           "# fields with the same pads. Oracle: run_trace.ps1 -InputFile <this> -AlignPort <the port run's --out>.\n";
    for (auto it = recorded_.begin(); it != recorded_.end();) {
        const std::uint64_t first = it->first;
        const std::uint32_t pads = it->second;
        std::uint64_t last = first;
        auto next = std::next(it);
        while (next != recorded_.end() && next->first == last + 1 && next->second == pads) last = next->first, ++next;
        if (last == first) out << first << ' ' << pad_names(pads) << '\n';
        else out << first << '-' << last << ' ' << pad_names(pads) << '\n';
        it = next;
    }
    return bool(out);
}

}  // namespace stratos::app
