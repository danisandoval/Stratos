#include "app/presenter.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <thread>

#include <windows.h>
#include <timeapi.h>
#if defined(_M_X64) || defined(_M_IX86)
#include <immintrin.h>  // _mm_pause (the steady present's spin)
#endif

#include "app/widescreen.h"
#include "game/wide.h"
#include "sat/devices.h"

namespace stratos::app {

const std::uint16_t* SpriteLayer::get(sat::Machine& m, gfx::Renderer& renderer) {
    auto* vdp1 = dynamic_cast<sat::Vdp1Device*>(m.mem.device_at(0x05D00000));
    if (!vdp1 || vdp1->shown().vram.empty()) return nullptr;
    if (drawn_for != vdp1->changes) {
        std::string error;
        ok = renderer.draw_vdp1({vdp1->shown().vram.data(), vdp1->shown().erase_word}, fb, error);
        drawn_for = vdp1->changes;
    }
    return ok ? fb.data() : nullptr;
}

gfx::Vdp2View field_picture(sat::Machine& m, SpriteLayer& sprites, gfx::Renderer* renderer) {
    // Before the first vblank-out (no field has run) there is no latch yet: the live state.
    const bool latched = !m.display.vram.empty();
    return {latched ? m.display.regs.data() : m.mem.device_at(0x05F80000)->regs().data(),
            latched ? m.display.vram.data() : m.mem.vdp2_vram.data(),
            latched ? m.display.cram.data() : m.mem.vdp2_cram.data(),
            renderer ? sprites.get(m, *renderer) : nullptr};
}

gfx::BeamRefresh beam_refresh(const host::BeamClock::Refresh& r) {
    return {float(r.phase), float(r.span), r.repeat, std::uint32_t(r.index)};
}

bool shown_vdp1(sat::Machine& m, gfx::Vdp1View& vdp1, std::uint64_t& key) {
    auto* dev = dynamic_cast<sat::Vdp1Device*>(m.mem.device_at(0x05D00000));
    if (!dev || dev->shown().vram.empty()) return false;
    vdp1 = {dev->shown().vram.data(), dev->shown().erase_word};
    key = dev->changes;
    return true;
}

Presenter::Presenter(HostWindow& window, gfx::Renderer& renderer, HostAudio* audio, double aspect,
                     host::FrameLog* log, int resolution, int hud, int renderer_kind, const gfx::Display& display,
                     bool crt_beam)
    : window_(window), renderer_(renderer), audio_(audio), aspect_(aspect), resolution_(resolution), hud_(hud),
      renderer_kind_(renderer_kind),
      epoch_(Clock::now()), pacer_(0), log_(log) {
    timeBeginPeriod(1);  // 1 ms sleep granularity for the field pacing
    display_ = display;
    display_.subframes = 0;
    beam_asked_ = crt_beam && display.mode == gfx::kDisplayCrt && resolution != gfx::kResolutionOriginal;
    if (crt_beam && !beam_asked_) std::fprintf(stderr, "play: crt_beam needs display = crt: off\n");
    if (const char* p = std::getenv("STRATOS_PRESENT"); p && std::string(p) == "asap") steady_ = false;
    if (const char* o = std::getenv("STRATOS_PRESENT_OFFSET_US")) present_offset_ns_ = std::atoll(o) * 1000;
    if (const char* s = std::getenv("STRATOS_PRESENT_SPIN_US")) spin_ns_ = std::atoll(s) * 1000;
    if (steady_ && !(std::getenv("STRATOS_PRESENT_PRIORITY") && std::string(std::getenv("STRATOS_PRESENT_PRIORITY")) == "0"))
        host_raise_thread_priority();
    epoch_ns_ = std::chrono::duration_cast<std::chrono::nanoseconds>(epoch_.time_since_epoch()).count();
    if (beam_asked_) {
        // Until the start check, Nf from the display mode's rate (240 Hz when SDL cannot say).
        const double hz = window_.refresh_hz();
        mode_period_ns_ = hz > 0 ? 1e9 / hz : 0.0;
        clock_.set_refreshes_per_field(kFieldNs / (mode_period_ns_ > 0 ? mode_period_ns_ : 1e9 / 240.0));
        beam_ = true;
        display_.subframes = float(clock_.refreshes_per_field());
        steps_.assign(240, 0);
    }
    renderer_.set_display(display_);
    renderer_.set_deferred_present(steady_ && !beam_);
    // The enhanced widescreen's capture (read-only, D0004 decision 2); never in the original mode.
    game::wide::set_capture(resolution_ != gfx::kResolutionOriginal);
    // The modern renderer's 2D screens as quads (D0005 decision 8).
    renderer_.set_modern_2d(renderer_kind_ == 1 && resolution_ != gfx::kResolutionOriginal);
    if (const char* from = std::getenv("STRATOS_GPU_FROM")) gpu_from_ = std::strtoull(from, nullptr, 10);
}

Presenter::~Presenter() {
    timeEndPeriod(1);
    if (beam_asked_ && clock_.fields() > 0) {
        const double period = slope_ns_ > 0 ? slope_ns_ : beam_period_ns();
        std::printf("play: crt beam: %.3f Hz measured (mode %.3f Hz), %.4f refreshes a field; %llu fields, %llu "
                    "refreshes presented, missed refreshes %llu, stalls %llu, 5-refresh fields %llu\n",
                    period > 0 ? 1e9 / period : 0.0, mode_period_ns_ > 0 ? 1e9 / mode_period_ns_ : 0.0,
                    clock_.refreshes_per_field(), (unsigned long long)clock_.fields(),
                    (unsigned long long)clock_.refreshes(), (unsigned long long)clock_.missed(),
                    (unsigned long long)stalls_, (unsigned long long)clock_.long_fields());
        // The lock and the sound (D0005 "CRT beam, integer lock").
        const char* output = output_hdr_ == 1 ? "HDR" : output_hdr_ == 0 ? "SDR" : "unknown";
        if (lock_n_ > 0)
            std::printf("play: crt beam lock: locked at %d refreshes a field (fields started a refresh late %llu); "
                        "output %s; ",
                        lock_n_, (unsigned long long)clock_.late_starts(), output);
        else
            std::printf("play: crt beam lock: fractional (%s); output %s; ",
                        lock_why_.empty() ? "no start check" : lock_why_.c_str(), output);
        if (rate_field_ > 0)
            std::printf("sound rate %.5f, measured %.4f fields/s against %.3f refreshes/s over the same %llu fields, set "
                        "at field %llu",
                        audio_ratio_, rate_fields_hz_, rate_refresh_hz_, (unsigned long long)kRateFields,
                        (unsigned long long)rate_field_);
        else
            std::printf("sound rate %.5f (not measured)", audio_ratio_);
        if (off_field_ > 0) std::printf("; beam off at field %llu", (unsigned long long)off_field_);
        std::printf("\n");
        // The miss rule's episodes: field:missed (a stall marked), the first kEpisodesShown.
        std::printf("play: crt beam episodes %llu (fields started again %llu):", (unsigned long long)episodes_total_,
                    (unsigned long long)clock_.restarts());
        for (const Episode& e : episodes_)
            std::printf(" %llu:%d%s", (unsigned long long)e.field, e.missed, e.stall ? "(stall)" : "");
        if (episodes_total_ > episodes_.size())
            std::printf(" ... %llu more", (unsigned long long)(episodes_total_ - episodes_.size()));
        std::printf("\n");
        if (audio_) {
            const HostAudio::Stats a = audio_->stats();
            std::printf("play: crt beam sound: driver buffers queued %u at the rate's field, %u at exit; dropped %llu "
                        "(%llu at the rate's field), found empty %llu (%llu at the rate's field), CD-DA sectors queued "
                        "%u at exit, CD-DA flushes while playing %llu\n",
                        rate_audio_.driver_queued, a.driver_queued, (unsigned long long)a.driver_dropped,
                        (unsigned long long)rate_audio_.driver_dropped, (unsigned long long)a.driver_empty,
                        (unsigned long long)rate_audio_.driver_empty, a.cd_queued, (unsigned long long)a.cd_resyncs);
        }
        if (late_fields_ > 1 && late_last_ns_ > late_first_ns_) {
            std::vector<std::int64_t> s = late_steps_;
            std::sort(s.begin(), s.end());
            const auto at = [&s](double q) {
                return s.empty() ? 0.0 : double(s[std::min(s.size() - 1, std::size_t(q * double(s.size())))]) / 1e6;
            };
            std::printf("play: crt beam after field 600: %.4f fields/s over %llu fields, 5-refresh fields %llu; flips "
                        "%llu, missed refreshes %llu (%.3f%%); single-refresh flip spacing (%zu) p50 %.3f p99 %.3f max "
                        "%.3f ms\n",
                        double(late_fields_ - 1) * 1e9 / double(late_last_ns_ - late_first_ns_),
                        (unsigned long long)late_fields_, (unsigned long long)(clock_.long_fields() - late_long_from_),
                        (unsigned long long)late_flips_, (unsigned long long)late_missed_,
                        late_flips_ ? 100.0 * double(late_missed_) / double(late_flips_ + late_missed_) : 0.0, s.size(),
                        at(0.5), at(0.99), s.empty() ? 0.0 : double(s.back()) / 1e6);
        }
    }
    if (const gfx::SliverScan s = renderer_.sliver_scan(); s.fields)
        std::printf("play: sliver scan of the 3D pictures (%llu): crack pixels %llu (sky %llu, farther surface %llu), "
                    "pictures with any %llu, most in one %llu\n",
                    (unsigned long long)s.fields, (unsigned long long)(s.holes + s.through),
                    (unsigned long long)s.holes, (unsigned long long)s.through, (unsigned long long)s.fields_with,
                    (unsigned long long)s.max);
    if (gpu_ms_.empty()) return;
    std::printf("play: output %d x %d pixels\n", last_width_, last_height_);
    std::vector<double> t = gpu_ms_;
    std::sort(t.begin(), t.end());
    const auto at = [&t](double q) { return t[std::min(t.size() - 1, std::size_t(q * double(t.size())))]; };
    std::printf("play: GPU time of the scaled pictures from field 100 (%zu): median %.2f p95 %.2f p99 %.2f max %.2f ms\n",
                t.size(), at(0.5), at(0.95), at(0.99), t.back());
    if (!gpu_from_ms_.empty()) {  // STRATOS_GPU_FROM: a stretch of the run alone (a race after its menus)
        t = gpu_from_ms_;
        std::sort(t.begin(), t.end());
        std::printf("play: GPU time from field %llu (%zu): median %.2f p95 %.2f p99 %.2f max %.2f ms\n",
                    (unsigned long long)gpu_from_, t.size(), at(0.5), at(0.95), at(0.99), t.back());
    }
    if (!gpu_slow_.empty()) {
        std::printf("play: fields with a picture over 5 ms on the GPU (%zu, first 64):", gpu_slow_.size());
        for (const std::uint64_t f : gpu_slow_) std::printf(" %llu", (unsigned long long)f);
        std::printf("\n");
    }
}

std::int64_t Presenter::now_ns() const {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - epoch_).count();
}

