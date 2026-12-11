// Question: does the native driver play a real song of the game to its end? SDDRVS.DAT's area maps and the
// SDCERE.DAT sound set (raw parts, read from the owner's disc) are placed in sound RAM as the game loads them;
// map 7 (the ceremony) is selected, its entries marked loaded, song 0 started on control 0; its state word must
// go 1 -> 0 (the song has an end) within a minute of rendered time, with sound. Also: the computed driver tables
// match ESDDRVS's image when local/sound/ESDDRVS/soundram.bin is present. Skips (77) without the disc.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <initializer_list>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "cd/chd_disc.h"
#include "cd/iso9660.h"
#include "check.h"
#include "snd/driver.h"
#include "snd/packed.h"
#include "snd/tables.h"

using namespace stratos;

namespace {

void table_check(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) {
        std::printf("tables: no %s, not compared\n", path.c_str());
        return;
    }
    const std::vector<std::uint8_t> m{std::istreambuf_iterator<char>(f), {}};
    if (m.size() < 0x5000) return;
    const auto w = [&](std::size_t a) { return int(m[a] << 8 | m[a + 1]); };
    int bad = 0;
    for (int i = 0; i < 256; ++i) bad += w(0x46B8 + 2 * std::size_t(i)) != snd::tables::rate(i);
    for (int i = 0; i < 128; ++i) bad += w(0x48D0 + 2 * std::size_t(i)) != snd::tables::level(i);
    for (int i = 0; i < 0xC0; ++i) bad += m[0x3FB4 + std::size_t(i)] != snd::tables::octave_code(i);
    for (int k = 0; k < 0x600; ++k) bad += m[0x4074 + std::size_t(k)] != (snd::tables::fns(k) & 0xFF);
    for (int i = 0; i < 256; ++i) bad += w(0x2776 + 2 * std::size_t(i)) != snd::tables::param_wave(i);
    CHECK_EQ(bad, 0);
}

// The DSP coefficient presets (command 0x12) are read from the driver image at 0x4210 (SDDRVS), 0x4B9A (ESDDRVS),
// 0x4D32 (P2SDDRVS): the three tables are the same.
void preset_check(const std::string& dir) {
    std::vector<std::vector<std::uint8_t>> images;
    for (const char* name : {"SDDRVS", "ESDDRVS", "P2SDDRVS"}) {
        std::ifstream f(dir + name + "/soundram.bin", std::ios::binary);
        if (!f) {
            std::printf("presets: no %s image, not compared\n", name);
            return;
        }
        images.emplace_back(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    }
    const std::size_t at[3] = {0x4210, 0x4B9A, 0x4D32};
    for (int k = 1; k < 3; ++k)
        CHECK(std::equal(images[0].begin() + std::ptrdiff_t(at[0]), images[0].begin() + std::ptrdiff_t(at[0] + 31 * 8),
                         images[std::size_t(k)].begin() + std::ptrdiff_t(at[k])));
    // Preset 0 sends input A fully to the dry left and filtered right paths (words 1 and 3 at 1.0).
    const auto w = [&](std::size_t a) { return int(images[1][a] << 8 | images[1][a + 1]); };
    CHECK(w(at[1] + 2) == 0x7FF8 && w(at[1] + 6) == 0x7FF8);
}

bool load_set(const cd::Iso9660& iso, const char* set, std::vector<std::uint8_t>& ram) {
    std::string error;
    std::fill(ram.begin(), ram.end(), std::uint8_t{0});
    for (const char* name : {"SDDRVS.DAT", set}) {
        const cd::FileEntry* e = iso.find(name);
        CHECK(e != nullptr);
        if (!e) return false;
        std::vector<std::uint8_t> body;
        CHECK(iso.read(*e, body, error));
        CHECK(snd::load_raw_parts(body, ram.data()) >= 1);
    }
    return true;
}

// Every sound set's DSP program: command 0x83 (program 0) after its area map is selected loads it; the native
// effect recognises its microcode as the expected kind; an impulse on the echo's input comes out first at the ring
// tap the program names (MADRS1 left, MADRS2 right). The program's own registers are copied from the chip.
void dsp_programs(const cd::Iso9660& iso) {
    struct Set {
        const char* name;
        std::uint8_t map;
        snd::DspKind kind;
        int echo_in, out_l, out_r;
    };
    const Set sets[] = {
        {"SDSELECT.DAT", 0, snd::DspKind::echo_lowpass, 0, 0, 1}, {"SDDESERT.DAT", 1, snd::DspKind::race_matrix, 4, 2, 3},
        {"SDDESE_N.DAT", 1, snd::DspKind::race_mix, 4, 2, 3},     {"SDFOREST.DAT", 2, snd::DspKind::race_matrix, 4, 2, 3},
        {"SDFORE_N.DAT", 2, snd::DspKind::race_mix, 4, 2, 3},     {"SDNAME.DAT", 3, snd::DspKind::echo_drive, 0, 0, 1},
        {"SDORGSEL.DAT", 4, snd::DspKind::echo_lowpass, 0, 0, 1}, {"SDORGSNG.DAT", 5, snd::DspKind::echo_lowpass, 0, 0, 1},
        {"SDENDING.DAT", 6, snd::DspKind::echo_lowpass, 0, 0, 1}, {"SDCERE.DAT", 7, snd::DspKind::echo_lowpass, 0, 0, 1},
    };
    std::vector<std::uint8_t> ram(snd::kSoundRamSize);
    for (const Set& s : sets) {
        if (!load_set(iso, s.name, ram)) return;
        snd::Driver d(ram.data());
        d.set_build(snd::Driver::Build::menu);
        d.start();
        const auto command = [&](std::initializer_list<std::uint8_t> v) {
            std::uint32_t a = 0x700;
            for (std::uint8_t x : v) ram[a++] = x;
            d.service();
        };
        command({0x08, 0x00, s.map});
        for (std::uint32_t e = 0x500; e < 0x600 && !(ram[e] & 0x80); e += 8) ram[e + 4] |= 0x80;
        command({0x83, 0x00, 0x00});
        CHECK_EQ(int(ram[0x422] & 0x3e), 0);
        for (int i = 0; i < 100 && d.dsp_fade() != 0; ++i) d.advance(64);
        d.advance(1);
        const snd::DspKind kind = d.chip().dsp_kind();
        CHECK(kind == s.kind);

        std::vector<std::uint8_t> regs(0xEE4);
        for (std::uint32_t a = 0; a < regs.size(); ++a) regs[a] = d.chip().read8(a);
        const int rbl = ((regs[0x402] << 8 | regs[0x403]) >> 7) & 3;
        const int m1 = regs[0x782] << 8 | regs[0x783], m2 = regs[0x784] << 8 | regs[0x785];
        snd::Effects fx;
        fx.load(regs.data());
        int first_l = -1, first_r = -1;
        for (int t = 0; t < 0x4000 && (first_l < 0 || first_r < 0); ++t) {
            std::int32_t mixs[16] = {}, ef[16] = {};
            if (t == 0) mixs[s.echo_in] = 0x100000;
            fx.run(regs.data(), mixs, ef);
            if (t > 0 && first_l < 0 && ef[s.out_l] != 0) first_l = t;
            if (t > 0 && first_r < 0 && ef[s.out_r] != 0) first_r = t;
        }
        std::printf("%-13s map %d: %-38s RBL %d taps %d %d -> first echo %d %d, flags 0x%02X\n", s.name, s.map,
                    snd::dsp_kind_name(kind), rbl, m1, m2, first_l, first_r, ram[0x484]);
        CHECK_EQ(first_l, m1);
        CHECK_EQ(first_r, m2);
    }
}

}  // namespace

