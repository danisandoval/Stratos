// stratos.exe: the port and its tools. Reads the owner's CHD at run time; nothing from the disc is built in.
//   stratos run [--fields N] [--dump-at F1,F2] [--dump-at-event SCENE[/MODE][+K]|h:HANDLER[+K],...] [--out DIR]
//               [--input FILE.inp [--input-offset K | --input-align ORACLE/scenes.tsv]] [--shot-every N]
//               [--shot-range A,B] (a frame every field from A to B, to step through a turn)
//               [--trace-calls] [--saveram FILE] [--autodrive OUT.inp [--autodrive-tuning k=v,...] [--autodrive-p2]] [--cars-log]
//               [--quirks FILE]   (oracle interrupt-timing events to replay: game/quirks.h)
//               [--watch ADDR:SIZE,...] (DIR/watch.tsv: each change of these values, as run_trace.ps1 -Watch)
//               [--record OUT.inp] (the pads the run used, in its fields: with --input-align on the recording
//                                 run's own scenes.tsv, a port recording re-timed for this exe)
//               [--snapcheck F,N] (snapshot at the first race frame point from field F, N fields, restore, N
//                                 again: the memories and device registers must be equal; sat/snapshot.h)
//               [--tick 30|60 [--full-step]] (D0007: one-player races at 60 steps a second; --full-step: the
//                                 one-field loop with whole steps, the game at twice its speed, the script's frames
//                                 two a race field; default 30)
//               [--tick-at F,T ...] (D0007: the tick set to T at field F, as the GAME LOGIC row changed mid-game;
//                                 it counts from the next scene that takes the rate; repeatable)
//               [--field-log] (DIR/fields.tsv, a line a field: scene, rate, the race counter, the player car's
//                                 position, yaw, pad word and state, and a hash of VDP1 RAM; tools/port/field_steps.py)
//               [--pairtest F] (D0007 check 3: from field F, at each race frame point one full step against two
//                                 half steps from the same snapshot; DIR/pairtest.tsv and a summary)
//               [--pairtest-ticks N] (N whole ticks against 2N half steps, the wall depth summed per window)
//               [--pairtest-windows] (no full-step run: each window's 2N half steps against the 30 Hz run's own car
//                                 N ticks on; DIR/pairwin.tsv, DIR/pair30.tsv; D0007 "the player's lap bias")
//               [--pairtest-whole] [--pairtest-pad-shift K] (the tool's zero test: whole ticks in both runs; the
//                                 window's pads moved by K fields)
//               [--hold ADDR:SIZE=VALUE,...] (D0007 check 6, a measuring aid: these values written at every field
//                                 of the race scene 0x06011170, such as the laps 0x060AA006 and the time left
//                                 0x060B0534; tools/port/rate_laps.ps1)
//               [--resolution Nx] (frames drawn at N times the display size, 1x..8x, D0005; default original)
//               [--aspect A --renderer modern [--draw-distance full|extended|game] [--depth auto|rov|fallback] [--height N]
//                [--texture-filter nearest|bilinear|anisotropic] [--anisotropy 2..16]
//                [--display crt [--crt-mask M] [--crt-strength 0..100] [--crt-output N] [--crt-phases NF
//                 [--crt-miss K] [--crt-beam-brightness 25..100]]]]
//                                 (--display crt: each frame also through the CRT pass at N output lines, default
//                                 2160, frame_<field>_crt.ppm; --crt-phases: the beam simulation's refreshes at NF
//                                 a field (4.004 as play at 240 Hz), frame_<field>_s<k>.ppm; --crt-miss: every
//                                 K-th refresh missed, the next showing 2 refreshes of light)
//                                 run the ported game headless; dump work RAM-H/-L at the given fields (or K
//                                 fields after a scene/mode state first appears) to DIR/wramh_<field>.bin
//                                 (default DIR local/run); DIR/scenes.tsv logs scene/mode changes and
//                                 DIR/handlers.tsv menu handler changes like the oracle trace; pads follow an oracle input script, frame = field + K;
//                                 DIR/frame_<field>.ppm is the field's picture at dumps and every N fields
//                                 (VDP2 latched at its vblank-out: DIR/vdp2disp_ cramdisp_ vdp2regsdisp_; it
//                                 pairs with the oracle's dump_<frame>.png at the RAM dumps' offset);
//                                 crash reports go to local/logs; DIR/counters.tsv logs the race frame
//                                 counter's changes; --autodrive plays on after the script (app/autodrive.h)
//                                 and records the run's pads, in fields, to OUT.inp; --autodrive-p2 drives
//                                 player 2 in the 2-player race too
//   stratos search --out OUT.inp [--races 1,2,3] [--prefix IN.inp [--prefix-end F]] [--seg S] [--look L]
//                  [--cands K] [--seed N] [--tuning k=v,...] [--quirks FILE] [--fields N] [--tick-at F,T]
//                                 the automatic driver with its tuning searched per race segment from snapshots
//                                 (app/search.h); records the run's pads to OUT.inp, its choices to OUT.inp.log
//   stratos play [--settings FILE] [--scale N] [--saveram FILE] [--save FILE] [--fields N] [--frame-log FILE]
//                [--resolution R] [--window WxH] [--renderer R] [--draw-distance D] [--depth auto|rov|fallback]
//                [--texture-filter nearest|bilinear|anisotropic] [--anisotropy 2..16]
//                [--display sharp|crt] [--crt-mask aperture|slot|shadow|none] [--crt-strength 0..100] [--crt-beam on|off]
//                [--crt-beam-brightness 25..100] [--tick 30|60]
//                                 the game in a window (N x 320 x 240, default 3, or W x H): keyboard arrows, Enter =
//                                 Start, Z X C = A B C, A S D = X Y Z, Q W = L R, or a gamepad; Esc quits;
//                                 --fields: stop at that field; --frame-log: per-field timings as CSV;
//                                 --resolution original|1x..8x|window: the internal resolution (D0005)
//                                 (src/host/frame_log.h). Settings: stratos.ini beside the exe (made with
//                                 defaults when missing; src/host/settings.h), flags override them. The disc:
//                                 --disc, STRATOS_DISC, the ini's [game] disc, a .chd beside the exe, the dev
//                                 tree's local/ (src/host/disc_locate.h); none: a message, exit 2
//   stratos default-settings <out.ini>   the settings file play makes when it has none (scripts/package.py)
// --saveram: the backup memories (internal and cartridge) start from this save-RAM image, read only, never
// written back (default local/oracle/saveram/baseline.bin; missing: empty internal memory, no cartridge).
// --save (play only): the player's saves, same layout (default stratos.sav beside stratos.ini). When it exists play
// starts from it instead of --saveram, and every save the game makes is written to it atomically.
//   stratos compose <vdp2regs> <vdp2> <cram> <out.ppm> [--vdp1 f | --fb vdp1fb N] [--no-offset]
//                                 render a VDP2 snapshot from files (port or oracle dumps); --fb: the sprite
//                                 layer is buffer N (0/1) of an oracle framebuffer dump, as it is
//   stratos vdp1 <vdp1.bin> <out.bin> [--erase WORD]
//                                 draw a VDP1 VRAM image's command list into a framebuffer file
//   stratos info                 tracks and the data track's file count
//   stratos ls                    ISO9660 files: lba, size, path
//   stratos sha1 <file|track:N>   SHA1 of a file, or of track N as raw .bin bytes
//   stratos extract <file> <out>  copy one file out of the image
// Every other command takes --disc <path.chd>; otherwise STRATOS_DISC, otherwise
// "local/Sega Rally Championship (USA).chd" in the current folder or a parent of the exe's folder.
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include <windows.h>

#include "app/autodrive.h"
#include "app/host_audio.h"
#include "app/host_window.h"
#include "app/input_script.h"
#include "app/presenter.h"
#include "app/settings_menu.h"
#include "app/update_launch.h"
#include "app/widescreen.h"
#include "app/search.h"
#include "cd/chd_disc.h"
#include "cd/iso9660.h"
#include "cd/sha1.h"
#include "core/crash.h"
#include "core/profile.h"
#include "game/game.h"
#include "game/lib.h"
#include "game/quirks.h"
#include "game/wide.h"
#include "gfx/renderer.h"
#include "host/atomic_file.h"
#include "host/beam_clock.h"
#include "host/disc_locate.h"
#include "host/settings.h"
#include "host/update_install.h"
#include "sat/devices.h"
#include "sat/machine.h"
#include "sat/snapshot.h"

namespace fs = std::filesystem;
using namespace stratos::cd;

namespace {

constexpr const char* kDefaultDisc = "local/Sega Rally Championship (USA).chd";
// The backup memories `run` and `play` start from (--saveram): the oracle's pinned save RAM (run_trace.ps1 copies
// the same file into BizHawk before every run), read only. Missing: an empty internal memory and no cartridge.
constexpr const char* kDefaultSaveRam = "local/oracle/saveram/baseline.bin";

fs::path exe_dir() {
    wchar_t buf[MAX_PATH];
    const DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    return fs::path(std::wstring(buf, n)).parent_path();
}

std::string find_disc(const std::string& given) {
    if (!given.empty()) return given;
    if (const char* env = std::getenv("STRATOS_DISC"); env && *env) return env;
    if (fs::exists(kDefaultDisc)) return kDefaultDisc;
    for (fs::path dir = exe_dir(); !dir.empty() && dir != dir.root_path(); dir = dir.parent_path())
        if (fs::exists(dir / kDefaultDisc)) return (dir / kDefaultDisc).string();
    return kDefaultDisc;
}

// The modern renderer's depth path (D0005 `[video] depth`) and, for the fallback, what its fragment lists held.
void print_depth_stats(const char* who, const stratos::gfx::DepthStats& d) {
    if (d.path != stratos::gfx::kDepthFallback) {
        std::printf("%s: depth: rov\n", who);
        return;
    }
    std::printf("%s: depth: fallback; pictures %llu, fragments %llu (most in a picture %llu, buffer %llu), most in one "
                "pixel %llu, pixels sorted the slow way %llu, pictures over the buffer %llu\n",
                who, static_cast<unsigned long long>(d.pictures), static_cast<unsigned long long>(d.fragments),
                static_cast<unsigned long long>(d.max_fragments), static_cast<unsigned long long>(d.capacity),
                static_cast<unsigned long long>(d.max_per_pixel), static_cast<unsigned long long>(d.slow_pixels),
                static_cast<unsigned long long>(d.overflows));
}

int usage() {
    std::fputs("usage: stratos [--disc <path.chd>] [play] | run ... | info | ls | sha1 <file|track:N> | extract <file> <out>\n"
               "       (no command: play)\n", stderr);
    return 2;
}

// Started by a double click on the exe (no arguments, a console of its own): the console is released so no black window
// sits behind the game, and errors are said in a message box (release 1.0, owner 2026-12-12). From a shell or
// Stratos.bat the console is shared and stays.
bool g_message_boxes = false;

bool console_is_own() {
    DWORD ids[2];
    return GetConsoleProcessList(ids, 2) <= 1;
}

int fail(const std::string& msg) {
    std::fprintf(stderr, "stratos: %s\n", msg.c_str());
    if (g_message_boxes) MessageBoxA(nullptr, msg.c_str(), "Stratos", MB_OK | MB_ICONERROR);
    return 1;
}

int track_sha1(ChdDisc& disc, int number) {
    for (const Track& t : disc.tracks()) {
        if (t.number != number) continue;
        Sha1 h;
        std::uint8_t raw[kRawSectorBytes];
        for (std::uint32_t i = 0; i < t.frames; ++i) {
            if (!disc.read_track_raw(t, i, raw)) return fail(disc.last_error());
            h.update(raw);
        }
        std::printf("%s  track%02d.bin\n", h.finish_hex().c_str(), number);
        return 0;
    }
    return fail("no track " + std::to_string(number));
}

bool write_file(const fs::path& path, const std::vector<std::uint8_t>& data) {
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(data.data()), std::streamsize(data.size()));
    return bool(out);
}

std::vector<std::string> split_list(const std::string& list) {
    std::vector<std::string> out;
    for (std::size_t p = 0; p < list.size();) {
        const std::size_t q = list.find(',', p);
        out.push_back(list.substr(p, q == std::string::npos ? q : q - p));
        p = q == std::string::npos ? list.size() : q + 1;
    }
    return out;
}

using stratos::app::SpriteLayer;

// "<scene>[/<mode>][+<k>]": k fields after the scene/mode state (as scenes.tsv writes it) first appears.
struct EventDump {
    std::string state;
    std::uint64_t after = 0;
    bool seen = false;
    std::uint64_t field = 0;
};