std::int64_t Presenter::wait_until(std::int64_t target_ns) {
    const std::int64_t before = target_ns - now_ns();
    if (before > spin_ns_) host_sleep_ns(before - spin_ns_);
    const std::int64_t from = now_ns();
    while (now_ns() < target_ns) {
#if defined(_M_X64) || defined(_M_IX86)
        _mm_pause();
#endif
    }
    return std::max<std::int64_t>(0, now_ns() - from);
}

double Presenter::beam_period_ns() const {
    return median_ns_ > 0 ? median_ns_ : mode_period_ns_;
}

void Presenter::set_audio_ratio(double ratio) {
    ratio = std::clamp(ratio, 1.0 - kLockBound, 1.0 + kLockBound);
    if (ratio == audio_ratio_) return;
    audio_ratio_ = ratio;
    if (audio_) audio_->set_rate(ratio);
}

void Presenter::beam_off(const char* why) {
    std::fprintf(stderr, "play: crt_beam off: %s\n", why);
    off_field_ = std::max<std::uint64_t>(field_now_, 1);
    set_audio_ratio(1.0);  // the steady present's fields are 59.94 a second again
    beam_ = false;
    display_.subframes = 0;
    renderer_.set_display(display_);
    renderer_.set_deferred_present(steady_);
    pacer_ = host::FieldPacer(now_ns());  // the steady present's field clock from now
    field_deadline_ns_ = -1;
}

