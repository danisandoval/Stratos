// The presenter of the windowed run (D0004 decision 4): it runs inside sat::Machine::on_field, the game's frame wait,
// so there is no game thread. Each field: window events, the field's sound, one picture (the VDP2 display over the
// VDP1 framebuffer it shows) presented at the output size and aspect, the pads for the next field, then the wait for
// the field's deadline (src/host/field_pacer.h). One picture per field for now; N pictures per field (interpolated
// high rates) come after 1.0.
#pragma once

#include <array>
#include <chrono>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "app/host_audio.h"
#include "app/host_window.h"
#include "app/settings_menu.h"
#include "gfx/renderer.h"
#include "gfx/vdp1_list.h"
#include "host/beam_clock.h"
#include "host/field_pacer.h"
#include "host/frame_log.h"
#include "sat/machine.h"

namespace stratos::app {

// The VDP1 framebuffer the VDP2 shows, drawn by the renderer from the snapshot the VDP1 device took when drawing
// started; redrawn only after a frame change. Null when nothing has been drawn yet.
struct SpriteLayer {
    std::vector<std::uint16_t> fb;
    std::uint64_t drawn_for = ~0ull;
    bool ok = false;
    const std::uint16_t* get(sat::Machine& m, gfx::Renderer& renderer);
};

// The picture of the field that has just run (decision 0002, "Presentation phase"), for `run`'s frames and `play`'s
// presenter alike: the VDP2 state latched at the field's vblank-out (sat::Machine::display) over the VDP1
// framebuffer that the frame change at the same vblank-out made the shown one.
gfx::Vdp2View field_picture(sat::Machine& m, SpriteLayer& sprites, gfx::Renderer* renderer);

// The VDP1 snapshot the shown framebuffer was drawn from and its frame-change count (the key of the scaled sprite
// layer, D0005); false when nothing has been drawn yet.
bool shown_vdp1(sat::Machine& m, gfx::Vdp1View& vdp1, std::uint64_t& key);

// The renderer's view of one of the beam clock's refreshes (`play` and `run --crt-phases`).
gfx::BeamRefresh beam_refresh(const host::BeamClock::Refresh& r);

class Presenter {
public:
    // `audio` may be null (no sound device). `aspect`: gfx::Output::aspect. `log` (may be null) gets one row per
    // field (src/host/frame_log.h). `resolution`: gfx::kResolutionOriginal (the 1.0 path), Nx or window (D0005).
    // With resolution = original the picture is the Saturn's 4:3 one whatever `aspect` and `hud` say (owner,
    // 2026-12-03). Otherwise an aspect wider than 4:3 (or fill on a wider window) widens 3D scenes (D0005, Hor+) with
    // the HUD by `hud` (host::Settings::hud); 2D screens are shown 4:3.
    // `display` (D0005): sharp or crt, passed to the renderer; with `crt_beam` the beam simulation is tried (one present
    // a display refresh, Nf = T_field / T_refresh a field) and falls back to off, said once, on a display that cannot
    // take it.
    //
    // The beam simulation (D0005 "CRT beam, rework", worker AR 2026-12-04, after the beam plan's measurements): the display
    // is the only clock. One vsynced present a refresh, back to back (2 buffers, latency 1): each present waits on the
    // swap chain's frame-latency wait (Renderer::wait_refresh), whose return, when it blocks, is the flip of the present
    // before. No wall-clock deadline, no DWM grid, no DXGI frame statistics (in full screen with variable refresh they are
    // stale or lagging; measured). host::BeamClock starts a field every Nf refreshes (fields stay 59.94 a second on
    // average: sound and the CD unchanged). Refresh period: the median of single-refresh flip spacings (the miss test) and,
    // for Nf, the slope over about 10 s of flips. A blocking wait more than 1.5 T after the last flip, beyond the presents
    // queued since, is m missed refreshes: they join the next refresh's span (its light shows the whole gap) and the clock
    // stays true; a gap over 100 ms (a stall) restarts the field at the next refresh. Start check over the first 120
    // single-refresh spacings: within 0.5% of the display mode's period and Nf >= 1.9, else off (said once; also if no
    // spacing is seen by field 600). Missed refreshes over the beam's fields 601-1200 (stalls of over a field aside) above
    // 2% turn it off. A field with no blocking wait (a hidden window, vsync forced off) sleeps out its 1001/60 ms, so the
    // game never runs fast. The exit line prints the measured rate, refreshes, misses, stalls, 5-refresh fields, and
    // after field 600 the fields a second and the flip spacing.
    // The integer lock (D0005 "CRT beam, integer lock", worker AT 2026-12-06): at the start check, when Nf is within 0.3%
    // of a whole N (4 at 240 Hz, 2 at 120 Hz), each field is exactly N refreshes (phases whole: the band's edges stand
    // still), the game runs at refresh / N and both sound voices are pitched to match; else the fractional clock above,
    // said once (144 Hz: Nf 2.40; 165 Hz: 2.75). The settings menu's close starts the next field at phase 0.
    //
    // The steady present (D0005, worker AQ 2026-12-04): each field's picture is drawn as soon as the field has run, then
    // handed to the display at a fixed time after the field's deadline (kPresentOffsetNs; a high-resolution sleep, then
    // a short spin), so pictures reach the display 1001/60 ms apart to within a few microseconds whatever the game's and
    // the renderer's work took. The presenter's thread runs at SDL's high priority (its sleeps otherwise overshoot by a
    // millisecond or more on 4-6% of fields). STRATOS_PRESENT=asap (a developer's comparison) presents at once as
    // before; STRATOS_PRESENT_OFFSET_US, STRATOS_PRESENT_SPIN_US, STRATOS_PRESENT_PRIORITY=0 for measurements.
    Presenter(HostWindow& window, gfx::Renderer& renderer, HostAudio* audio, double aspect, host::FrameLog* log,
              int resolution = gfx::kResolutionOriginal, int hud = 0, int renderer_kind = 1,
              const gfx::Display& display = {}, bool crt_beam = false);
    ~Presenter();
    Presenter(const Presenter&) = delete;
    Presenter& operator=(const Presenter&) = delete;

