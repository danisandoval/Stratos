#include "game/game.h"

#include "game/functions.h"
#include "game/lib.h"
#include "game/quirks.h"
#include "sat/snapshot.h"
#include "sat/bios.h"
#include "sat/devices.h"

namespace stratos::game {

void fill_toc(sat::Machine::CdDrive& cd, const cd::ChdDisc& disc) {
    std::uint32_t fad = 150;
    for (const cd::Track& t : disc.tracks()) {
        if (t.number <= 0 || std::size_t(t.number) >= cd.toc.size()) continue;
        const std::uint32_t start = fad + t.pregap;
        const std::uint32_t end = start + (t.frames - t.stored_pregap());
        cd.toc[std::size_t(t.number)] = {start, end};
        fad = end;
    }
}

bool run_game(sat::Machine& m, cd::ChdDisc& disc, const cd::Iso9660& fs, std::string& error) {
    sat::map_default_devices(m.mem);
    fill_toc(m.cd, disc);
    sat::BootInfo info;
    if (!sat::boot_load(m, disc, fs, info, error)) return false;
    if (info.first_read_address != 0x06004000 || info.first_file != "0RALLY.DAT") {
        error = "unexpected first program " + info.first_file + " (this port is for Sega Rally Championship USA)";
        return false;
    }
    register_ported(m);
    register_slave_jobs(m);
    gfs_attach(disc, fs);
    gfs_state_part();
    bup_state_part();
    per_state_part();
    quirks_state_part();
    std::shared_ptr<const sat::Snapshot> resume;
    for (;;) {
        try {
            if (!resume) {
                f_06004000();
            } else {
                if (resume->frame_point != 0x06011170) sat::fatal("snapshot: not taken at a frame point");
                resume.reset();
                resume_race_scene();
                main_loop_resume();
            }
            return true;
        } catch (const sat::Machine::StopRun&) {
            return true;
        } catch (const sat::RestoreRun& r) {
            // The native stack has unwound: load the snapshot and re-enter the loop it was taken in.
            resume = r.snap;
        } catch (const sat::FatalError& e) {
            // Only thrown while sat::fatal_throws is set: the host drops the branch and names a snapshot to go on from.
            if (!m.on_fatal) throw;
            resume = m.on_fatal(e.message);
            if (!resume) return true;
        }
        sat::load_snapshot(m, *resume);
        if (m.on_restore) m.on_restore(m);
    }
}

bool at_frame_point(sat::Machine& m) { return m.frame_point != 0 && m.mem.r8(0x060aa800) == 0; }

}  // namespace stratos::game