void Presenter::beam_wait(host::FrameLogRecord& row) {
    std::int64_t ret = 0;
    bool blocked = false;
    const std::int64_t before = now_ns();
    if (!renderer_.wait_refresh(ret, blocked) || !blocked) return;  // the frame was taken earlier: no flip time
    const std::int64_t flip = ret - epoch_ns_;
    field_blocked_ = true;
    field_wait_ns_ += std::max<std::int64_t>(0, flip - before);
    if (refresh0_ns_ < 0) refresh0_ns_ = flip;
    const bool late = row.field >= 600;
    if (last_flip_ns_ >= 0) {
        const std::int64_t gap = flip - last_flip_ns_;
        const std::uint64_t k = queued_ - last_flip_q_;  // presents flipped since the last flip seen
        const double period = beam_period_ns();
        if (gap > host::FieldPacer::kStallNs) {
            // A stall (loading, the window moved, the system): the field starts again at the next refresh.
            clock_.restart();
            ++stalls_;
            row.resync = true;
            anchor_ns_ = -1;
            add_episode(row.field, period > 0 ? std::max(0, int(std::lround(double(gap) / period)) - int(k)) : 0, true);
        } else if (k > 0) {
            int m = 0;
            if (period > 0) m = std::max(0, int(std::lround(double(gap) / period)) - int(k));
            if (m > 0) {
                clock_.miss(m);  // (locked: the miss rule, host/beam_clock.h)
                row.missed += m;
                add_episode(row.field, m, false);
                // A gap of over a field (the game or the system held the presenter) is a stall for the 2% rule.
                if (double(gap) > 1.5 * kFieldNs) ++stalls_;
                else if (beam_fields_ > 600 && beam_fields_ <= 1200) rule_missed_ += std::uint64_t(m);
            }
            if (late) late_flips_ += k, late_missed_ += std::uint64_t(m);
            refresh_index_ += double(k + std::uint64_t(m));
            if (k == 1) {  // a single-refresh spacing: the period's median
                steps_[step_at_] = gap;
                step_at_ = (step_at_ + 1) % steps_.size();
                if (++step_count_ % 60 == 0 || step_count_ == 120) {
                    std::vector<std::int64_t> s(steps_.begin(), steps_.begin() + std::min<std::size_t>(step_count_, steps_.size()));
                    std::nth_element(s.begin(), s.begin() + s.size() / 2, s.end());
                    median_ns_ = double(s[s.size() / 2]);
                }
                if (late && late_steps_.size() < 2'000'000) late_steps_.push_back(gap);
            }
            // The slope over about 10 s of flips: the refresh period that keeps fields at 59.94 a second.
            if (beam_checked_) {
                if (anchor_ns_ < 0) {
                    anchor_ns_ = flip, anchor_index_ = refresh_index_;
                } else if (refresh_index_ - anchor_index_ >= 10.0 * 1e9 / std::max(period, 1e6)) {
                    slope_ns_ = double(flip - anchor_ns_) / (refresh_index_ - anchor_index_);
                    anchor_ns_ = flip, anchor_index_ = refresh_index_;
                }
            }
        }
    }
    last_flip_ns_ = flip;
    last_flip_q_ = queued_;
}

