// stratos snd-song <SET.DAT> <map> <bank> <song> <seconds> <out.wav> [--driver FILE.DAT] [--race] [--dry]
//                  [--mixer BANK,NO]
//   Plays one song of a sound set through the native sound driver, headless, into a 44.1 kHz stereo WAV (a debug
//   tool: listen to the driver without the game). The driver file's area maps (default SDDRVS.DAT; --race
//   ESDDRVS.DAT and the race build) and the set's raw parts are placed in sound RAM, area map <map> selected and
//   its entries marked loaded (as the game does after loading). When the map has a DSP program, it is loaded
//   (command 0x83, program 0) and the effect mixer set (command 0x87, default tone bank 0 mixer 0), as the game
//   does; --dry renders without the effects. Then sequence bank <bank>, song <song> starts on control 0.
//   Rendering stops at <seconds>, or one second after the song ends.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <initializer_list>
#include <string>
#include <vector>

#include "cd/iso9660.h"
#include "snd/driver.h"
#include "snd/packed.h"

namespace {

bool write_wav(const std::string& path, const std::vector<std::int16_t>& samples) {
    std::ofstream f(path, std::ios::binary);
    if (!f) return false;
    const auto u32 = [&](std::uint32_t v) {
        const char b[4] = {char(v), char(v >> 8), char(v >> 16), char(v >> 24)};
        f.write(b, 4);
    };
    const auto u16 = [&](std::uint16_t v) {
        const char b[2] = {char(v), char(v >> 8)};
        f.write(b, 2);
    };
    const std::uint32_t data = std::uint32_t(samples.size() * 2);
    f.write("RIFF", 4);
    u32(36 + data);
    f.write("WAVEfmt ", 8);
    u32(16);
    u16(1);  // PCM
    u16(2);
    u32(stratos::snd::kRate);
    u32(stratos::snd::kRate * 4);
    u16(4);
    u16(16);
    f.write("data", 4);
    u32(data);
    for (std::int16_t s : samples) u16(std::uint16_t(s));
    return bool(f);
}

}  // namespace

int snd_song(const stratos::cd::Iso9660& iso, const std::vector<std::string>& args) {
    using stratos::snd::Driver;
    std::vector<std::string> pos;
    std::string driver_file;
    bool race = false, dry = false;
    int mixer_bank = 0, mixer_no = 0;
    for (std::size_t i = 1; i < args.size(); ++i) {
        if (args[i] == "--driver" && i + 1 < args.size()) driver_file = args[++i];
        else if (args[i] == "--race") race = true;
        else if (args[i] == "--dry") dry = true;
        else if (args[i] == "--mixer" && i + 1 < args.size() &&
                 std::sscanf(args[++i].c_str(), "%d,%d", &mixer_bank, &mixer_no) == 2) {
        } else pos.push_back(args[i]);
    }
    if (pos.size() != 6) {
        std::fputs("usage: stratos snd-song <SET.DAT> <map> <bank> <song> <seconds> <out.wav> [--driver F] [--race]"
                   " [--dry] [--mixer BANK,NO]\n",
                   stderr);
        return 2;
    }
    if (driver_file.empty()) driver_file = race ? "ESDDRVS.DAT" : "SDDRVS.DAT";
    std::vector<std::uint8_t> ram(stratos::snd::kSoundRamSize);
    std::string error;
    for (const std::string& name : {driver_file, pos[0]}) {
        const stratos::cd::FileEntry* e = iso.find(name);
        std::vector<std::uint8_t> body;
        if (!e || !iso.read(*e, body, error)) {
            std::fprintf(stderr, "snd-song: cannot read %s %s\n", name.c_str(), error.c_str());
            return 1;
        }
        stratos::snd::load_raw_parts(body, ram.data());
    }
    Driver d(ram.data());
    d.set_build(race ? Driver::Build::race : Driver::Build::menu);
    d.keep_all_output();
    d.start();
    const auto command = [&](std::initializer_list<std::uint8_t> v) {
        std::uint32_t a = 0x700;
        for (std::uint8_t x : v) ram[a++] = x;
        d.service();
    };
    command({0x08, 0x00, std::uint8_t(std::atoi(pos[1].c_str()))});
    bool has_dsp = false;
    for (std::uint32_t e = 0x500; e < 0x600 && !(ram[e] & 0x80); e += 8) {
        ram[e + 4] |= 0x80;
        if (ram[e] == 0x20) has_dsp = true;
    }
    if (has_dsp) {
        command({0x87, 0x00, std::uint8_t(mixer_bank), std::uint8_t(mixer_no)});
        command({0x83, 0x00, 0x00});
        // The program change fades the effect sends out over 8 steps of ~16 ms, then loads.
        while (d.dsp_fade() != 0) d.advance(64);
        d.advance(1);
        std::vector<std::int16_t> skip(d.available() * 2);
        d.take(skip.data(), d.available());
        std::printf("snd-song: DSP program: %s\n", stratos::snd::dsp_kind_name(d.chip().dsp_kind()));
    }
    d.set_effects(!dry);
    command({0x01, 0x00, 0x00, std::uint8_t(std::atoi(pos[2].c_str())), std::uint8_t(std::atoi(pos[3].c_str())), 0, 0});
    if (ram[0x780] != 1 || ram[0x781] != 0) {
        std::fprintf(stderr, "snd-song: the song did not start (state %d, status 0x%02X, errors %02X %02X %02X %02X)\n",
                     ram[0x780], ram[0x781], ram[0x420], ram[0x421], ram[0x422], ram[0x423]);
        return 1;
    }
    const double seconds = std::atof(pos[4].c_str());
    const std::uint32_t total = std::uint32_t(seconds * stratos::snd::kRate);
    std::uint32_t done = 0, ended_at = 0;
    const std::uint32_t chunk = stratos::snd::kRate / 10;
    while (done < total) {
        d.advance(chunk);
        done += chunk;
        if (ram[0x780] == 0 && ended_at == 0) ended_at = done;
        if (ended_at && done >= ended_at + stratos::snd::kRate) break;
    }
    std::vector<std::int16_t> out(d.available() * 2);
    d.take(out.data(), d.available());
    if (!write_wav(pos[5], out)) {
        std::fprintf(stderr, "snd-song: cannot write %s\n", pos[5].c_str());
        return 1;
    }
    std::printf("snd-song: %s map %s bank %s song %s: %.1f s%s -> %s\n", pos[0].c_str(), pos[1].c_str(),
                pos[2].c_str(), pos[3].c_str(), double(out.size() / 2) / stratos::snd::kRate,
                ended_at ? " (song ended)" : "", pos[5].c_str());
    return 0;
}