std::vector<std::uint8_t> read_all(const std::string& path, std::size_t size) {
    std::vector<std::uint8_t> data(size);
    std::ifstream in(path, std::ios::binary);
    in.read(reinterpret_cast<char*>(data.data()), std::streamsize(size));
    return in ? data : std::vector<std::uint8_t>{};
}

// stratos compose <vdp2regs.bin> <vdp2.bin> <cram.bin> <out.ppm> [--vdp1 <vdp1.bin> | --fb <vdp1fb.bin> <N>]
//     [--no-offset] [--hw]
// Renders a VDP2 snapshot from files (port dumps, or oracle VRAM with port registers), with the sprite layer
// drawn from a VDP1 VRAM image if given, or taken from buffer N of an oracle framebuffer dump; --no-offset turns colour offset off (to see through a fade); --hw uses
// the hardware adapter instead of WARP.
int compose(const std::vector<std::string>& args) {
    if (args.size() < 5) return usage();
    auto regs = read_all(args[1], 0x120);
    const auto vram = read_all(args[2], 0x80000), cram = read_all(args[3], 0x1000);
    if (regs.empty() || vram.empty() || cram.empty()) return fail("cannot read the snapshot files");
    std::vector<std::uint8_t> vdp1;
    std::vector<std::uint16_t> fb_words;
    bool hardware = false;
    for (std::size_t i = 5; i < args.size(); ++i) {
        if (args[i] == "--no-offset") regs[0x110] = regs[0x111] = 0;
        else if (args[i] == "--vdp1" && i + 1 < args.size()) vdp1 = read_all(args[++i], 0x80000);
        else if (args[i] == "--fb" && i + 2 < args.size()) {
            // An oracle framebuffer dump (trace.lua's vdp1fb_<O>.bin: two 512 x 256 buffers, big-endian words):
            // the sprite layer is buffer N as it is, to see which buffer a picture shows.
            const auto both = read_all(args[i + 1], 0x80000);
            const std::size_t n = std::stoul(args[i + 2]);
            i += 2;
            if (both.empty() || n > 1) return fail("cannot read the framebuffer dump");
            fb_words.resize(512 * 256);
            for (std::size_t w = 0; w < fb_words.size(); ++w)
                fb_words[w] = std::uint16_t(both[n * 0x40000 + 2 * w] << 8 | both[n * 0x40000 + 2 * w + 1]);
        }
        else if (args[i] == "--hw") hardware = true;
        else return usage();
    }
    std::string error;
    auto renderer = stratos::gfx::Renderer::create(!hardware, error);
    if (!renderer) return fail(error);
    std::vector<std::uint16_t> fb = fb_words;
    if (!vdp1.empty() && !renderer->draw_vdp1({vdp1.data(), 0}, fb, error)) return fail(error);
    stratos::gfx::Image image;
    const stratos::gfx::Vdp2View view{regs.data(), vram.data(), cram.data(), fb.empty() ? nullptr : fb.data()};
    if (!renderer->compose(view, image, error)) return fail(error);
    if (!stratos::gfx::write_ppm(args[4], image)) return fail("cannot write " + args[4]);
    return 0;
}

// stratos vdp1 <vdp1.bin> <out.bin> [--erase WORD]: draw a VDP1 VRAM image's command list into a framebuffer
// (512 x 256 words, written big-endian like the Saturn's) to compare with the oracle's framebuffer dump.
int vdp1(const std::vector<std::string>& args) {
    if (args.size() < 3) return usage();
    const auto vram = read_all(args[1], 0x80000);
    if (vram.empty()) return fail("cannot read " + args[1]);
    std::uint16_t erase = 0;
    for (std::size_t i = 3; i < args.size(); ++i) {
        if (args[i] == "--erase" && i + 1 < args.size()) erase = std::uint16_t(std::stoul(args[++i], nullptr, 0));
        else return usage();
    }
    std::string error;
    auto renderer = stratos::gfx::Renderer::create(true, error);
    if (!renderer) return fail(error);
    std::vector<std::uint16_t> fb;
    int prims = 0;
    if (!renderer->draw_vdp1({vram.data(), erase}, fb, error, &prims)) return fail(error);
    std::vector<std::uint8_t> out(fb.size() * 2);
    for (std::size_t i = 0; i < fb.size(); ++i) {
        out[2 * i] = std::uint8_t(fb[i] >> 8);
        out[2 * i + 1] = std::uint8_t(fb[i]);
    }
    if (!write_file(args[2], out)) return fail("cannot write " + args[2]);
    std::printf("vdp1: %d primitives\n", prims);
    return 0;
}

// run --pairtest (D0007 check 3): at each race frame point of a 30 Hz run, the player's car object after one full step
// against the same after two half steps (tick 60) from the same snapshot and pads, word by word. A constant left in
// 30 Hz units shows as whole percents; the converted ones within a fraction of one.
struct PairTest {
    static constexpr std::uint32_t kCar = 0x060b0000, kWords = 0x600 / 4;
    // The CPU cars: the race objects 0x060B0600.. (0x400 apart) whose step callback is 0x06009e8c, 0x400 bytes each.
    static constexpr std::uint32_t kObjects = 0x060b0600, kObjectWords = 0x400 / 4, kCpuStep = 0x06009e8c;
    // The columns of pairtest.tsv: position, velocity, angles, angular velocities, speed, engine speed, steer,
    // throttle, slip, load transfer.
    static constexpr std::uint32_t kKeys[] = {24, 28, 32, 36, 40, 44, 12, 16, 20, 112, 116, 120, 148, 140, 168, 160, 152, 156,
                                              60, 64, 68, 72};  // four wheel compressions, before the paired copies
    bool on = false;
    std::uint64_t from = 0;
    int phase = 0;  // 0 the 30 Hz run; 1 the full step; 2 the two half steps
    int steps = 0;
    // --pairtest-ticks N: N whole ticks against 2N half steps (default 1). The wall depth +256 summed over each
    // window's steps (depth30 / depth60).
    int ticks = 1;
    std::int64_t pad_shift = 0;
    bool whole = false;  // --pairtest-whole: the second run in whole ticks too (the tool's own zero test)
    bool whole_ticks() const { return phase == 1 || (phase == 2 && whole); }
    std::int64_t depth30 = 0, depth60 = 0;
    std::shared_ptr<const stratos::sat::Snapshot> snap;
    std::array<std::int32_t, kWords> start{}, full{};
    std::array<std::array<std::int32_t, kObjectWords>, 8> cpu_start{}, cpu_full{};
    std::array<bool, 8> cpu_on{};
    // Per word, |half - full| / |full - start| at the points where the full step changed the word by at least
    // kMinChange: near 0 for a converted word, about 0.5 to 1 for one still in 30 Hz units. One set for the player's
    // car, one for the CPU cars together.
    static constexpr std::int64_t kMinChange = 64;
    struct Stats {
        std::vector<std::vector<float>> ratios;
        std::vector<std::int64_t> max_abs;
        std::vector<std::int64_t> pos;  // per point, the largest |half - full| of the position words
        std::vector<std::int64_t> words;  // every position word's |half - full| (AU's figures, D0007 step 1)
        double speed_rel = 0;           // the largest |half - full| / full of the speed above 0x1000
        std::uint64_t points = 0;
        explicit Stats(std::uint32_t words) : ratios(words), max_abs(words) {}
    };
    Stats car{kWords}, cpu{kObjectWords}, car_wall_stats{kWords}, cpu_wall_stats{kObjectWords};
    std::uint64_t points = 0, aborted = 0;
    std::ofstream tsv, cpu_tsv;