host::BeamClock::Refresh Presenter::take_refresh(host::FrameLogRecord& row) {
    const host::BeamClock::Refresh r = clock_.take();
    if (row.span == 0) row.phase = r.phase;  // the field's first present
    row.span = std::max(row.span, r.span);
    return r;
}

void Presenter::add_episode(std::uint64_t field, int missed, bool stall) {
    ++episodes_total_;
    if (episodes_.size() < kEpisodesShown) episodes_.push_back({field, missed, stall});
}

void Presenter::beam_field_end(host::FrameLogRecord& row) {
    ++beam_fields_;
    if (beam_fields_ > 600 && beam_fields_ <= 1200) rule_refreshes_ += std::uint64_t(row.presents);
    if (row.field >= 600) {
        if (!late_started_) late_started_ = true, late_long_from_ = clock_.long_fields(), late_first_ns_ = row.start_ns;
        ++late_fields_;
        late_last_ns_ = row.start_ns;
    }
    // The start check, over the first 120 single-refresh spacings.
    if (!beam_checked_ && step_count_ >= 120) {
        beam_checked_ = true;
        const double nf = kFieldNs / median_ns_;
        const bool agree = mode_period_ns_ <= 0 || std::abs(median_ns_ - mode_period_ns_) / mode_period_ns_ < 0.005;
        if (!agree || nf < 1.9) {
            char why[160];
            std::snprintf(why, sizeof why, "the display flips at %.3f Hz (mode %.3f Hz): %s", 1e9 / median_ns_,
                          mode_period_ns_ > 0 ? 1e9 / mode_period_ns_ : 0.0,
                          nf < 1.9 ? "under 2 refreshes a field (120 Hz or more needed)" : "not the mode's rate (vsync off?)");
            beam_off(why);
            return;
        }
        clock_.set_refreshes_per_field(nf);
        std::printf("play: crt beam: %.3f Hz (mode %.3f Hz), %.4f refreshes a field", 1e9 / median_ns_,
                    mode_period_ns_ > 0 ? 1e9 / mode_period_ns_ : 0.0, nf);
        // The integer lock (owner, 2026-12-06): a field is N whole refreshes when that runs the game within the bound
        // of 59.94 a second; else the fractional clock as before.
        const int n = int(std::lround(nf));
        const double off = n >= 2 ? nf / double(n) - 1.0 : 1.0;
        if (n >= 2 && std::abs(off) < kLockBound) {
            lock_n_ = n;
            clock_.lock(n);  // the next field starts at phase 0
            // Until the long measurement: the fields' rate from the start check's median.
            set_audio_ratio(nf / double(n));
            std::printf(": locked at %d a field (%.4f fields a second, %+.3f%%; sound rate %.5f until measured)\n", n,
                        1e9 / (median_ns_ * double(n)), 100.0 * (nf / double(n) - 1.0), audio_ratio_);
        } else {
            char why[160];
            std::snprintf(why, sizeof why, "%.4f refreshes a field is %.1f%% from %d, over the %.1f%% bound", nf,
                          100.0 * std::abs(off), std::max(n, 2), 100.0 * kLockBound);
            lock_why_ = why;
            std::printf(": not locked, %s: the fractional clock (fields at 59.94 a second)\n", why);
        }
        // HDR output (D0005 "CRT beam, integer lock", study item 7): said once.
        output_hdr_ = renderer_.output_hdr();
        if (output_hdr_ == 1)
            std::printf("play: crt beam: this display outputs HDR (Windows HDR is on): SDR is mapped into it and Auto HDR "
                        "may remap it, so the beam's light no longer adds up row by row; turn HDR off for this display "
                        "for the beam (G-Sync may stay on)\n");
    } else if (!beam_checked_ && beam_fields_ >= 600) {
        beam_off("the display does not pace the presents (no flip seen)");
        return;
    }
    // The sound's rate (locked): fields a second over kRateFields fields from the beam's field 600 on (start-up's
    // loading before it), on the flips' clock, in a stretch with no stall, menu or late field start; set once.
    if (lock_n_ > 0 && rate_field_ == 0 && beam_fields_ >= 600 && field_blocked_) {
        const bool broken =
            row.resync || clock_.late_starts() != rate_late_starts_ || clock_.restarts() != rate_restarts_;
        if (rate_anchor_ns_ < 0 || broken) {
            rate_anchor_ns_ = last_flip_ns_, rate_anchor_fields_ = beam_fields_, rate_anchor_index_ = refresh_index_;
            rate_late_starts_ = clock_.late_starts(), rate_restarts_ = clock_.restarts();
        } else if (beam_fields_ - rate_anchor_fields_ >= kRateFields && last_flip_ns_ > rate_anchor_ns_) {
            rate_fields_hz_ = double(beam_fields_ - rate_anchor_fields_) * 1e9 / double(last_flip_ns_ - rate_anchor_ns_);
            rate_refresh_hz_ = (refresh_index_ - rate_anchor_index_) * 1e9 / double(last_flip_ns_ - rate_anchor_ns_);
            set_audio_ratio(rate_fields_hz_ * kFieldNs / 1e9);
            rate_field_ = row.field;
            if (audio_) rate_audio_ = audio_->stats();
            std::printf("play: crt beam: %.4f fields a second against %.3f refreshes a second measured over the same %llu "
                        "fields: sound rate %.5f\n",
                        rate_fields_hz_, rate_refresh_hz_, (unsigned long long)kRateFields, audio_ratio_);
        }
    }
    if (slope_ns_ > 0) clock_.set_refreshes_per_field(kFieldNs / slope_ns_);
    if (float(clock_.refreshes_per_field()) != display_.subframes) {
        display_.subframes = float(clock_.refreshes_per_field());
        renderer_.set_display(display_);
    }
    // The 2% rule, once, over the beam's fields 601-1200 (start-up's loading before them; stalls aside).
    if (beam_fields_ == 1200 && rule_missed_ * 50 > rule_refreshes_) {
        char why[160];
        std::snprintf(why, sizeof why, "missed %llu of %llu refreshes over 600 fields (over 2%%)",
                      (unsigned long long)rule_missed_, (unsigned long long)rule_refreshes_);
        beam_off(why);
    }
}