int main() {
    table_check(std::string(STRATOS_SOURCE_DIR) + "/local/sound/ESDDRVS/soundram.bin");
    preset_check(std::string(STRATOS_SOURCE_DIR) + "/local/sound/");

    const std::string path = std::string(STRATOS_SOURCE_DIR) + "/local/Sega Rally Championship (USA).chd";
    if (!std::filesystem::exists(path)) {
        std::printf("skipped: no disc image at %s\n", path.c_str());
        return 77;
    }
    std::string error;
    auto disc = cd::ChdDisc::open(path, error);
    CHECK(disc != nullptr);
    if (!disc) return stratos::test::result();
    auto iso = cd::Iso9660::mount(*disc, error);
    CHECK(iso.has_value());
    if (!iso) return stratos::test::result();
    dsp_programs(*iso);

    std::vector<std::uint8_t> ram(snd::kSoundRamSize);
    for (const char* name : {"SDDRVS.DAT", "SDCERE.DAT"}) {
        const cd::FileEntry* e = iso->find(name);
        CHECK(e != nullptr);
        if (!e) return stratos::test::result();
        std::vector<std::uint8_t> body;
        CHECK(iso->read(*e, body, error));
        CHECK(snd::load_raw_parts(body, ram.data()) >= 1);
    }

    snd::Driver d(ram.data());
    d.set_build(snd::Driver::Build::menu);  // the driver code part is not loaded: no ID string
    d.keep_all_output();
    d.start();
    const auto command = [&](std::initializer_list<std::uint8_t> v) {
        std::uint32_t a = 0x700;
        for (std::uint8_t x : v) ram[a++] = x;
        d.service();
    };
    command({0x08, 0x00, 0x07});  // map 7, then the loaded flags as the game sets them after loading
    for (std::uint32_t e = 0x500; e < 0x600 && !(ram[e] & 0x80); e += 8) ram[e + 4] |= 0x80;
    command({0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00});
    CHECK_EQ(int(ram[0x780]), 1);
    CHECK_EQ(int(ram[0x781]), 0);

    int seconds = 0;
    int peak = 0;
    std::vector<std::int16_t> out(2 * snd::kRate);
    while (ram[0x780] == 1 && seconds < 60) {
        d.advance(snd::kRate);
        const std::size_t n = d.take(out.data(), snd::kRate);
        for (std::size_t i = 0; i < 2 * n; ++i) peak = std::max(peak, std::abs(int(out[i])));
        ++seconds;
    }
    std::printf("SDCERE song 0: state %d status 0x%02X after %d s, peak %d, elapsed word %d\n", ram[0x780], ram[0x781],
                seconds, peak, ram[0x7B0] << 8 | ram[0x7B1]);
    CHECK_EQ(int(ram[0x780]), 0);
    CHECK_EQ(int(ram[0x781]), 0);
    CHECK(seconds >= 10 && seconds < 60);
    CHECK(peak > 1000);
    return stratos::test::result();
}