    static std::uint32_t object(int k) { return kObjects + 0x400 * std::uint32_t(k); }
    void begin(stratos::sat::Machine& m) {
        steps = 0;
        depth30 = depth60 = 0;
        for (std::uint32_t i = 0; i < kWords; ++i) start[i] = std::int32_t(m.mem.r32(kCar + 4 * i));
        for (int k = 0; k < 8; ++k) {
            cpu_on[k] = m.mem.r32(object(k)) == kCpuStep;
            for (std::uint32_t i = 0; i < kObjectWords; ++i) cpu_start[k][i] = std::int32_t(m.mem.r32(object(k) + 4 * i));
        }
    }
    // After the first half step: the wall depth +256 and the velocity.
    std::int32_t half1_depth = 0;
    std::array<std::int32_t, 3> half1_v{};
    void first_half(stratos::sat::Machine& m) {
        half1_depth = std::int32_t(m.mem.r32(kCar + 256));
        for (std::uint32_t k = 0; k < 3; ++k) half1_v[k] = std::int32_t(m.mem.r32(kCar + 36 + 4 * k));
    }
    void keep(stratos::sat::Machine& m) {
        for (std::uint32_t i = 0; i < kWords; ++i) full[i] = std::int32_t(m.mem.r32(kCar + 4 * i));
        for (int k = 0; k < 8; ++k)
            for (std::uint32_t i = 0; i < kObjectWords; ++i) cpu_full[k][i] = std::int32_t(m.mem.r32(object(k) + 4 * i));
    }
    // One object's words against its full step; `speed` the speed word's offset.
    static void add(Stats& s, stratos::sat::Machine& m, std::uint32_t base, const std::int32_t* st, const std::int32_t* fu,
                    std::uint32_t words, std::uint32_t speed) {
        ++s.points;
        std::int64_t pos = 0;
        for (std::uint32_t i = 0; i < words; ++i) {
            const std::int32_t a = fu[i], b = std::int32_t(m.mem.r32(base + 4 * i));
            const std::int64_t d = std::int64_t(std::int32_t(std::uint32_t(b) - std::uint32_t(a)));
            const std::int64_t size = d < 0 ? -d : d;
            if (size > s.max_abs[i]) s.max_abs[i] = size;
            if (i >= 24 / 4 && i <= 32 / 4) {
                pos = std::max(pos, size);
                s.words.push_back(size);
            }
            const std::int64_t change = std::llabs(std::int64_t(std::int32_t(std::uint32_t(a) - std::uint32_t(st[i]))));
            if (change >= kMinChange) s.ratios[i].push_back(float(double(size) / double(change)));
            if (i == speed / 4 && a > 0x1000) s.speed_rel = std::max(s.speed_rel, double(size) / double(a));
        }
        s.pos.push_back(pos);
    }
    void compare(stratos::sat::Machine& m, std::uint64_t field) {
        ++points;
        // A wall point: the player's deepest wall depth +256 or its wall wheels +246 set in the start, full or half
        // state; a CPU car's body pushes +100 / +108 set in any of them.
        const auto car_wall = [](std::int32_t w256, std::int32_t w244) { return w256 != 0 || ((w244 >> 8) & 0xff) != 0; };
        const bool wall = car_wall(start[64], start[61]) || car_wall(full[64], full[61]) ||
                          car_wall(std::int32_t(m.mem.r32(kCar + 256)), std::int32_t(m.mem.r32(kCar + 244)));
        add(wall ? car_wall_stats : car, m, kCar, start.data(), full.data(), kWords, 148);
        for (int k = 0; k < 8; ++k)
            if (cpu_on[k] && m.mem.r32(object(k)) == kCpuStep) {
                const std::uint32_t o = object(k);
                const bool hit = cpu_start[k][25] || cpu_start[k][27] || cpu_full[k][25] || cpu_full[k][27] ||
                                 m.mem.r32(o + 100) || m.mem.r32(o + 108);
                const auto state = std::uint16_t(cpu_start[k][258 / 4]);
                const auto end = m.mem.r16(o + 258);
                if (state == 0 && end == 0)
                    add(hit ? cpu_wall_stats : cpu, m, o, cpu_start[k].data(), cpu_full[k].data(), kObjectWords, 296);
                cpu_tsv << field << '\t' << k << '\t' << hit << '\t' << state << '\t'
                        << std::uint16_t(cpu_full[k][258 / 4]) << '\t' << end;
                for (std::uint32_t off : {24u, 28u, 32u, 40u, 60u, 64u, 68u, 72u, 112u, 120u})
                    cpu_tsv << '\t' << std::int32_t(m.mem.r32(o + off) - std::uint32_t(cpu_full[k][off / 4]));
                cpu_tsv << '\n';
            }
        tsv << field;
        for (std::uint32_t o : kKeys)
            tsv << '\t' << std::int32_t(std::uint32_t(m.mem.r32(kCar + o)) - std::uint32_t(full[o / 4]));
        // The wall flag, the wall depth +256 at the start and after the full step, and the speed |+36..+44| (from
        // the velocity, after the step) at the start, after the full step and after the two half steps.
        const auto speed = [](std::int32_t x, std::int32_t y, std::int32_t z) {
            return std::sqrt(double(x) * x + double(y) * y + double(z) * z);
        };
        tsv << '\t' << (wall ? 1 : 0) << '\t' << start[64] << '\t' << full[64] << '\t' << speed(start[9], start[10], start[11])
            << '\t' << speed(full[9], full[10], full[11]) << '\t'
            << speed(std::int32_t(m.mem.r32(kCar + 36)), std::int32_t(m.mem.r32(kCar + 40)), std::int32_t(m.mem.r32(kCar + 44)))
            << '\t' << half1_depth << '\t' << std::int32_t(m.mem.r32(kCar + 256)) << '\t'
            << speed(half1_v[0], half1_v[1], half1_v[2]);
        // The window's wall depth sums, and the half steps' position against the full steps' along the full run's
        // velocity (ahead > 0).
        const double fx = full[9], fz = full[11], fl = std::sqrt(fx * fx + fz * fz);
        const double dx = double(std::int32_t(m.mem.r32(kCar + 24) - std::uint32_t(full[6])));
        const double dz = double(std::int32_t(m.mem.r32(kCar + 32) - std::uint32_t(full[8])));
        tsv << '\t' << depth30 << '\t' << depth60 << '\t' << (fl > 0 ? (dx * fx + dz * fz) / fl : 0.0) << '\t'
            << full_counter << '\t' << full[6] << '\t' << full[8] << '\n';
    }
    // The 30 Hz run's own car at each of its frame points (pair30.tsv: counter, X, Z), to check the whole-tick
    // windows against it (equal when their pads are the run's).
    std::uint32_t full_counter = 0;
    std::ofstream run30, win;
    static double car_speed(stratos::sat::Machine& m) {
        const double x = std::int32_t(m.mem.r32(kCar + 36)), y = std::int32_t(m.mem.r32(kCar + 40)),
                     z = std::int32_t(m.mem.r32(kCar + 44));
        return std::sqrt(x * x + y * y + z * z);
    }
    // One row of the car: counter, X, Z, speed, wall depth +256, velocity X / Z; then the engine speed +140, the slip
    // +152, the gear +176 and the engine speed change +836 (D0007 worker BD's braking windows).
    static void car_row(std::ofstream& f, stratos::sat::Machine& m) {
        f << m.mem.r32(0x060aa168) << '\t' << std::int32_t(m.mem.r32(kCar + 24)) << '\t'
          << std::int32_t(m.mem.r32(kCar + 32)) << '\t' << car_speed(m) << '\t' << std::int32_t(m.mem.r32(kCar + 256))
          << '\t' << std::int32_t(m.mem.r32(kCar + 36)) << '\t' << std::int32_t(m.mem.r32(kCar + 44)) << '\t'
          << std::int32_t(m.mem.r32(kCar + 140)) << '\t' << std::int32_t(m.mem.r32(kCar + 152)) << '\t'
          << std::int16_t(m.mem.r16(kCar + 176)) << '\t' << std::int32_t(m.mem.r32(kCar + 836));
    }
    void log30(stratos::sat::Machine& m) {
        car_row(run30, m);
        run30 << '\n';
    }
    // --pairtest-windows: no full-step run; each window's 2N half steps from the 30 Hz run's frame point, their end
    // (pairwin.tsv: start counter, the end's car row, the windows' depth sum) to compare with pair30.tsv.
    bool windows = false;
    std::uint32_t start_counter = 0;
    void window_row(stratos::sat::Machine& m) {
        win << start_counter << '\t';
        car_row(win, m);
        win << '\t' << depth60 << '\n';
    }
    static void report(const char* what, const Stats& s) {
        if (s.points == 0) return;
        // The words the full step changes at a tenth of the points at least, by their median |half - full| / |full -
        // start|.
        std::vector<std::uint32_t> order;
        const std::uint32_t words = std::uint32_t(s.ratios.size());
        std::vector<float> median(words), p90(words);
        for (std::uint32_t i = 0; i < words; ++i) {
            std::vector<float> r = s.ratios[i];
            if (r.empty() || r.size() * 10 < s.points) continue;
            std::sort(r.begin(), r.end());
            median[i] = r[r.size() / 2];
            p90[i] = r[r.size() * 9 / 10];
            order.push_back(i);
        }
        std::sort(order.begin(), order.end(), [&](std::uint32_t x, std::uint32_t y) { return median[x] > median[y]; });
        std::printf("pairtest: %s, %llu object steps\n", what, static_cast<unsigned long long>(s.points));
        std::printf("pairtest: offset  median  90%%  |half - full| / |full - start| (points)  largest |half - full|\n");
        for (const std::uint32_t i : order)
            std::printf("pairtest: +0x%03X  %7.4f  %7.4f  (%zu)  %lld\n", i * 4, median[i], p90[i], s.ratios[i].size(),
                        static_cast<long long>(s.max_abs[i]));
        std::vector<std::int64_t> pos = s.pos;
        std::sort(pos.begin(), pos.end());
        const auto at = [&pos](double p) { return pos[std::size_t(p * double(pos.size() - 1))]; };
        const std::uint64_t over = std::uint64_t(std::count_if(pos.begin(), pos.end(), [](std::int64_t v) { return v > 0x100; }));
        std::printf("pairtest: %s position |half - full|: median %lld, 90%% %lld, 99%% %lld, largest 0x%llX; over 0x100 at "
                    "%llu of %zu (%.1f%%)\n",
                    what, static_cast<long long>(at(0.5)), static_cast<long long>(at(0.9)), static_cast<long long>(at(0.99)),
                    static_cast<unsigned long long>(pos.back()), static_cast<unsigned long long>(over), pos.size(),
                    100.0 * double(over) / double(pos.size()));
        std::vector<std::int64_t> pooled = s.words;
        std::sort(pooled.begin(), pooled.end());
        const auto wat = [&pooled](double p) { return pooled[std::size_t(p * double(pooled.size() - 1))]; };
        std::printf("pairtest: %s position words (X, Y, Z pooled, as D0007 step 1): median %lld, 90%% %lld, 99%% %lld\n", what,
                    static_cast<long long>(wat(0.5)), static_cast<long long>(wat(0.9)), static_cast<long long>(wat(0.99)));
        std::printf("pairtest: %s check 3: positions within 1/256 unit (0x100): %s (largest 0x%llX); speed within 0.1%%: %s "
                    "(largest %.4f%%)\n",
                    what, pos.back() <= 0x100 ? "yes" : "NO", static_cast<unsigned long long>(pos.back()),
                    s.speed_rel <= 0.001 ? "yes" : "NO", s.speed_rel * 100.0);
    }
    void summary() const {
        std::printf("pairtest: %llu frame points (%llu cut short by the scene's end)\n",
                    static_cast<unsigned long long>(points), static_cast<unsigned long long>(aborted));
        report("player car, no wall", car);
        report("player car, wall", car_wall_stats);
        report("CPU cars (driving), no push", cpu);
        report("CPU cars (driving), body push", cpu_wall_stats);
    }
};