void Presenter::field(sat::Machine& m) {
    host::FrameLogRecord row;
    row.field = m.field;
    field_now_ = m.field;
    row.start_ns = now_ns();
    row.game_ns = last_return_ns_ < 0 ? 0 : row.start_ns - last_return_ns_;
    if (!window_.pump()) throw sat::Machine::StopRun{};
    if (audio_) audio_->field(m);
    // The beam simulation: the field starts Nf refreshes after the last one; refresh 0 waits for the display (the flip
    // of the last field's last refresh), then draws the whole picture. A field whose window a miss jumped past draws
    // nothing (the game catches up).
    bool draw = true;
    if (beam_) {
        field_blocked_ = false, field_wait_ns_ = 0, refresh0_ns_ = -1;
        clock_.start_field();
        draw = clock_.has_refresh();
        if (draw) {
            beam_wait(row);
            renderer_.set_beam_refresh(beam_refresh(take_refresh(row)));
        }
    }
    const std::int64_t present_start = now_ns();
    std::string err;
    gfx::Output output{0, 0, aspect_};
    window_.size_in_pixels(output.width, output.height);
    last_width_ = output.width, last_height_ = output.height;
    bool ok = false;
    if (!draw) {
    } else if (resolution_ == gfx::kResolutionOriginal) {
        output.aspect = 4.0 / 3.0;  // the Saturn's picture: aspect and hud have no effect here (owner, 2026-12-03)
        ok = renderer_.present(window_.handle(), field_picture(m, sprites_, &renderer_), output, err);
    } else {  // the scaled picture (D0005): the VDP1 drawn at scale on the GPU, no read-back
        gfx::Vdp1View vdp1;
        std::uint64_t key = 0;
        const bool has_vdp1 = shown_vdp1(m, vdp1, key);
        const gfx::Vdp2View view = field_picture(m, sprites_, nullptr);
        double aspect = aspect_ > 0 ? aspect_ : (output.height > 0 ? double(output.width) / output.height : 4.0 / 3.0);
        int w = 0, h = 0;
        gfx::display_size(view.regs, w, h);
        const int margin = wide_margin(w, aspect);
        bool wide = false;
        // The modern renderer (D0005 decision 8) draws every 3D scene from the capture, 4:3 too.
        const bool modern = renderer_kind_ == 1;
        if ((margin > 0 || modern) && has_vdp1) {
            // The same list, display and VDP2 HUD as the last field's: its wide list again (and the sprite layer the
            // renderer keeps for it).
            static thread_local std::vector<std::array<int, 4>> cells;
            if (hud_ == 0) wide_hud_cells(view.regs, view.vram, vdp2_hud_layers(view.regs), w, h, cells);
            else cells.clear();
            auto& b = wide_built_;
            if (b.valid && b.key == key && b.margin == margin && b.w == w && b.h == h && b.cells == cells) {
                wide = b.wide;
            } else {
                wide = build_wide(vdp1.vram, view, w, h, margin, hud_, wide_, nullptr, modern, &cells);
                b.valid = true, b.wide = wide, b.key = key, b.margin = margin, b.w = w, b.h = h, b.cells = cells;
            }
        }
        if (!wide) aspect = 4.0 / 3.0;  // 2D screens (and 4:3 or narrower): the 4:3 picture
        if (modern && !wide && has_vdp1) {  // a 2D screen's 3D models (car select's cars) in the modern 3D pass
            static thread_local std::vector<gfx::Vdp1Poly3D> models;
            menu_models(vdp1.vram, models);
            renderer_.set_quad_models(models);
        }
        // The picture's aspect is the widened display's own (its margin is whole dots).
        output.aspect = wide ? aspect * double(w + 2 * margin) / (double(w) * aspect / (4.0 / 3.0)) : aspect;
        ok = renderer_.present_scaled(window_.handle(), view, has_vdp1 ? &vdp1 : nullptr, key, resolution_, output, err,
                                      wide ? &wide_ : nullptr);
        if (log_ && m.field >= 100 && renderer_.last_gpu_ms() >= 0) {
            gpu_ms_.push_back(renderer_.last_gpu_ms());
            if (gpu_from_ && m.field >= gpu_from_) gpu_from_ms_.push_back(renderer_.last_gpu_ms());
            if (renderer_.last_gpu_ms() > 5.0 && gpu_slow_.size() < 64) gpu_slow_.push_back(m.field);
        }
        // The sliver scan (STRATOS_SLIVER_SCAN=<field>): counted from that field on.
        static const std::uint64_t scan_from = [] {
            const char* v = std::getenv("STRATOS_SLIVER_SCAN");
            return v ? std::strtoull(v, nullptr, 10) : 0ull;
        }();
        if (scan_from && m.field == scan_from) renderer_.reset_sliver_scan();
    }
    if (!ok && draw && !reported_) {
        std::fprintf(stderr, "play: %s\n", err.c_str());
        reported_ = true;
    }
    const std::int64_t present_end = now_ns();
    row.present_ns = present_end - present_start;
    if (beam_) {
        // The field's other refreshes: each waits for the flip of the one before, then the CRT pass alone.
        row.shown_ns = present_end;
        if (draw && ok) {
            ++queued_;
            row.presents = 1;
            while (clock_.has_refresh()) {
                beam_wait(row);
                if (!renderer_.present_subframe(beam_refresh(take_refresh(row)), err)) break;
                ++queued_;
                ++row.presents;
            }
        }
        while (clock_.has_refresh()) clock_.take();  // (a picture that failed: its refreshes pass unshown)
        row.spin_ns = field_wait_ns_;
        // The frame log's beam columns (version 3).
        row.lock = lock_n_;
        row.restart = row.restart || clock_.restarted();
        if (audio_) row.audio_queued = int(audio_->stats().driver_queued);
        const bool blocked = field_blocked_;
        beam_field_end(row);
        // No blocking wait in the whole field (a hidden window, vsync forced off): the display paces nothing, so the
        // field sleeps out its 1001/60 ms and the game never runs fast.
        if (beam_ && !blocked) host_sleep_ns(row.start_ns + std::int64_t(kFieldNs) - now_ns());
    } else if (steady_) {
        // The steady present: the picture handed over at a fixed time after the field's deadline.
        if (field_deadline_ns_ >= 0) {
            const std::int64_t target = field_deadline_ns_ + present_offset_ns_;
            if (now_ns() > target) row.missed = 1;
            else row.spin_ns = wait_until(target);
        }
        row.shown_ns = now_ns();
        if (!renderer_.present_pending(err) && !reported_) {
            std::fprintf(stderr, "play: %s\n", err.c_str());
            reported_ = true;
        }
        row.presents = 1;
    } else {
        row.shown_ns = present_end;
        row.presents = 1;
    }
    // The settings menu (D0006): F1 / Back, the first start, or a developer's shot hold the game here, after this
    // field's picture.
    if (menu_ && menu_->available()) {
        const bool toggle = window_.take_menu_toggle();
        const bool first = !first_open_checked_ && menu_->wants_first_open();
        first_open_checked_ = true;
        const bool shot = shot_field_ != 0 && m.field >= shot_field_;
        if (toggle || first || shot) hold(m, first);
    }
    const std::int64_t after_present = now_ns();
    {
        std::array<std::uint16_t, 2> pads = window_.pads();
        for (std::size_t i = 0; i < pads.size(); ++i) {
            pad_latch_[i] &= pads[i];  // a key let go is the game's again
            pads[i] &= std::uint16_t(~pad_latch_[i]);
        }
        m.pad = pads;
    }
    row.events_ns = (present_start - row.start_ns) + (now_ns() - after_present);
    if (beam_) {
        // The beam simulation: no deadline (the display is the clock). deadline_ns: refresh 0's flip wait (the field's
        // start on the display; the field's own start when it did not block); wake_ns: the return to the game.
        row.deadline_ns = refresh0_ns_ >= 0 ? refresh0_ns_ : row.start_ns;
        row.wake_ns = now_ns();
        row.late_ns = 0;
        row.interval_ns = last_wake_ns_ < 0 ? 0 : row.wake_ns - last_wake_ns_;
        last_wake_ns_ = row.wake_ns;
        if (log_) log_->append(row);
        last_return_ns_ = now_ns();
        return;
    }
    const host::FieldPacer::Step step = pacer_.next(now_ns());
    // The field's deadline: the host's high-resolution sleep (no spin; the present above is what must be exact).
    if (steady_) host_sleep_ns(step.deadline_ns - now_ns());
    else std::this_thread::sleep_until(epoch_ + std::chrono::nanoseconds(step.deadline_ns));
    field_deadline_ns_ = step.deadline_ns;
    row.deadline_ns = step.deadline_ns;
    row.wake_ns = now_ns();
    row.late_ns = row.wake_ns - row.deadline_ns;
    row.interval_ns = last_wake_ns_ < 0 ? 0 : row.wake_ns - last_wake_ns_;
    row.resync = step.resync;
    last_wake_ns_ = row.wake_ns;
    if (log_) log_->append(row);
    last_return_ns_ = now_ns();
}