    // The on_field hook: throws sat::Machine::StopRun once the window is closed.
    void field(sat::Machine& m);

    // The settings menu (D0006): F1 or a pad's Back opens it after any field's picture (and by itself once at the first
    // field when menu->wants_first_open()). While it is open the presenter holds: on_field does not return, so no field
    // runs; the sound is stopped; the last picture is shown again, darkened, with the menu over it. On close the field
    // clock starts again from then (no catch-up) and keys still held reach the game only once released. `start`: the
    // values the run started with; `start_again`: starts Stratos again (the menu's RESTART), then the run ends.
    // Developer's shots: with `shot_field` the menu opens at that field with selectable row `shot_row`, its picture is
    // written to `shot_path` (PPM) and the run ends.
    void set_settings_menu(SettingsMenu* menu, const host::Settings& start, std::function<bool()> start_again,
                           std::uint64_t shot_field = 0, std::string shot_path = {}, int shot_row = 0);

private:
    void hold(sat::Machine& m, bool first_start);
    // The menu's live changes (host/settings_rows.h, SettingWhen::Now): the display, the texture filter, the aspect and
    // HUD, the resolution between enhanced ones, the window. The rest waits for a restart.
    void apply_live(const host::Settings& s);
    SettingsMenu* menu_ = nullptr;
    host::Settings menu_start_, menu_now_;
    std::function<bool()> start_again_;
    std::uint64_t shot_field_ = 0;
    std::string shot_path_;
    int shot_row_ = 0;
    bool first_open_checked_ = false;
    std::array<std::uint16_t, 2> pad_latch_{};  // keys held when the menu closed: not passed on until released

    using Clock = std::chrono::steady_clock;
    std::int64_t now_ns() const;
    // Waits until `target_ns` (presenter clock): the host's sleep to kSpinNs before it, then a spin. Returns the spin.
    std::int64_t wait_until(std::int64_t target_ns);
    // The beam simulation: the wait before a refresh's present (flip, misses, stalls, the period); the end of a field
    // (start check, the 2% rule, statistics); turning it off (said once).
    void beam_wait(host::FrameLogRecord& row);
    void beam_field_end(host::FrameLogRecord& row);
    void beam_off(const char* why);
    double beam_period_ns() const;  // the period for the miss test: the median spacing, else the mode's
    void set_audio_ratio(double ratio);  // the voices' rate, clamped to the lock's bound