int run(ChdDisc& disc, const Iso9660& iso, const std::vector<std::string>& args) {
    std::uint64_t fields = 0;
    std::vector<std::uint64_t> dumps;
    std::vector<EventDump> event_dumps;
    stratos::app::InputScript input;
    std::int64_t input_offset = 0;
    std::string autodrive_out, record_out;
    bool autodrive_p2 = false;
    bool cars_log = false;
    stratos::app::AutoDriveTuning tuning;
    stratos::app::EventClock align;
    std::uint64_t shot_every = 0;
    std::uint64_t shot_from = 0, shot_to = 0;  // --shot-range A,B: a frame every field from A to B
    int resolution = stratos::gfx::kResolutionOriginal;  // frames: --resolution Nx (D0005); never from stratos.ini
    double wide_aspect = 0;  // --aspect W:H (D0005): 0 = the 4:3 picture, no capture
    int hud = 0;             // --hud (host::Settings::hud)
    int run_renderer = 0;    // --renderer (host::Settings::renderer): saturn unless asked, so frames stay as they were
    int run_depth = 0;  // --depth (host::Settings::depth): the modern renderer's depth path
    int run_texture_filter = 0;  // --texture-filter (host::Settings::texture_filter): the modern renderer's filter
    int run_anisotropy = 8;      // --anisotropy (host::Settings::anisotropy): with --texture-filter anisotropic
    int run_geometry = 1;        // --geometry (host::Settings::geometry): float (default) or game (D0005 step 4)
    bool run_hw = false;  // --hw: frames on the hardware adapter
    int run_draw_distance = 1;  // --draw-distance (host::Settings::draw_distance): with --renderer modern
    int frame_height = 0;    // --height N: --aspect frames N lines high (else the display's times --resolution)
    // --display crt (D0005): each --aspect frame also through the CRT pass at --crt-output N lines (default 2160),
    // frame_<field>_crt.ppm; --crt-phases N: the beam simulation at N refreshes a field (a fraction, as play's 4.004)
    // instead, the field's refreshes as host::BeamClock gives them, frame_<field>_s<k>.ppm (k from 0 in the field);
    // --crt-miss K: every K-th refresh is missed (not written; the next has span 2); --crt-beam-brightness 25..100.
    stratos::gfx::Display run_display;
    int crt_output = 2160, crt_miss = 0;
    double crt_phases = 0;
    stratos::gfx::Image crt_prev;
    std::uint64_t crt_prev_field = ~0ull, crt_refresh = 0;
    stratos::host::BeamClock crt_clock;
    std::uint64_t wide_centre_checked = 0, wide_centre_equal = 0, wide_centre_replaced_dots = 0;
    std::uint64_t wide_inside_2d = 0, wide_modern_polys = 0;  // --renderer modern: the census and the polygons drawn
    stratos::app::WideStats wide_stats;
    std::string saveram = kDefaultSaveRam;
    fs::path out = "local/run";
    struct {
        std::uint64_t from = 0, fields = 0, at = 0;
        std::shared_ptr<const stratos::sat::Snapshot> snap;
        std::shared_ptr<stratos::sat::Snapshot> first;
        bool done = false, ok = false;
    } snapcheck;
    struct Watch {
        std::uint32_t address = 0;
        int size = 1;
        std::uint32_t last = 0;
        bool seen = false;
    };
    std::vector<Watch> watches;
    struct Hold {
        std::uint32_t address = 0;
        int size = 1;
        std::uint32_t value = 0;
    };
    std::vector<Hold> holds;
    auto& m = stratos::sat::machine();
    // --tick 60 (D0007): one-player races at 60 steps a second; --full-step: the one-field loop with every rate
    // helper the identity (the game at twice its speed; check 2), the script's frames then taken two a race field.
    // --pairtest F (check 3): from field F, at each race frame point of the (30 Hz) run, one full step and, from the
    // same snapshot and pads, two half steps; the car objects compared word by word (pairtest.tsv, a summary).
    int run_tick = 30;
    std::map<std::uint64_t, int> tick_at;  // --tick-at F,T (repeatable): the tick T from field F
    bool field_log = false;  // --field-log: DIR/fields.tsv
    bool full_step = false;
    std::uint64_t input_extra = 0;  // with --full-step: script frames skipped in race fields
    PairTest pair;
    for (std::size_t i = 1; i < args.size(); ++i) {
        const std::string& a = args[i];
        const bool has = i + 1 < args.size();
        if (a == "--fields" && has) fields = std::stoull(args[++i]);
        else if (a == "--tick" && has) {
            if (!stratos::host::parse_tick(args[++i], run_tick)) return fail("run: --tick is 30 or 60");
        } else if (a == "--tick-at" && has) {
            const auto parts = split_list(args[++i]);
            int value = 30;
            if (parts.size() != 2 || !stratos::host::parse_tick(parts[1], value))
                return fail("run: --tick-at is F,30 or F,60");
            tick_at[std::stoull(parts[0])] = value;
        } else if (a == "--field-log") field_log = true;
        else if (a == "--full-step") full_step = true;
        else if (a == "--pairtest" && has) {
            pair.on = true;
            pair.from = std::stoull(args[++i]);
        } else if (a == "--pairtest-ticks" && has) {
            pair.ticks = std::max(1, std::atoi(args[++i].c_str()));
        } else if (a == "--pairtest-whole") {
            pair.whole = true;
        } else if (a == "--pairtest-windows") {
            pair.windows = true;
        } else if (a == "--pairtest-pad-shift" && has) {
            pair.pad_shift = std::atoi(args[++i].c_str());
        }
        else if (a == "--out" && has) out = args[++i];
        else if (a == "--resolution" && has) {
            if (!stratos::host::parse_resolution(args[++i], resolution) || resolution == stratos::gfx::kResolutionWindow)
                return fail("run: --resolution is original or 1x..8x");
        } else if (a == "--aspect" && has) {  // the enhanced widescreen (D0005): the capture on, wide frames
            if (!stratos::host::parse_aspect(args[++i], wide_aspect) || wide_aspect <= 0)
                return fail("run: --aspect is W:H");
        } else if (a == "--hud" && has) {
            if (!stratos::host::parse_hud(args[++i], hud)) return fail("run: --hud is race, fixed or stretch");
        } else if (a == "--renderer" && has) {  // with --aspect: saturn (default here) or modern (D0005 decision 8)
            if (!stratos::host::parse_renderer(args[++i], run_renderer)) return fail("run: --renderer is saturn or modern");
        } else if (a == "--draw-distance" && has) {  // with --renderer modern: full (default), extended or game
            if (!stratos::host::parse_draw_distance(args[++i], run_draw_distance))
                return fail("run: --draw-distance is game, extended or full");
        } else if (a == "--hw") {  // frames on the hardware adapter, not WARP (a developer's comparison; not for tests)
            run_hw = true;
        } else if (a == "--depth" && has) {  // with --renderer modern: auto (default), rov or fallback
            if (!stratos::host::parse_depth(args[++i], run_depth)) return fail("run: --depth is auto, rov or fallback");
        } else if (a == "--texture-filter" && has) {  // with --renderer modern: nearest (default), bilinear, anisotropic
            if (!stratos::host::parse_texture_filter(args[++i], run_texture_filter))
                return fail("run: --texture-filter is nearest, bilinear or anisotropic");
        } else if (a == "--anisotropy" && has) {  // with --texture-filter anisotropic: 2..16 taps at most (default 8)
            if (!stratos::host::parse_anisotropy(args[++i], run_anisotropy)) return fail("run: --anisotropy is 2..16");
        } else if (a == "--geometry" && has) {  // with --renderer modern and full draw distance: game (default) or float
            if (!stratos::host::parse_geometry(args[++i], run_geometry)) return fail("run: --geometry is game or float");
        } else if (a == "--height" && has) {  // with --aspect: frames this many lines high (the width by the aspect)
            frame_height = std::atoi(args[++i].c_str());
        } else if (a == "--display" && has) {  // with --aspect: crt adds the CRT pass's frame (D0005)
            if (!stratos::host::parse_display(args[++i], run_display.mode)) return fail("run: --display is sharp or crt");
        } else if (a == "--crt-mask" && has) {
            if (!stratos::host::parse_crt_mask(args[++i], run_display.mask))
                return fail("run: --crt-mask is aperture, slot, shadow or none");
        } else if (a == "--crt-strength" && has) {
            int s = 0;
            if (!stratos::host::parse_crt_strength(args[++i], s)) return fail("run: --crt-strength is 0..100");
            run_display.strength = float(s) / 100.0f;
        } else if (a == "--crt-output" && has) {  // the CRT frame's output height in pixels (width by --aspect)
            crt_output = std::max(64, std::atoi(args[++i].c_str()));
        } else if (a == "--crt-phases" && has) {  // the beam simulation's refreshes a field (a fraction, 1..16)
            crt_phases = std::clamp(std::atof(args[++i].c_str()), 0.0, 16.0);
            if (crt_phases > 0 && crt_phases < 1) return fail("run: --crt-phases is 1..16 (0: off)");
        } else if (a == "--crt-miss" && has) {  // with --crt-phases: every K-th refresh missed (the next has span 2)
            crt_miss = std::max(0, std::atoi(args[++i].c_str()));
        } else if (a == "--crt-beam-brightness" && has) {  // with --crt-phases: the beam's gain, 25..100 (default 100)
            int b = 0;
            if (!stratos::host::parse_crt_beam_brightness(args[++i], b)) return fail("run: --crt-beam-brightness is 25..100");
            run_display.brightness = float(b) / 100.0f;
        } else if (a == "--trace-calls") m.trace_calls = true;
        else if (a == "--dump-at" && has) {
            for (const std::string& f : split_list(args[++i])) dumps.push_back(std::stoull(f));
        } else if (a == "--dump-at-event" && has) {
            for (const std::string& e : split_list(args[++i])) {
                EventDump d;
                const std::size_t plus = e.find('+');
                d.state = e.substr(0, plus);
                if (plus != std::string::npos) d.after = std::stoull(e.substr(plus + 1));
                event_dumps.push_back(d);
            }
        } else if (a == "--input" && has) {
            std::string error;
            if (!stratos::app::load_input_script(args[++i], input, error)) return fail(error);
        } else if (a == "--input-offset" && has) {
            input_offset = std::stoll(args[++i]);
        } else if (a == "--input-align" && has) {
            std::string error;
            if (!align.load(args[++i], error)) return fail(error);
        } else if (a == "--cars-log") {
            cars_log = true;
        } else if (a == "--autodrive" && has) {
            autodrive_out = args[++i];
        } else if (a == "--autodrive-p2") {
            autodrive_p2 = true;
        } else if (a == "--record" && has) {
            record_out = args[++i];
        } else if (a == "--autodrive-tuning" && has) {
            std::string error;
            if (!stratos::app::AutoDrive::parse_tuning(args[++i], tuning, error)) return fail(error);
        } else if (a == "--shot-every" && has) {
            shot_every = std::stoull(args[++i]);
        } else if (a == "--shot-range" && has) {
            const auto parts = split_list(args[++i]);
            if (parts.size() != 2) return usage();
            shot_from = std::stoull(parts[0]);
            shot_to = std::stoull(parts[1]);
        } else if (a == "--saveram" && has) {
            saveram = args[++i];
        } else if (a == "--watch" && has) {
            for (const std::string& item : split_list(args[++i])) {
                const std::size_t colon = item.find(':');
                if (colon == std::string::npos) return usage();
                watches.push_back({std::uint32_t(std::stoul(item.substr(0, colon), nullptr, 16)),
                                   std::stoi(item.substr(colon + 1))});
            }
        } else if (a == "--hold" && has) {
            for (const std::string& item : split_list(args[++i])) {
                const std::size_t colon = item.find(':'), eq = item.find('=');
                if (colon == std::string::npos || eq == std::string::npos || eq < colon) return usage();
                const int size = std::stoi(item.substr(colon + 1, eq - colon - 1));
                if (size != 1 && size != 2 && size != 4) return usage();
                holds.push_back({std::uint32_t(std::stoul(item.substr(0, colon), nullptr, 16)), size,
                                 std::uint32_t(std::stoul(item.substr(eq + 1), nullptr, 0))});
            }
        } else if (a == "--snapcheck" && has) {
            const auto parts = split_list(args[++i]);
            if (parts.size() != 2) return usage();
            snapcheck.from = std::stoull(parts[0]);
            snapcheck.fields = std::stoull(parts[1]);
        } else if (a == "--quirks" && has) {  // oracle-comparison runs only (game/quirks.h)
            if (std::string error; !stratos::game::load_stack_quirks(args[++i], error)) return fail(error);
        } else {
            return usage();
        }
    }
    if (std::string error; !stratos::game::bup_load_image(saveram, error)) return fail(error);
    fs::create_directories(out);
    std::unique_ptr<stratos::app::AutoDrive> driver;
    if (!autodrive_out.empty()) driver = std::make_unique<stratos::app::AutoDrive>(tuning);
    // --autodrive-p2: a second driver for player 2 in the 2-player race (pad 2 is otherwise 0 once the script ends).
    std::unique_ptr<stratos::app::AutoDrive> driver2;
    if (driver && autodrive_p2) {
        driver2 = std::make_unique<stratos::app::AutoDrive>(tuning);
        driver2->drive_player2();
    }
    // --record: the pads this run used, in its own fields (an input script re-anchored with --input-align, re-timed
    // for the current exe). Only the driver's recorder is used, never its driving.
    std::unique_ptr<stratos::app::AutoDrive> recorder;
    if (!record_out.empty()) recorder = std::make_unique<stratos::app::AutoDrive>(tuning);
    const std::int64_t script_end = input.frames.empty() ? -1 : std::int64_t(input.frames.rbegin()->first);
    auto write_driver = [&] {
        if (std::string error; driver && !driver->write(autodrive_out, error)) std::fprintf(stderr, "run: %s\n", error.c_str());
        if (std::string error; recorder && !recorder->write(record_out, error)) std::fprintf(stderr, "run: %s\n", error.c_str());
    };
    // A run that stops (an unported function, a fatal error) leaves its work RAM as wramh_stop.bin /
    // wraml_stop.bin, so the state up to the stop can be compared with the oracle.
    stratos::core::install_crash_handler("local/logs", [out] {
        auto& mm = stratos::sat::machine();
        write_file(out / "wramh_stop.bin", mm.mem.wram_h);
        write_file(out / "wraml_stop.bin", mm.mem.wram_l);
        return "field: " + std::to_string(mm.field) + "\nrecent calls:" + mm.recent_calls() + "\n";
    });
    m.stop_at_field = fields;
    std::ofstream scenes(out / "scenes.tsv");
    scenes << "frame\told\tnew\n";
    std::string last_state;
    std::ofstream handlers(out / "handlers.tsv");
    handlers << "frame\told\tnew\n";
    std::string last_handler;
    // The race frame counter's changes, as trace.lua's counters.tsv: "<state>#<times entered>@<value>".
    std::ofstream counters(out / "counters.tsv");
    counters << "frame\tkey\n";
    std::map<std::string, int> entered;
    std::uint32_t last_counter = 0;
    bool counter_seen = false;
    // --cars-log: the car objects 0x060B0000..0x060B3FFF in the last field before each counter change in a race
    // (DIR/cars.bin).
    std::ofstream cars;
    std::vector<char> cars_prev;
    std::ofstream watch_log;
    if (!watches.empty()) {
        watch_log.open(out / "watch.tsv");
        watch_log << "frame\taddress\tvalue\n";
    }
    if (cars_log) cars.open(out / "cars.bin", std::ios::binary);
    std::ofstream fields_log;
    if (field_log) {
        fields_log.open(out / "fields.tsv");
        fields_log << "field\tscene\tmode\ttick\tone_field\tsub\tcounter\tx\ty\tz\tyaw\tpad\tmoving\tstate\tvdp1\n";
    }
    auto dump = [&](stratos::sat::Machine& mm) {
        const std::string f = std::to_string(mm.field);
        write_file(out / ("wramh_" + f + ".bin"), mm.mem.wram_h);
        write_file(out / ("wraml_" + f + ".bin"), mm.mem.wram_l);
        write_file(out / ("vdp1_" + f + ".bin"), mm.mem.vdp1_vram);
        write_file(out / ("vdp2_" + f + ".bin"), mm.mem.vdp2_vram);
        write_file(out / ("cram_" + f + ".bin"), mm.mem.vdp2_cram);
        write_file(out / ("vdp2regs_" + f + ".bin"), mm.mem.device_at(0x05F80000)->regs());
        write_file(out / ("vdp1regs_" + f + ".bin"), mm.mem.device_at(0x05D00000)->regs());
        write_file(out / ("soundram_" + f + ".bin"), mm.mem.sound_ram);  // the driver's command log is at 0x800
        // The VDP2 state frame_<field>.ppm shows: latched at the field's vblank-out (sat::Machine::display). The
        // files above are the state after the field's vblank-in, which the next field's picture starts from.
        write_file(out / ("vdp2disp_" + f + ".bin"), mm.display.vram);
        write_file(out / ("cramdisp_" + f + ".bin"), mm.display.cram);
        write_file(out / ("vdp2regsdisp_" + f + ".bin"), mm.display.regs);
    };
    // Frames: the VDP2 display of the live devices, rendered on WARP (same output on every machine).
    std::unique_ptr<stratos::gfx::Renderer> renderer;
    SpriteLayer sprites;
    auto shot = [&](stratos::sat::Machine& mm) {
        std::string error;
        if (!renderer) {
            renderer = stratos::gfx::Renderer::create(!run_hw, error);
            // --renderer modern: its 2D screens as quads too (D0005 decision 8).
            if (renderer && wide_aspect > 0 && run_renderer == 1) renderer->set_modern_2d(true);
            if (renderer) renderer->set_depth_mode(run_depth);
            if (renderer) renderer->set_texture_filter(run_texture_filter, run_anisotropy);
        }
        stratos::gfx::Image image;
        bool ok = false;
        int crt_dots = 0, crt_lines = 0;  // the shown display's size (the CRT pass's dots and scanlines)
        if (wide_aspect > 0 && renderer) {  // --aspect (D0005): the widescreen picture at --resolution (1x default)
            const int n = resolution >= 1 ? resolution : 1;
            stratos::gfx::Vdp1View vdp1;
            std::uint64_t key = 0;
            const bool has_vdp1 = stratos::app::shown_vdp1(mm, vdp1, key);
            const stratos::gfx::Vdp2View view = stratos::app::field_picture(mm, sprites, nullptr);
            int w = 0, h = 0;
            stratos::gfx::display_size(view.regs, w, h);
            const int margin = stratos::app::wide_margin(w, wide_aspect);
            stratos::gfx::Vdp1Wide wd;
            const bool modern = run_renderer == 1;
            // --height: the picture N lines high, as wide as its aspect ((4/3) (w + 2 margin) / w) makes it.
            const auto frame_size = [&](int dots, int& W, int& H) {
                W = dots * n, H = h * n;
                if (frame_height > 0)
                    H = frame_height, W = int(std::lround(double(frame_height) * (4.0 / 3.0) * double(dots) / double(w)));
            };
            if (has_vdp1 && modern &&
                stratos::app::build_wide(vdp1.vram, view, w, h, margin, hud, wd, &wide_stats, true)) {
                int W = 0, H = 0;
                frame_size(w + 2 * margin, W, H);
                crt_dots = w + 2 * margin, crt_lines = h;
                ok = renderer->compose_scaled(view, &vdp1, key, W, H, image, error, &wd);
                wide_inside_2d += std::uint64_t(wd.inside_2d);
                std::uint64_t seen = 0;
                for (const auto& p : wd.polys) seen += p.seen;
                wide_modern_polys += seen;
            } else if (has_vdp1 && !modern && margin > 0 &&
                       stratos::app::build_wide(vdp1.vram, view, w, h, margin, hud, wd, &wide_stats)) {
                ok = renderer->compose_scaled(view, &vdp1, key, (w + 2 * margin) * n, h * n, image, error, &wd);
                // The 4:3 centre against the scaled 4:3 picture, with the HUD fixed (centred): must be equal.
                stratos::gfx::Vdp1Wide fixed = wd;
                fixed.hud = 1;
                stratos::gfx::Image a, b;
                if (renderer->compose_scaled(view, &vdp1, key, (w + 2 * margin) * n, h * n, a, error, &fixed) &&
                    renderer->compose_scaled(view, &vdp1, key, w * n, h * n, b, error)) {
                    // Dots of the polygons the game cut at its edges and the widened picture redraws whole
                    // (Vdp1Wide::replace) may differ: those are counted apart.
                    std::vector<std::uint8_t> masked(std::size_t(b.width) * b.height, 0);
                    for (const auto& r : fixed.replaced_boxes)
                        for (int y = std::max(0, r[1] * n - 1); y <= std::min(b.height - 1, (r[3] + 1) * n); ++y)
                            for (int x = std::max(0, r[0] * n - 1); x <= std::min(b.width - 1, (r[2] + 1) * n); ++x)
                                masked[std::size_t(y) * b.width + x] = 1;
                    std::uint64_t differ = 0;
                    for (int y = 0; y < b.height; ++y)
                        for (int x = 0; x < b.width; ++x)
                            for (int c = 0; c < 3; ++c)
                                if (a.rgb[(std::size_t(y) * a.width + x + margin * n) * 3 + c] !=
                                    b.rgb[(std::size_t(y) * b.width + x) * 3 + c]) {
                                    if (masked[std::size_t(y) * b.width + x]) ++wide_centre_replaced_dots;
                                    else ++differ;
                                    break;
                                }
                    ++wide_centre_checked;
                    if (differ == 0) ++wide_centre_equal;
                    else {
                        std::printf("wide: field %llu: %llu centre dots differ from the 4:3 picture\n",
                                    static_cast<unsigned long long>(mm.field), static_cast<unsigned long long>(differ));
                        const std::string f = std::to_string(mm.field);
                        stratos::gfx::write_ppm((out / ("centre_wide_" + f + ".ppm")).string(), a);
                        stratos::gfx::write_ppm((out / ("centre_43_" + f + ".ppm")).string(), b);
                    }
                }
            } else {
                int W = 0, H = 0;
                frame_size(w, W, H);
                crt_dots = w, crt_lines = h;
                if (modern && has_vdp1) {  // a 2D screen's 3D models (car select's cars)
                    std::vector<stratos::gfx::Vdp1Poly3D> models;
                    stratos::app::menu_models(vdp1.vram, models);
                    renderer->set_quad_models(models);
                }
                ok = renderer->compose_scaled(view, has_vdp1 ? &vdp1 : nullptr, key, W, H, image, error);
            }
        } else if (resolution >= 1 && renderer) {  // --resolution Nx (D0005): the scaled picture
            stratos::gfx::Vdp1View vdp1;
            std::uint64_t key = 0;
            const bool has_vdp1 = stratos::app::shown_vdp1(mm, vdp1, key);
            const stratos::gfx::Vdp2View view = stratos::app::field_picture(mm, sprites, nullptr);
            int w = 0, h = 0;
            stratos::gfx::display_size(view.regs, w, h);
            ok = renderer->compose_scaled(view, has_vdp1 ? &vdp1 : nullptr, key, w * resolution, h * resolution, image,
                                          error);
        } else if (renderer) {
            ok = renderer->compose(stratos::app::field_picture(mm, sprites, renderer.get()), image, error);
        }
        if (!ok) {
            std::fprintf(stderr, "run: no frame at field %llu: %s\n", static_cast<unsigned long long>(mm.field),
                         error.c_str());
            return;
        }
        stratos::gfx::write_ppm((out / ("frame_" + std::to_string(mm.field) + ".ppm")).string(), image);
        if (run_display.mode == stratos::gfx::kDisplayCrt && crt_lines > 0) {  // --display crt (D0005)
            const int oh = crt_output, ow = int(std::lround(double(crt_output) * wide_aspect));
            // The picture's display aspect: 4:3 for the display's own width, wider by its margins.
            int w = 0, h = 0;
            stratos::gfx::display_size(stratos::app::field_picture(mm, sprites, nullptr).regs, w, h);
            const double shown = (4.0 / 3.0) * double(crt_dots) / double(w);
            const stratos::gfx::Viewport fit = stratos::gfx::fit_viewport({ow, oh, shown});
            const stratos::gfx::Viewport vp{std::floor(fit.x + 0.5f), std::floor(fit.y + 0.5f),
                                            std::floor(fit.width + 0.5f), std::floor(fit.height + 0.5f)};
            const stratos::gfx::Image* prev = crt_prev_field + 1 == mm.field ? &crt_prev : nullptr;
            // The beam's refreshes of this field on play's clock (a run of consecutive fields shares one).
            if (crt_phases > 0) {
                if (!prev) {
                    crt_clock = stratos::host::BeamClock(crt_phases), crt_refresh = 0;
                    // A whole number is play's integer lock (D0005 "CRT beam, integer lock"): --crt-miss follows its
                    // miss rule (one missed refresh: span 2 less the repeat).
                    if (crt_phases >= 2 && crt_phases == std::floor(crt_phases)) crt_clock.lock(int(crt_phases));
                }
                crt_clock.start_field();
            }
            for (int k = 0; crt_phases > 0 ? crt_clock.has_refresh() : k < 1; ++k) {
                stratos::gfx::Display d = run_display;
                d.subframes = float(crt_phases);
                if (crt_phases <= 0) d.brightness = 1.0f;
                stratos::host::BeamClock::Refresh r;
                if (crt_phases > 0) {
                    if (crt_miss > 0 && ++crt_refresh % std::uint64_t(crt_miss) == 0) crt_clock.miss(1);
                    r = crt_clock.take();
                }
                stratos::gfx::Image crt;
                if (!renderer->crt_resample(image, prev, crt_dots, crt_lines, ow, oh, vp, d,
                                            stratos::app::beam_refresh(r), crt, error)) {
                    std::fprintf(stderr, "run: no CRT frame at field %llu: %s\n", (unsigned long long)mm.field,
                                 error.c_str());
                    break;
                }
                const std::string name = "frame_" + std::to_string(mm.field) +
                                         (crt_phases > 0 ? "_s" + std::to_string(k) : std::string("_crt")) + ".ppm";
                stratos::gfx::write_ppm((out / name).string(), crt);
            }
            crt_prev = image;
            crt_prev_field = mm.field;
        }
    };
    // --aspect: the capture (read-only, D0004 decision 2) and the check of the host clipper against the game's own
    // output on every sealed frame.
    stratos::game::wide::set_capture(wide_aspect > 0);
    // --renderer modern: the host-drawn geometry (the culled scenery; with full distance the whole course), and the
    // check of the host's polygons against the game's own.
    stratos::game::wide::set_host_draw(wide_aspect > 0 && run_renderer == 1, run_draw_distance != 0, wide_aspect);
    stratos::game::wide::set_reach(stratos::game::wide::reach_of(run_draw_distance));
    stratos::game::wide::set_host_check(wide_aspect > 0 && run_renderer == 1);
    stratos::game::wide::set_side_check(wide_aspect > 0);  // (its count printed below; play leaves it off)
    stratos::game::wide::set_float_geometry(wide_aspect > 0 && run_renderer == 1 && run_geometry == 1);
    std::uint64_t wide_seen = 0;
    stratos::game::wide::CheckCounts wide_counts;
    stratos::game::wide::ViewCounts view_counts;
    std::uint64_t wide_polygons = 0, wide_frames = 0;
    // Pads for the field about to run. Script frames are oracle frames: with --input-align, the oracle frame
    // the same fields after the same scene/mode state; else field + offset. In a race an oracle script's pads are
    // played one field late (InputScript::race_lag). With --full-step a race field stands for two.
    auto set_pads = [&](stratos::sat::Machine& mm) {
        if (full_step && mm.rate.one_field) ++input_extra;
        const std::uint32_t scene = mm.mem.r32(0x060a001c);
        const bool race = scene == 0x06011170 || scene == 0x06011108;
        // (the pair test's whole ticks, a field each: the 30 Hz run's pads, two fields a tick)
        const std::int64_t pair_extra =
            pair.on && pair.whole_ticks() ? std::int64_t(mm.field) - std::int64_t(pair.snap->field) + pair.pad_shift : 0;
        const std::int64_t frame = (align.loaded() ? align.oracle_frame(mm.field) : std::int64_t(mm.field) + input_offset) +
                                   std::int64_t(input_extra) + pair_extra - (race ? input.race_lag() : 0);
        mm.pad = frame >= 0 ? input.at(std::uint64_t(frame)) : std::array<std::uint16_t, 2>{};
        return frame;
    };
    m.rate.tick = std::uint8_t(run_tick);
    m.rate.full_step = full_step;
    if (pair.on) {
        if (run_tick != 30 || full_step) return fail("run: --pairtest runs at --tick 30");
        pair.tsv.open(out / "pairtest.tsv");
        pair.cpu_tsv.open(out / "paircpu.tsv");
        pair.cpu_tsv << "field\tcar\tpush\tstart\tfull\thalves\t+24\t+28\t+32\t+40\t+60\t+64\t+68\t+72\t+112\t+120\n";
        pair.tsv << "field";
        for (std::uint32_t o : PairTest::kKeys) pair.tsv << "\t+" << o;
        pair.tsv << "\twall\tdepth_start\tdepth_full\tv_start\tv_full\tv_half\tdepth_h1\tdepth_h2\tv_h1\tdepth30\tdepth60"
                    "\tahead\tcounter\tx_full\tz_full\n";
        pair.run30.open(out / "pair30.tsv");
        if (pair.windows) pair.win.open(out / "pairwin.tsv");
        // A restore goes on at the rate of its phase: the 30 Hz run (0) or the two half steps (2).
        m.on_restore = [&pair](stratos::sat::Machine& mm) {
            mm.rate.one_field = pair.phase != 0;
            mm.rate.full_step = pair.phase == 2 && pair.whole;
            mm.rate.sub = 0;
        };
    }
    m.on_field = [&](stratos::sat::Machine& mm) {
        if (pair.on && pair.phase != 0) {
            // A step of the pair test: at its frame point the car is kept (the full step) or compared (the second
            // half step), then the snapshot is restored. Nothing else is logged for these fields.
            if (mm.mem.r32(0x060a001c) != 0x06011170) {
                ++pair.aborted;
                pair.phase = 0;
                throw stratos::sat::RestoreRun{pair.snap};
            }
            if (stratos::game::at_frame_point(mm)) {
                if (pair.phase == 1) {
                    pair.depth30 += std::int32_t(mm.mem.r32(PairTest::kCar + 256));
                    if (++pair.steps < pair.ticks) {
                        set_pads(mm);
                        return;
                    }
                    pair.keep(mm);
                    pair.full_counter = mm.mem.r32(0x060aa168);
                    pair.phase = 2;
                    pair.steps = 0;
                    throw stratos::sat::RestoreRun{pair.snap};
                }
                pair.depth60 += std::int32_t(mm.mem.r32(PairTest::kCar + 256));
                if (pair.steps == 0) pair.first_half(mm);
                if (++pair.steps == (pair.whole ? 1 : 2) * pair.ticks) {
                    if (pair.windows) pair.window_row(mm);
                    else pair.compare(mm, pair.snap->field);
                    pair.phase = 0;
                    throw stratos::sat::RestoreRun{pair.snap};
                }
            }
            set_pads(mm);
            return;
        }
        if (const auto t = tick_at.find(mm.field); t != tick_at.end()) mm.rate.tick = std::uint8_t(t->second);
        if (field_log) {
            std::uint64_t h = 0xcbf29ce484222325ull;  // FNV-1a over VDP1 RAM's 64-bit words
            const auto& v = mm.mem.vdp1_vram;
            for (std::size_t k = 0; k + 8 <= v.size(); k += 8) {
                std::uint64_t w = 0;
                std::memcpy(&w, v.data() + k, 8);
                h = (h ^ w) * 0x100000001b3ull;
            }
            constexpr std::uint32_t car = 0x060b0000;
            char line[256];
            std::snprintf(line, sizeof line, "%llu\t%08x\t%02x\t%d\t%d\t%d\t%08x\t%d\t%d\t%d\t%d\t%04x\t%d\t%d\t%016llx\n",
                          static_cast<unsigned long long>(mm.field), mm.mem.r32(0x060a001c), mm.mem.r8(0x060aa807),
                          int(mm.rate.tick), int(mm.rate.one_field), int(mm.rate.sub), mm.mem.r32(0x060aa168),
                          std::int32_t(mm.mem.r32(car + 24)), std::int32_t(mm.mem.r32(car + 28)),
                          std::int32_t(mm.mem.r32(car + 32)), std::int32_t(mm.mem.r32(car + 16)), mm.mem.r16(car + 276),
                          int(std::int16_t(mm.mem.r16(car + 10))), int(std::int16_t(mm.mem.r16(car + 8))),
                          static_cast<unsigned long long>(h));
            fields_log << line;
        }
        if (wide_aspect > 0) {
            const auto& frames = stratos::game::wide::sealed();
            for (auto it = frames.rbegin(); it != frames.rend(); ++it) {
                if (it->id <= wide_seen) continue;
                wide_seen = it->id;
                ++wide_frames;
                wide_polygons += it->polygons.size();
                const auto c = stratos::game::wide::check(*it);
                wide_counts.checked += c.checked;
                wide_counts.equal += c.equal;
                const auto v = stratos::game::wide::check_view(*it);
                view_counts.vertices += v.vertices, view_counts.equal += v.equal, view_counts.polygons += v.polygons;
                view_counts.without_view += v.without_view, view_counts.near_groups += v.near_groups;
            }
        }
        // The same scene/mode state the oracle trace logs: main-loop scene pointer and the mode byte.
        char state[16];
        std::snprintf(state, sizeof state, "%08x/%02x", mm.mem.r32(0x060a001c), mm.mem.r8(0x060aa807));
        if (state != last_state) {
            scenes << mm.field << '\t' << (last_state.empty() ? "-" : last_state) << '\t' << state << '\n';
            scenes.flush();
            last_state = state;
            ++entered[last_state];
            align.port_state(last_state, mm.field);
            for (EventDump& d : event_dumps)
                if (!d.seen && last_state.rfind(d.state, 0) == 0) {
                    d.seen = true;
                    d.field = mm.field + d.after;
                }
        }
        if (const std::uint32_t counter = mm.mem.r32(0x060aa168); !counter_seen || counter != last_counter) {
            char key[48];
            std::snprintf(key, sizeof key, "%s#%d@%08x", last_state.c_str(), entered[last_state], counter);
            counters << mm.field << '\t' << key << '\n';
            align.port_state(key, mm.field);
            last_counter = counter;
            counter_seen = true;
            if (cars && !cars_prev.empty()) cars.write(cars_prev.data(), std::streamsize(cars_prev.size()));
        }
        cars_prev.clear();
        // As trace.lua's cars.bin (the race or the 2P race): written at the next change.
        if (cars && (last_state.rfind("06011170", 0) == 0 || last_state.rfind("06011108", 0) == 0)) {
            const char be[4] = {char(last_counter >> 24), char(last_counter >> 16), char(last_counter >> 8),
                                char(last_counter)};
            const char* objects = reinterpret_cast<const char*>(mm.mem.wram_h.data()) + 0xb0000;
            cars_prev.assign(be, be + 4);
            cars_prev.insert(cars_prev.end(), objects, objects + 0x4000);
        }
        if (!holds.empty() && mm.mem.r32(0x060a001c) == 0x06011170) {
            for (const Hold& h : holds) {
                if (h.size == 1) mm.mem.w8(h.address, std::uint8_t(h.value));
                else if (h.size == 2) mm.mem.w16(h.address, std::uint16_t(h.value));
                else mm.mem.w32(h.address, h.value);
            }
        }
        for (Watch& w : watches) {
            const std::uint32_t v = w.size == 1 ? mm.mem.r8(w.address) : w.size == 2 ? mm.mem.r16(w.address) : mm.mem.r32(w.address);
            if (!w.seen || v != w.last) {
                char line[64];
                std::snprintf(line, sizeof line, "%llu\t%08x\t%x\n", static_cast<unsigned long long>(mm.field), w.address, v);
                watch_log << line;
                w.seen = true;
                w.last = v;
            }
        }
        // The menu handler pointer, as the oracle trace logs it in handlers.tsv (an alignment event).
        char handler[16];
        std::snprintf(handler, sizeof handler, "%08x", mm.mem.r32(0x060a8800));
        if (handler != last_handler) {
            handlers << mm.field << '\t' << (last_handler.empty() ? "-" : last_handler) << '\t' << handler << '\n';
            handlers.flush();
            last_handler = handler;
            align.port_state(stratos::app::EventClock::kHandlerPrefix + last_handler, mm.field);
            for (EventDump& d : event_dumps)
                if (!d.seen && d.state == stratos::app::EventClock::kHandlerPrefix + last_handler) {
                    d.seen = true;
                    d.field = mm.field + d.after;
                }
        }
        bool dumped = false;
        for (std::uint64_t f : dumps)
            if (f == mm.field && !dumped) dump(mm), dumped = true;
        for (const EventDump& d : event_dumps)
            if (d.seen && d.field == mm.field && !dumped) dump(mm), dumped = true;
        if (dumped || (shot_every && mm.field % shot_every == 0) || (shot_to && mm.field >= shot_from && mm.field <= shot_to))
            shot(mm);
        const std::int64_t frame = set_pads(mm);
        // The driver plays on once the script has ended, and the run's pads are recorded (written every 600
        // fields too, so a run that stops at an unported function keeps its recording).
        if (driver) {
            if (frame > script_end) mm.pad = {driver->decide(mm.mem), std::uint16_t(driver2 ? driver2->decide(mm.mem) : 0)};
            driver->record(mm.field, mm.pad[0], mm.pad[1]);
            if (mm.field % 600 == 0) write_driver();
        }
        if (recorder) recorder->record(mm.field, mm.pad[0], mm.pad[1]);
        // --snapcheck F,N: a snapshot at the first frame point from field F (pads for the next field set), N fields
        // on, then the snapshot restored and the same N fields again; both ends must be equal.
        if (snapcheck.from && !snapcheck.done) {
            if (!snapcheck.snap && mm.field >= snapcheck.from && stratos::game::at_frame_point(mm)) {
                snapcheck.snap = std::make_shared<const stratos::sat::Snapshot>(stratos::sat::save_snapshot(mm));
                snapcheck.at = mm.field + snapcheck.fields;
                std::printf("snapcheck: snapshot at field %llu\n", static_cast<unsigned long long>(mm.field));
            } else if (snapcheck.snap && mm.field == snapcheck.at) {
                stratos::sat::Snapshot now = stratos::sat::save_snapshot(mm);
                if (!snapcheck.first) {
                    snapcheck.first = std::make_shared<stratos::sat::Snapshot>(std::move(now));
                    throw stratos::sat::RestoreRun{snapcheck.snap};
                }
                const char* names[] = {"wram_h", "wram_l", "vdp1_vram", "vdp1_fb", "vdp2_vram", "vdp2_cram",
                                       "sound_ram", "backup", "port_stack"};
                int bad = 0;
                for (std::size_t i = 0; i < now.images.size(); ++i)
                    if (now.images[i] != snapcheck.first->images[i])
                        std::printf("snapcheck: %s differs\n", names[i]), ++bad;
                for (std::size_t i = 0; i < now.regs.size(); ++i)
                    if (now.regs[i] != snapcheck.first->regs[i])
                        std::printf("snapcheck: %s differs\n", mm.mem.devices()[i]->name().c_str()), ++bad;
                if (now.vdp1.shown.vram != snapcheck.first->vdp1.shown.vram ||
                    now.vdp1.drawn.vram != snapcheck.first->vdp1.drawn.vram)
                    std::printf("snapcheck: VDP1 frames differ\n"), ++bad;
                std::printf("snapcheck: field %llu after restore: %s\n", static_cast<unsigned long long>(mm.field),
                            bad ? "DIFFERENT" : "equal");
                snapcheck.done = true;
                snapcheck.ok = bad == 0;
            }
        }
        // --pairtest: a frame point of the race with the car under way: the snapshot (pads for the next field set),
        // then the full step from here.
        if (pair.on && mm.field >= pair.from && mm.mem.r32(0x060a001c) == 0x06011170 &&
            stratos::game::at_frame_point(mm) && mm.mem.r16(PairTest::kCar + 10) == 1) {
            pair.log30(mm);
            pair.snap = std::make_shared<const stratos::sat::Snapshot>(stratos::sat::save_snapshot(mm));
            pair.begin(mm);
            mm.rate.one_field = true;
            mm.rate.full_step = !pair.windows || pair.whole;
            mm.rate.sub = 0;
            pair.phase = pair.windows ? 2 : 1;
            pair.start_counter = mm.mem.r32(0x060aa168);
        }
    };
    std::string error;
    if (!stratos::game::run_game(m, disc, iso, error)) return fail(error);
    write_driver();
    if (wide_aspect > 0)
        std::printf("wide: %llu frames, %llu polygons captured; host clip at the game's extents: %llu of %llu equal\n",
                    static_cast<unsigned long long>(wide_frames), static_cast<unsigned long long>(wide_polygons),
                    static_cast<unsigned long long>(wide_counts.equal), static_cast<unsigned long long>(wide_counts.checked));
    if (wide_aspect > 0)
        std::printf("wide: 3D data: %llu polygons (%llu without), %llu near-plane cuts; vertices projected again on the "
                    "host: %llu of %llu within a dot of the game's\n",
                    static_cast<unsigned long long>(view_counts.polygons),
                    static_cast<unsigned long long>(view_counts.without_view),
                    static_cast<unsigned long long>(view_counts.near_groups),
                    static_cast<unsigned long long>(view_counts.equal), static_cast<unsigned long long>(view_counts.vertices));
    if (wide_aspect > 0 && run_renderer == 1)
        std::printf("wide: modern: 3D polygons drawn %llu; 2D commands between 3D commands of one view %llu\n",
                    static_cast<unsigned long long>(wide_modern_polys), static_cast<unsigned long long>(wide_inside_2d));
    if (wide_aspect > 0 && run_renderer == 1) {
        const auto& hs = stratos::game::wide::host_stats();
        const auto& hc = stratos::game::wide::host_check();
        std::vector<float> ms = hs.host_ms;
        std::sort(ms.begin(), ms.end());
        const auto pct = [&ms](double p) { return ms.empty() ? 0.0 : double(ms[std::size_t(p * double(ms.size() - 1))]); };
        std::printf("host draw (%s): %llu frames, %llu views; course copies %llu (%llu models); course polygons %llu, "
                    "drawn by the game (skipped) %llu, blocks off the widened screen %llu; scenery objects %llu, culled "
                    "objects drawn: at the sides %llu, past the depth limit %llu; their polygons %llu; lit %llu, stale "
                    "vertex gouraud %llu; handlers unknown %llu, first frames %llu\n"
                    "host draw: time per frame median %.3f ms, p99 %.3f ms, max %.3f ms (field %llu); bucket-refused "
                    "polygons drawn %llu\n"
                    "host draw check: %llu game polygons made again, corners equal %llu, words equal %llu, missing %llu; "
                    "game-drawn polygons the host would cull: screen test %llu, near-plane cuts %llu\n",
                    stratos::host::draw_distance_text(run_draw_distance).c_str(), static_cast<unsigned long long>(hs.frames),
                    static_cast<unsigned long long>(hs.views), static_cast<unsigned long long>(hs.copies),
                    static_cast<unsigned long long>(hs.models), static_cast<unsigned long long>(hs.course_polys),
                    static_cast<unsigned long long>(hs.course_skipped_drawn),
                    static_cast<unsigned long long>(hs.course_blocks_culled), static_cast<unsigned long long>(hs.objects),
                    static_cast<unsigned long long>(hs.culled_x), static_cast<unsigned long long>(hs.culled_depth),
                    static_cast<unsigned long long>(hs.object_polys), static_cast<unsigned long long>(hs.lit),
                    static_cast<unsigned long long>(hs.vertex_gouraud_stale), static_cast<unsigned long long>(hs.unknown),
                    static_cast<unsigned long long>(hs.uninitialised), pct(0.5), pct(0.99), ms.empty() ? 0.0 : double(ms.back()),
                    static_cast<unsigned long long>(hs.max_field), static_cast<unsigned long long>(hs.refused_drawn),
                    static_cast<unsigned long long>(hc.polygons), static_cast<unsigned long long>(hc.corners_equal),
                    static_cast<unsigned long long>(hc.words_equal), static_cast<unsigned long long>(hc.missing),
                    static_cast<unsigned long long>(hc.culled_screen), static_cast<unsigned long long>(hc.culled_near));
        std::printf("host draw: race cars culled at 4:3 drawn in the strips %llu (off the widened screen %llu), wheels "
                    "and shadows %llu, out of the game's sight %llu, their polygons %llu; dust and puff cards %llu\n",
                    static_cast<unsigned long long>(hs.cars_drawn), static_cast<unsigned long long>(hs.cars_off_wide),
                    static_cast<unsigned long long>(hs.car_parts_drawn),
                    static_cast<unsigned long long>(hs.cars_unseen_drawn), static_cast<unsigned long long>(hs.car_polys),
                    static_cast<unsigned long long>(hs.particles_drawn));
        std::printf("host draw: cars at their best detail (game's middle or far replaced) %llu, past its last distance "
                    "%llu, their polygons %llu; helicopter parts in the strips %llu, their polygons %llu\n",
                    static_cast<unsigned long long>(hs.cars_best), static_cast<unsigned long long>(hs.cars_best_past),
                    static_cast<unsigned long long>(hs.car_best_polys),
                    static_cast<unsigned long long>(hs.chopper_parts),
                    static_cast<unsigned long long>(hs.chopper_polys));
        static const char* const kClass[4] = {"course blocks", "sprite cards", "2D (offset models)", "other 3D (objects, cars)"};
        for (int c = 0; c < 4; ++c) {
            std::printf("step 1 (%s): back-face tests %llu, game culled %llu (flat %llu), float keeps %llu, float "
                        "culls %llu, behind the camera %llu; near-plane drops all behind %llu, partly behind %llu\n",
                        kClass[c], static_cast<unsigned long long>(hs.bf_tests[c]),
                        static_cast<unsigned long long>(hs.bf_game_culled[c]),
                        static_cast<unsigned long long>(hs.bf_game_flat[c]),
                        static_cast<unsigned long long>(hs.bf_float_keeps[c]),
                        static_cast<unsigned long long>(hs.bf_float_culls[c]),
                        static_cast<unsigned long long>(hs.bf_behind[c]), static_cast<unsigned long long>(hs.np_drop_all[c]),
                        static_cast<unsigned long long>(hs.np_drop_partial[c]));
        }
        for (int row = 0; row < 2; ++row)
            std::printf("step 1 (float keeps, %s, area at 4K: <1 px %llu, 1-10 px %llu, 10-100 px %llu, >=100 px %llu)\n",
                        row == 0 ? "course blocks" : "other 3D", static_cast<unsigned long long>(hs.bf_keep_area[row][0]),
                        static_cast<unsigned long long>(hs.bf_keep_area[row][1]),
                        static_cast<unsigned long long>(hs.bf_keep_area[row][2]),
                        static_cast<unsigned long long>(hs.bf_keep_area[row][3]));
        for (const auto& [model, n] : stratos::game::wide::keep_models_top(8))
            std::printf("step 1 (float keeps, other 3D): model 0x%08X: %llu\n", model, static_cast<unsigned long long>(n));
        std::printf("step 1 (far.cpp near-plane drops, course blocks the host draws): %llu\n",
                    static_cast<unsigned long long>(hs.near_dropped));
        std::printf("host draw backdrop rule: course blocks left out %llu, fading %llu; scenery objects left out %llu, "
                    "fading %llu\n",
                    static_cast<unsigned long long>(hs.backdrop_hidden), static_cast<unsigned long long>(hs.backdrop_fading),
                    static_cast<unsigned long long>(hs.backdrop_objects_hidden),
                    static_cast<unsigned long long>(hs.backdrop_objects_fading));
        std::printf("host animation: clocks made %llu (most at once %llu); steps by the game %llu, by the host %llu; "
                    "taken from the game unseen %llu; game-drawn objects drawn at the host's frame %llu (%llu polygons)\n"
                    "host animation check: %llu game-drawn animated objects made again at the game's frame, same polygon count "
                    "%llu; polygons %llu, corners equal %llu, words equal %llu\n",
                    static_cast<unsigned long long>(hs.clocks), static_cast<unsigned long long>(hs.clocks_max),
                    static_cast<unsigned long long>(hs.clock_game_steps), static_cast<unsigned long long>(hs.clock_host_steps),
                    static_cast<unsigned long long>(hs.clock_resyncs), static_cast<unsigned long long>(hs.substituted), static_cast<unsigned long long>(hs.substituted_polys),
                    static_cast<unsigned long long>(hc.anim_objects), static_cast<unsigned long long>(hc.anim_same_count),
                    static_cast<unsigned long long>(hc.anim_polygons), static_cast<unsigned long long>(hc.anim_corners_equal),
                    static_cast<unsigned long long>(hc.anim_words_equal));
    }
    if (wide_aspect > 0)
        std::printf("wide: pictures %llu, widened %llu (2D or unmatched %llu); side commands %llu; 4:3 centre equal "
                    "to the scaled 4:3 picture: %llu of %llu\n",
                    static_cast<unsigned long long>(wide_stats.pictures), static_cast<unsigned long long>(wide_stats.widened),
                    static_cast<unsigned long long>(wide_stats.unmatched), static_cast<unsigned long long>(wide_stats.side),
                    static_cast<unsigned long long>(wide_centre_equal), static_cast<unsigned long long>(wide_centre_checked));
    if (wide_aspect > 0) {
        const auto& ss = stratos::game::wide::side_stats();
        std::printf("wide: side runs %llu: blocks %llu, models %llu, objects %llu, polygons %llu; commands in pictures "
                    "%llu; seed moved before the restore in %llu, sound/VDP memory touched in %llu\n"
                    "wide: cut polygons redrawn whole %llu; centre dots they changed %llu\n"
                    "wide: block selections %llu, list builds %llu (%llu with a selection)\n",
                    static_cast<unsigned long long>(ss.runs), static_cast<unsigned long long>(ss.blocks),
                    static_cast<unsigned long long>(ss.models), static_cast<unsigned long long>(ss.objects),
                    static_cast<unsigned long long>(ss.polygons), static_cast<unsigned long long>(wide_stats.side_run),
                    static_cast<unsigned long long>(ss.seed_moved), static_cast<unsigned long long>(ss.other_touched),
                    static_cast<unsigned long long>(wide_stats.replaced),
                    static_cast<unsigned long long>(wide_centre_replaced_dots),
                    static_cast<unsigned long long>(ss.selections), static_cast<unsigned long long>(ss.seals),
                    static_cast<unsigned long long>(ss.seals_selected));
    }
    if (renderer && wide_aspect > 0 && run_renderer == 1) print_depth_stats("run", renderer->depth_stats());
    if (pair.on) pair.summary();
    std::printf("run: stopped at field %llu\n", static_cast<unsigned long long>(m.field));
    if (snapcheck.from && !snapcheck.ok) return fail("snapcheck: not equal or not reached");
    return 0;
}