void Presenter::set_settings_menu(SettingsMenu* menu, const host::Settings& start, std::function<bool()> start_again,
                                  std::uint64_t shot_field, std::string shot_path, int shot_row) {
    menu_ = menu;
    menu_start_ = menu_now_ = start;
    start_again_ = std::move(start_again);
    shot_field_ = shot_field;
    shot_path_ = std::move(shot_path);
    shot_row_ = shot_row;
}

void Presenter::apply_live(const host::Settings& s) {
    // The resolution between enhanced ones (original against enhanced turns the capture on or off: a restart).
    const int res = host::play_resolution(s);
    if ((res == gfx::kResolutionOriginal) == (resolution_ == gfx::kResolutionOriginal)) resolution_ = res;
    if (resolution_ != gfx::kResolutionOriginal) {
        display_.mode = s.display;
        display_.mask = s.crt_mask;
        display_.strength = float(s.crt_strength) / 100.0f;
        display_.brightness = float(s.crt_beam_brightness) / 100.0f;
        if (beam_ && display_.mode != gfx::kDisplayCrt) beam_off("the settings menu chose the HD version");
        renderer_.set_display(display_);
    }
    renderer_.set_texture_filter(s.texture_filter, s.anisotropy);
    aspect_ = s.aspect;
    hud_ = s.hud;
    wide_built_.valid = false;
    // The host draw's widened extents follow the aspect; its other switches wait for a restart.
    const bool modern = menu_start_.renderer == 1 && host::play_resolution(menu_start_) != gfx::kResolutionOriginal;
    game::wide::set_host_draw(modern, menu_start_.draw_distance != 0, s.aspect > 0 ? s.aspect : 2.4);
    game::wide::set_reach(game::wide::reach_of(menu_start_.draw_distance));
    if (s.fullscreen != menu_now_.fullscreen) window_.set_fullscreen(s.fullscreen);
    if (!s.fullscreen && (s.scale != menu_now_.scale || s.fullscreen != menu_now_.fullscreen)) {
        int w = 0, h = 0;
        host::window_size(s, w, h);
        window_.set_window_size(w, h);
    }
    menu_now_ = s;
}

