// Sound output for stratos play, through XAudio2. CD-DA: the audio sectors under the CD drive's position
// (sat::Machine::cd), read from the owner's disc image as the drive advances, at the level and pan the sound
// driver set (EFSDL/EFPAN of the CD-DA inputs) and its master volume. The sound driver's own output
// (sat::Machine::sound) on a second voice.
#pragma once

#include <memory>
#include <string>

#include "cd/chd_disc.h"
#include "sat/machine.h"

namespace stratos::app {

class HostAudio {
public:
    virtual ~HostAudio() = default;
    // Null with `error` set when there is no audio device; the game then runs silent.
    static std::unique_ptr<HostAudio> create(cd::ChdDisc& disc, std::string& error);
    // Once per field: queue the CD-DA the drive plays next (or stop after a pause or a seek) and the samples the
    // sound driver rendered.
    virtual void field(sat::Machine& m) = 0;
    // The settings menu's hold (D0006): the voices stop where they are (what is queued stays) and start again on
    // release; no field runs in between.
    virtual void hold(bool on) = 0;
    // The playback rate of both voices as a ratio to their own (D0005 "CRT beam, integer lock", worker AT): both are fed
    // per field (the driver's samples of the field, and the CD-DA under the drive, which advances per field), so when
    // the beam's locked fields run faster than 59.94 a second both play that much faster (and higher) to keep their
    // queues level. 1 otherwise. Set rarely: each call is an audible pitch step.
    virtual void set_rate(double ratio) = 0;
    // The queues and what went wrong, for the beam's exit line (the guard: the queued depth must not drift).
    struct Stats {
        std::uint32_t driver_queued = 0;  // driver buffers queued after the last field's submit (a field each)
        std::uint32_t cd_queued = 0;      // CD-DA sectors queued after the last field
        std::uint64_t driver_dropped = 0; // driver buffers dropped because the queue was full (XAudio2 behind)
        std::uint64_t driver_empty = 0;   // fields whose submit found the driver queue empty (an underrun before it)
        std::uint64_t cd_resyncs = 0;     // CD-DA queues flushed while playing (a seek, or the queue too far behind)
    };
    virtual Stats stats() const = 0;
};

}  // namespace stratos::app
