// A driver for headless runs (stratos run --autodrive OUT.inp): it plays on from where the scripted input ends and
// records every pad state of the run, scripted or its own, as an input script in port fields. The port's car
// physics equal the oracle's, so the recording replays in the oracle (tools/oracle/run_trace.ps1 -InputFile ...
// -AlignPort <the port run's folder>, which lines port fields up with oracle frames by game events).
//
// In a race (scene 0x06011170, mode 0, or the 2-player race 0x06011108: player 1, and player 2 with a second driver, drive_player2) it holds the accelerator (B) and steers by pure pursuit towards the CPU
// cars' course line (pointer 0x060B02B8: 300 points of 16 bytes, X +0, Y +4, Z +8) a few points ahead of the
// player car (0x060B0000: X +24, Z +32, yaw +16 in 16.16 radians, 0 along +Z, positive towards -X); it lifts off
// before sharp bends at speed. It decides once per race frame (when the frame counter 0x060AA168 changes), so a
// race frame sees one pad state however many fields it takes. Elsewhere it taps Start (4 fields in 60).
#pragma once

#include <cstdint>
#include <map>
#include <string>

namespace stratos::sat {
class Memory;
}

namespace stratos::app {

struct AutoDriveTuning {
    double ahead = 84;     // distance (course units) ahead of the nearest line point to aim at
    double aheadv = 0;     // plus this times the speed (course units per race frame)
    double kp = 1.5;       // steering: proportional gain on the heading error (radians)
    double kd = 2.0;       // and on its change per race frame
    double dead = 0.03;    // heading error ignored (radians)
    double lift = 1.0;     // heading error above which the accelerator is released
    double curve = 126;    // distance over which a bend ahead is measured
    double turn = 0.6;     // bend (radians over `curve`) that is sharp
    double vmax = 1.3;     // speed (course units per race frame; 1.6 is about 104 mph) above which a sharp bend lifts
    double offset = 0;     // aim this far across the line (course units; which side is left depends on the axes)
    double hairpin = 0;    // the aim distance over 1 + hairpin x the bend ahead (0: off), so a hairpin's aim is not
                           // across its inside (D0007's lap runs, tools/port/rate_laps.ps1)
    double brake = 0;      // speed above which a sharp bend brakes (A) instead of only lifting (0: never brakes)
};

class AutoDrive {
public:
    explicit AutoDrive(AutoDriveTuning tuning = {}) : t_(tuning) {}
    // Player 2's driver (run --autodrive-p2): it steers car 1 (0x060B0600) in the 2-player race and presses nothing
    // elsewhere, so player 1's driver alone answers the screens.
    void drive_player2() { car_ = 0x060b0600; }
    // Reads "key=value" pairs separated by commas (ahead=6,kp=1.0,...); false on an unknown key.
    static bool parse_tuning(const std::string& text, AutoDriveTuning& out, std::string& error);

    // The pad of port 1 for the field about to run (sat::Machine::pad bits).
    std::uint16_t decide(sat::Memory& mem);
    // Records the pads used at `field` (both ports).
    void record(std::uint64_t field, std::uint16_t pad1, std::uint16_t pad2);
    // Writes the recording as an input script; false on a write error.
    bool write(const std::string& path, std::string& error) const;

    // The tuning in use (a search changes it per race segment: app/search.cpp).
    const AutoDriveTuning& tuning() const { return t_; }
    void set_tuning(const AutoDriveTuning& t) { t_ = t; }
    // Distance travelled along the course line in this race, in line points (300 a lap), as of the last race frame.
    double travel() const { return travel_; }

private:
    std::uint16_t race(sat::Memory& mem);

    AutoDriveTuning t_;
    std::uint32_t car_ = 0x060b0000;  // the car driven: player 1's, or player 2's (drive_player2)
    std::map<std::uint64_t, std::uint32_t> recorded_;  // field -> pad1 | pad2 << 16 (non-zero only)
    std::uint64_t last_field_ = 0;
    // Race state.
    bool in_race_ = false;
    std::uint32_t counter_ = 0;
    std::uint16_t current_ = 0;
    int idx_ = -1;
    bool have_prev_ = false;
    double px_ = 0, pz_ = 0;
    double acc_ = 0, perr_ = 0;
    bool have_perr_ = false;
    std::uint32_t line_at_ = 0;
    double lx_[300]{}, lz_[300]{};
    double spacing_ = 10;  // mean distance between line points (about 10.5 on the Desert, 14 in the Forest)
    int tap_ = 0;
    double travel_ = 0;     // unwrapped line position (points), fractional
    double travel_at_ = -1; // the wrapped position it was last updated from (-1: not yet in this race)
};

}  // namespace stratos::app