void Presenter::hold(sat::Machine& m, bool first_start) {
    if (audio_) audio_->hold(true);
    window_.set_menu_mode(true);
    window_.take_menu_toggle();  // (the press that opened it)
    menu_->open(first_start);
    if (shot_field_) menu_->select(shot_row_);
    Canvas canvas;
    bool reported = false;
    while (menu_->is_open()) {
        const std::int64_t start = now_ns();
        MenuInput in;
        if (!window_.pump()) {
            in.back = true;  // the window closed: the menu closes (and writes), then the run ends
            menu_->input(in);
            window_.set_menu_mode(false);
            throw sat::Machine::StopRun{};
        }
        in.pads = window_.pads();
        in.toggle = window_.take_menu_toggle();
        in.back = window_.take_menu_back();
        if (!shot_field_) menu_->input(in);
        host::Settings now;
        if (menu_->take_change(now)) {
            apply_live(now);
            // The logic rate (D0007): a race scene takes it when it starts, so a change counts from the next race.
            // 30 at the running resolution's original (a change to or from original waits for a restart).
            m.rate.tick = std::uint8_t(resolution_ != gfx::kResolutionOriginal && now.tick == 60 ? 60 : 30);
        }
        if (!menu_->is_open()) break;
        menu_->draw(canvas);
        gfx::Output output{0, 0, aspect_};
        window_.size_in_pixels(output.width, output.height);
        const gfx::Renderer::Overlay overlay{canvas.width, canvas.height, canvas.rgba.data(), 0.55f};
        gfx::Image shot;
        std::string err;
        if (!renderer_.present_held(window_.handle(), output, overlay, err, shot_field_ ? &shot : nullptr) && !reported) {
            std::fprintf(stderr, "play: settings menu: %s\n", err.c_str());
            reported = true;
        }
        if (shot_field_) {
            if (!shot.rgb.empty() && !gfx::write_ppm(shot_path_, shot))
                std::fprintf(stderr, "play: cannot write %s\n", shot_path_.c_str());
            else if (!shot.rgb.empty())
                std::printf("play: settings menu shot at field %llu: %s\n", (unsigned long long)m.field,
                            shot_path_.c_str());
            window_.set_menu_mode(false);
            throw sat::Machine::StopRun{};
        }
        // The present waits for the display; without vsync (a hidden window) at most 120 pictures a second.
        host_sleep_ns(start + 8'000'000 - now_ns());
    }
    window_.set_menu_mode(false);
    if (audio_) audio_->hold(false);
    // The field clock starts again from now: no catch-up burst, the game sees no time pass.
    pacer_ = host::FieldPacer(now_ns());
    field_deadline_ns_ = -1;
    if (beam_) {
        clock_.rebase();  // the next field starts at phase 0 at the next refresh
        last_flip_ns_ = -1;
        anchor_ns_ = -1;
        rate_anchor_ns_ = -1;
    }
    pad_latch_ = window_.pads();
    if (menu_->take_restart() && start_again_) {
        if (start_again_()) throw sat::Machine::StopRun{};
        std::fprintf(stderr, "play: Stratos could not be started again\n");
    }
}

}  // namespace stratos::app