// Settings of `play` (stratos.ini beside the exe, or --settings FILE), read before the disc is opened: [game] disc names
// the image. The flags of play() override them for one run.
struct PlaySettings {
    fs::path path;
    stratos::host::Settings settings;
};

PlaySettings load_play_settings(const std::vector<std::string>& args) {
    PlaySettings ps{stratos::host::default_settings_path(), {}};
    for (std::size_t i = 1; i + 1 < args.size(); ++i)
        if (args[i] == "--settings") ps.path = args[i + 1];
    std::vector<std::string> problems;
    if (std::string error; !stratos::host::load_settings(ps.path, ps.settings, problems, error))
        std::fprintf(stderr, "play: %s (defaults used)\n", error.c_str());
    for (const std::string& p : problems) std::fprintf(stderr, "play: %s\n", p.c_str());
    return ps;
}

// stratos play [--scale N]: the game in a window at the Saturn's field rate, pads from the keyboard and gamepads.
// Each field presents its picture (app::field_picture: the VDP2 state latched at its vblank-out over the VDP1
// framebuffer it shows), at the end of the field, as soon as the field's game work and vblank-in have run.
int play(ChdDisc& disc, const Iso9660& iso, const std::vector<std::string>& args, PlaySettings ps,
         const std::vector<std::string>& start_again_args, stratos::app::UpdateCheck& update) {
    const fs::path& settings_path = ps.path;
    stratos::host::Settings& settings = ps.settings;
    const stratos::host::Settings file_settings = ps.settings;  // as stratos.ini holds them (the menu's, D0006)
    std::vector<std::string> cli_keys;                          // the keys a flag set for this run
    int& scale = settings.scale;
    std::string saveram = kDefaultSaveRam;
    fs::path save_path = settings_path.parent_path() / "stratos.sav";
    stratos::app::InputScript input;  // --input: the pads by field, as run plays them (for measured runs)
    bool scripted = false;
    // No measuring or scripted flag: the settings menu may open by itself and write (D0006), the update check runs (D0008).
    const bool by_hand = stratos::app::played_by_hand(args);
    int window_w = 0, window_h = 0;  // --window WxH (else scale x 320 x 240)
    // --settings-shot F (a developer's): the settings menu opens at field F with selectable row --settings-row N, its
    // picture is written to --settings-shot-out (PPM) and the run ends.
    std::uint64_t settings_shot = 0;
    int settings_row = 0;
    std::string settings_shot_out = "local/run/settings_shot.ppm";
    // A flag that sets a setting: parsed into `settings`, its key recorded.
    const auto flag = [&](const char* key, std::size_t& i) {
        if (i + 1 >= args.size() || !stratos::host::parse_setting(key, args[i + 1], settings)) return false;
        ++i;
        cli_keys.push_back(key);
        return true;
    };
    for (std::size_t i = 1; i < args.size(); ++i) {
        const std::string& a = args[i];
        if (a == "--settings" && i + 1 < args.size()) ++i;
        else if (a == "--save" && i + 1 < args.size()) save_path = args[++i];
        else if (a == "--scale" && i + 1 < args.size()) {
            scale = std::clamp(std::atoi(args[++i].c_str()), 1, 8);
            cli_keys.push_back("scale");
        } else if (a == "--window" && i + 1 < args.size()) {  // WxH: the window's client size (measured profiles)
            if (std::sscanf(args[++i].c_str(), "%dx%d", &window_w, &window_h) != 2 || window_w < 1 || window_h < 1)
                return usage();
        }
        else if (a == "--saveram" && i + 1 < args.size()) saveram = args[++i];
        else if (a == "--fields" && i + 1 < args.size()) {
            stratos::sat::machine().stop_at_field = std::stoull(args[++i]);
        } else if (a == "--frame-log") {
            if (!flag("frame_log", i)) return usage();
        } else if (a == "--resolution") {
            if (!flag("resolution", i)) return usage();
        } else if (a == "--renderer") {
            if (!flag("renderer", i)) return usage();
        } else if (a == "--draw-distance") {
            if (!flag("draw_distance", i)) return usage();
        } else if (a == "--depth") {
            if (!flag("depth", i)) return usage();
        } else if (a == "--texture-filter") {
            if (!flag("texture_filter", i)) return usage();
        } else if (a == "--anisotropy") {
            if (!flag("anisotropy", i)) return usage();
        } else if (a == "--geometry") {
            if (!flag("geometry", i)) return usage();
        } else if (a == "--display") {
            if (!flag("display", i)) return usage();
        } else if (a == "--crt-resolution") {
            if (!flag("crt_resolution", i)) return usage();
        } else if (a == "--crt-mask") {
            if (!flag("crt_mask", i)) return usage();
        } else if (a == "--crt-strength") {
            if (!flag("crt_strength", i)) return usage();
        } else if (a == "--crt-beam") {
            if (!flag("crt_beam", i)) return usage();
        } else if (a == "--crt-beam-brightness") {
            if (!flag("crt_beam_brightness", i)) return usage();
        } else if (a == "--tick") {
            if (!flag("tick", i)) return usage();
        } else if (a == "--settings-shot" && i + 1 < args.size()) {
            settings_shot = std::max<std::uint64_t>(1, std::stoull(args[++i]));
        } else if (a == "--settings-row" && i + 1 < args.size()) {
            settings_row = std::atoi(args[++i].c_str());
        } else if (a == "--settings-shot-out" && i + 1 < args.size()) {
            settings_shot_out = args[++i];
        } else if (a == "--input" && i + 1 < args.size()) {
            if (std::string error; !stratos::app::load_input_script(args[++i], input, error)) return fail(error);
            scripted = true;
        } else return usage();
    }
    // The update check's answer (D0008): a newer release offered once, before anything is loaded or opened. Yes puts
    // it in place and starts it: this run ends here.
    if (update.finish(settings_path, settings, start_again_args)) return 0;
    // Before D0006 the CRT drew from --resolution 1x or 2x: such a flag with display = crt sets the CRT version's.
    // So does `--display crt` over a file whose resolution is 1x or 2x (unless --crt-resolution is given).
    const auto from_cli = [&cli_keys](const char* key) {
        return std::find(cli_keys.begin(), cli_keys.end(), key) != cli_keys.end();
    };
    if (settings.display == stratos::gfx::kDisplayCrt && (from_cli("resolution") || from_cli("display")) &&
        !from_cli("crt_resolution") && (settings.resolution == 1 || settings.resolution == 2)) {
        settings.crt_resolution = settings.resolution;
        cli_keys.push_back("crt_resolution");
    }
    // The game's saves: the player's save file when it exists, else the --saveram image; every change the game makes
    // is written to the save file (atomically), never to the --saveram image.
    const std::string load_from = fs::exists(save_path) ? save_path.string() : saveram;
    if (std::string error; !stratos::game::bup_load_image(load_from, error)) return fail(error);
    stratos::game::bup_side_file(fs::path(save_path).replace_extension(".pads").string());  // (D0007 step 4)
    stratos::game::bup_on_change([save_path] {
        std::vector<std::uint8_t> image;
        std::string error;
        if (!stratos::game::bup_save_image(image, error) ||
            !stratos::host::write_file_atomic(save_path, {reinterpret_cast<const char*>(image.data()), image.size()},
                                              error))
            std::fprintf(stderr, "play: saves not written: %s\n", error.c_str());
    });
    stratos::core::install_crash_handler("local/logs", [] {
        auto& mm = stratos::sat::machine();
        return "field: " + std::to_string(mm.field) + "\nrecent calls:" + mm.recent_calls() + "\n";
    });
    // The version (D0006): the CRT version draws from its own 1x or 2x picture (crt_resolution; each 1x line is a
    // scanline, a finer picture adds nothing but cost), the HD version at `resolution`.
    const int resolution = stratos::host::play_resolution(settings);
    std::string error;
    // The window is scale x 240 high; with a resolution other than original and an aspect wider than 4:3 its width
    // follows the aspect (a 16:9 picture fills a 16:9 window, not a letterboxed 4:3 one), else scale x 320.
    int default_w = 0, default_h = 0;
    stratos::host::window_size(settings, default_w, default_h);
    auto window = stratos::app::HostWindow::create("Stratos", window_w ? window_w : default_w,
                                                   window_h ? window_h : default_h, settings.fullscreen, error);
    if (!window) return fail(error);
    auto renderer = stratos::gfx::Renderer::create(false, error);
    if (!renderer) return fail(error);
    renderer->set_depth_mode(settings.depth);
    renderer->set_texture_filter(settings.texture_filter, settings.anisotropy);
    stratos::gfx::Display display;
    display.mode = settings.display;
    display.mask = settings.crt_mask;
    display.strength = float(settings.crt_strength) / 100.0f;
    display.brightness = float(settings.crt_beam_brightness) / 100.0f;
    renderer->set_display(display);
    auto& m = stratos::sat::machine();
    // The logic rate (D0007): taken by each one-player race scene as it starts; 30 at the original resolution.
    m.rate.tick = std::uint8_t(stratos::host::play_tick(settings));
    auto audio = stratos::app::HostAudio::create(disc, error);
    if (!audio) std::fprintf(stderr, "play: no sound: %s\n", error.c_str());
    std::unique_ptr<stratos::host::FrameLog> frame_log;
    // With the beam asked (as Presenter decides it), the log carries the beam's columns (frame_log.h, version 3).
    const bool beam_log = settings.crt_beam && settings.display == stratos::gfx::kDisplayCrt &&
                          resolution != stratos::gfx::kResolutionOriginal;
    if (!settings.frame_log.empty() &&
        !(frame_log = stratos::host::FrameLog::open(settings.frame_log, error, beam_log)))
        std::fprintf(stderr, "play: %s (no frame log)\n", error.c_str());
    stratos::app::Presenter presenter(*window, *renderer, audio.get(), settings.aspect, frame_log.get(), resolution,
                                      settings.hud, settings.renderer, display, settings.crt_beam);
    // The modern renderer's host-drawn geometry (D0005): the scenery the game culls at its 4:3 edges and, with
    // draw_distance = full, the whole course. Read-only; never in the original mode (no capture there).
    stratos::game::wide::set_host_draw(settings.renderer == 1 && resolution != stratos::gfx::kResolutionOriginal,
                                       settings.draw_distance != 0, settings.aspect > 0 ? settings.aspect : 2.4);
    stratos::game::wide::set_reach(stratos::game::wide::reach_of(settings.draw_distance));
    stratos::game::wide::set_float_geometry(settings.renderer == 1 && resolution != stratos::gfx::kResolutionOriginal &&
                                            settings.geometry == 1);
    // The settings menu (D0006): F1 or a pad's Back; by itself once on the first start played by hand.
    stratos::app::SettingsMenu menu(settings_path, file_settings, settings, cli_keys, by_hand);
    menu.load_font(iso);
    presenter.set_settings_menu(
        &menu, settings, [&start_again_args] { return stratos::app::host_start_again(start_again_args); },
        settings_shot, settings_shot_out, settings_row);
    m.on_field = [&](stratos::sat::Machine& mm) {
        presenter.field(mm);
        if (!scripted) return;
        // As run plays a script without alignment: the frame is the field, an oracle script one field late in a race.
        char state[16];
        std::snprintf(state, sizeof state, "%08x", mm.mem.r32(0x060a001c));
        const bool race = std::strcmp(state, "06011170") == 0 || std::strcmp(state, "06011108") == 0;
        const std::int64_t frame = std::int64_t(mm.field) - (race ? input.race_lag() : 0);
        mm.pad = frame >= 0 ? input.at(std::uint64_t(frame)) : std::array<std::uint16_t, 2>{};
    };
    if (!stratos::game::run_game(m, disc, iso, error)) return fail(error);
    if (settings.renderer == 1) print_depth_stats("play", renderer->depth_stats());
    std::printf("play: stopped at field %llu\n", static_cast<unsigned long long>(m.field));
    return 0;
}

}  // namespace