    // After the deadline (D0005, measured at 4K 240 Hz with the thread's priority raised: the picture is ready 1.4 ms
    // after the deadline at the median, 4.1 ms p99, 6.2 ms p99.9; 6 ms missed 3 fields of 2800).
    static constexpr std::int64_t kPresentOffsetNs = 6'000'000;
    // The sleep stops this short of the target and spins the rest (measured: 0.21 ms median, 0.48 ms p99 of spin a
    // field, the present within 0.01 ms of its time; STRATOS_PRESENT_SPIN_US to compare).
    static constexpr std::int64_t kSpinNs = 500'000;
    static constexpr double kFieldNs = 50'050'000.0 / 3.0;  // 1001/60 ms
    bool steady_ = true;
    std::int64_t spin_ns_ = kSpinNs;
    std::int64_t present_offset_ns_ = kPresentOffsetNs;
    std::int64_t field_deadline_ns_ = -1;  // the deadline the current field started at
    gfx::Display display_;
    // The beam simulation (see the constructor's comment).
    bool beam_asked_ = false, beam_ = false, beam_checked_ = false;
    host::BeamClock clock_;
    double mode_period_ns_ = 0;            // from the display mode (SDL), 0 when unknown
    std::vector<std::int64_t> steps_;      // the last 240 single-refresh flip spacings (ns)
    std::size_t step_at_ = 0;
    std::uint64_t step_count_ = 0;
    double median_ns_ = 0;                 // their median, refreshed every 60
    std::int64_t epoch_ns_ = 0;            // epoch_ on steady_clock's own timeline (the waits' returns)
    std::uint64_t queued_ = 0;             // presents queued
    std::int64_t last_flip_ns_ = -1;       // the last flip seen (a blocking wait's return), presenter clock
    std::uint64_t last_flip_q_ = 0;        // presents queued at that flip (the flip was the last of them)
    double refresh_index_ = 0;             // display refreshes at the last flip (presents and misses)
    std::int64_t anchor_ns_ = -1;          // the slope's start: a flip and its refresh index
    double anchor_index_ = 0, slope_ns_ = 0;
    std::uint64_t beam_fields_ = 0, stalls_ = 0;
    std::uint64_t rule_refreshes_ = 0, rule_missed_ = 0;  // the 2% rule's window (beam fields 601-1200)
    bool field_blocked_ = false;           // a blocking wait in the current field
    std::int64_t field_wait_ns_ = 0;       // time blocked in the current field's waits
    std::int64_t refresh0_ns_ = -1;        // the current field's refresh-0 wait return
    // After field 600 (the exit line): single-refresh spacings, flips and misses, fields and their time, 5-refresh fields.
    std::vector<std::int64_t> late_steps_;
    std::uint64_t late_flips_ = 0, late_missed_ = 0, late_fields_ = 0, late_long_from_ = 0;
    std::int64_t late_first_ns_ = -1, late_last_ns_ = -1;
    bool late_started_ = false;
    // The integer lock (D0005 "CRT beam, integer lock", worker AT 2026-12-06; owner rule in CLAUDE.md, CRT display mode):
    // with Nf within kLockBound of a whole N >= 2 at the start check, each field is exactly N refreshes (the game runs at
    // refresh / N) and both sound voices play at the fields' rate / 59.94 (clamped to the same bound): first from the
    // start check's median, then once from the fields a second measured over kRateFields fields from the beam's field
    // 600 on (a stretch with no stall, menu or late start). Else the fractional clock, with the reason said once.
    static constexpr double kLockBound = 0.003;
    static constexpr std::uint64_t kRateFields = 1200;
    int lock_n_ = 0;                       // locked: refreshes a field; 0: the fractional clock
    int output_hdr_ = -1;                  // at the start check: Renderer::output_hdr (1 HDR, said once)
    std::string lock_why_;                 // why not locked (the start line's reason)
    double audio_ratio_ = 1.0;
    std::int64_t rate_anchor_ns_ = -1;     // the sound rate's window: its first flip, beam field and late starts
    std::uint64_t rate_anchor_fields_ = 0, rate_late_starts_ = 0, rate_restarts_ = 0;
    std::uint64_t rate_field_ = 0;         // the field the measured rate was set at (0: not yet)
    double rate_fields_hz_ = 0;            // that measurement
    double rate_refresh_hz_ = 0;           // the refreshes a second (misses counted) over the same window
    double rate_anchor_index_ = 0;         // refresh_index_ at the window's start
    std::uint64_t field_now_ = 0;          // the field being presented
    std::uint64_t off_field_ = 0;          // the field the beam turned off at (0: it did not)
    HostAudio::Stats rate_audio_;          // the sound's queues at that field (the exit line compares)
    // The miss rule's episodes (C): each gap found (its field, the refreshes missed, a stall), the first kEpisodesShown
    // kept for the exit line.
    struct Episode {
        std::uint64_t field = 0;
        int missed = 0;
        bool stall = false;
    };
    static constexpr std::size_t kEpisodesShown = 32;
    std::vector<Episode> episodes_;
    std::uint64_t episodes_total_ = 0;
    void add_episode(std::uint64_t field, int missed, bool stall);
    // The clock's next refresh, noted in the field's frame log row (its first phase, its largest span).
    host::BeamClock::Refresh take_refresh(host::FrameLogRecord& row);

    HostWindow& window_;
    gfx::Renderer& renderer_;
    HostAudio* audio_;
    double aspect_;
    int resolution_;
    int hud_ = 0;
    int renderer_kind_ = 1;  // host::Settings::renderer: 1 modern, 0 saturn (D0005 decision 8)
    std::vector<double> gpu_ms_;  // with a frame log: each scaled picture's GPU time (printed at the end)
    // STRATOS_GPU_FROM=<field> (a developer's measure): the GPU times from that field on, printed apart.
    std::uint64_t gpu_from_ = 0;
    std::vector<double> gpu_from_ms_;
    std::vector<std::uint64_t> gpu_slow_;  // fields whose picture took over 5 ms on the GPU (the first 64)
    int last_width_ = 0, last_height_ = 0;  // the output's size in pixels at the last field (printed with the GPU time)
    gfx::Vdp1Wide wide_;
    // What wide_ was built for: the shown list's key, margin, display width, the VDP2 HUD's pieces; with the same,
    // the next field reuses it (the game draws a new list every other field).
    struct {
        bool valid = false, wide = false;
        std::uint64_t key = 0;
        int margin = 0, w = 0, h = 0;
        std::vector<std::array<int, 4>> cells;
    } wide_built_;
    SpriteLayer sprites_;
    bool reported_ = false;
    Clock::time_point epoch_;
    host::FieldPacer pacer_;
    host::FrameLog* log_;
    std::int64_t last_return_ns_ = -1, last_wake_ns_ = -1;
};

}  // namespace stratos::app