int snd_song(const Iso9660& iso, const std::vector<std::string>& args);  // snd_tool.cpp

int main(int argc, char** argv) {
    stratos::core::start_profile_from_env();  // (STRATOS_PROFILE=<file>: a developer's sampling profile)
    std::vector<std::string> args(argv + 1, argv + argc);
    // The settings menu's RESTART (D0006): this program again with the same arguments.
    std::vector<std::string> start_again_args = args;
    {
        wchar_t buf[MAX_PATH];
        const DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
        const std::u8string exe = fs::path(std::wstring(buf, n)).u8string();
        start_again_args.insert(start_again_args.begin(), std::string(exe.begin(), exe.end()));
    }
    std::string disc_arg;
    for (std::size_t i = 0; i < args.size(); ++i)
        if (args[i] == "--disc" && i + 1 < args.size()) {
            disc_arg = args[i + 1];
            args.erase(args.begin() + std::ptrdiff_t(i), args.begin() + std::ptrdiff_t(i) + 2);
            break;
        }
    if (args.empty()) {  // a double click, or `stratos` alone: play
        args.push_back("play");
        if (console_is_own()) {
            g_message_boxes = true;
            FreeConsole();
        }
    }
    if (args[0] == "help" || args[0] == "--help") return usage();
    const std::string& cmd = args[0];
    if (cmd == "compose") return compose(args);
    if (cmd == "vdp1") return vdp1(args);
    if (cmd == "default-settings" && args.size() == 2) {  // the settings file play makes, with its comments
        std::string error;
        if (!stratos::host::write_file_atomic(args[1], stratos::host::settings_text({}, {}), error)) return fail(error);
        return 0;
    }

    std::string error;
    std::string path;
    PlaySettings play_settings;
    stratos::app::UpdateCheck update;
    if (cmd == "play") {
        // The player's image: --disc, STRATOS_DISC, stratos.ini's disc, a CHD beside the exe, the dev tree's local/.
        play_settings = load_play_settings(args);
        // The update check (D0008): the program a last update replaced is removed, and the request runs while the disc
        // is opened.
        if (!start_again_args.empty())
            stratos::host::update::remove_old_program(
                fs::path(std::u8string(start_again_args[0].begin(), start_again_args[0].end())));
        update.start(play_settings.settings, stratos::app::played_by_hand(args));
        const char* env = std::getenv("STRATOS_DISC");
        const auto choice = stratos::host::locate_play_disc(disc_arg, env ? env : "", play_settings.settings.disc,
                                                            play_settings.path.parent_path(), exe_dir(),
                                                            fs::current_path());
        if (!choice.found) {
            const std::string message = stratos::host::disc_not_found_message(choice, play_settings.path);
            std::fprintf(stderr, "play: %s", message.c_str());
            // Started by a double click (the console is the exe's own and closes with it): say it in a box too. From
            // Stratos.bat or a shell the console stays, and the bat pauses on the exit code.
            if (g_message_boxes || console_is_own())
                MessageBoxA(nullptr, message.c_str(), "Stratos", MB_OK | MB_ICONERROR);
            return 2;
        }
        path = choice.path.string();
        std::printf("play: disc %s (%s)\n", path.c_str(), choice.rule.c_str());
        std::fflush(stdout);
    } else {
        path = find_disc(disc_arg);
    }
    auto disc = ChdDisc::open(path, error);
    if (!disc) return fail(error);

    if (cmd == "sha1" && args.size() == 2 && args[1].rfind("track:", 0) == 0)
        return track_sha1(*disc, std::atoi(args[1].c_str() + 6));

    auto iso = Iso9660::mount(*disc, error);
    if (!iso) return fail(error);

    if (cmd == "run") return run(*disc, *iso, args);
    if (cmd == "search") return stratos::app::search(*disc, *iso, args, kDefaultSaveRam);
    if (cmd == "play") return play(*disc, *iso, args, std::move(play_settings), start_again_args, update);
    if (cmd == "snd-song") return snd_song(*iso, args);

    if (cmd == "info" && args.size() == 1) {
        std::printf("disc: %s\nhunks: %u x %u bytes\n", path.c_str(), disc->hunk_count(), disc->hunk_bytes());
        stratos::sat::Machine::CdDrive drive;
        stratos::game::fill_toc(drive, *disc);
        for (const Track& t : disc->tracks()) {
            const auto& toc = drive.toc[std::size_t(t.number) % drive.toc.size()];
            std::printf("track%02d  %-9s frames=%-6u pregap=%-3u pgtype=%-4s start=%-6u fad=%u-%u\n", t.number,
                        t.type.c_str(), t.frames, t.pregap, t.pgtype.c_str(), t.start_frame, toc.start, toc.end);
        }
        std::printf("data track: %u user sectors, %zu files\n", disc->user_sector_count(), iso->files().size());
        return 0;
    }
    if (cmd == "ls" && args.size() == 1) {
        for (const FileEntry& f : iso->files()) std::printf("%7u %10u  %s\n", f.lba, f.size, f.path.c_str());
        return 0;
    }
    if ((cmd == "sha1" && args.size() == 2) || (cmd == "extract" && args.size() == 3)) {
        const FileEntry* f = iso->find(args[1]);
        if (!f) return fail("no file " + args[1] + " on the disc");
        std::vector<std::uint8_t> body;
        if (!iso->read(*f, body, error)) return fail(error);
        if (cmd == "sha1") {
            std::printf("%s  %s\n", Sha1::hex_of(body).c_str(), f->path.c_str());
            return 0;
        }
        std::ofstream out(fs::path(args[2]), std::ios::binary);
        out.write(reinterpret_cast<const char*>(body.data()), std::streamsize(body.size()));
        if (!out) return fail("cannot write " + args[2]);
        std::printf("%s: %u bytes -> %s\n", f->path.c_str(), f->size, args[2].c_str());
        return 0;
    }
    return usage();
}
