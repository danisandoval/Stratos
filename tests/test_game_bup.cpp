// Backup library save-RAM images (src/game/lib_bup.cpp): a hand-built image with one save loads, writes back and
// loads again to the same bytes; with the oracle's pinned image (local/, skipped without it) every save survives a
// write-back and a reload, and a second write-back gives the same bytes.
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "game/lib.h"

namespace {

int failures = 0;

void check(bool ok, const char* what) {
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        ++failures;
    }
}

constexpr std::size_t kInternal = 0x8000, kCartridge = 0x80000, kImage = kInternal + kCartridge + 12;

}  // namespace

int main() {
    using namespace stratos::game;
    std::string error;

    // Internal memory: format blocks, one save "TEST_SAVE" of 5 bytes in block 2 (64-byte blocks); no cartridge.
    std::vector<std::uint8_t> img(kImage, 0);
    for (std::size_t i = 0; i < 64; ++i) img[i] = std::uint8_t("BackUpRam Format"[i % 16]);
    std::uint8_t* b = &img[2 * 64];
    b[0] = 0x80;
    std::memcpy(b + 4, "TEST_SAVE", 9);  // name (11)
    b[4 + 11] = 1;                       // language
    std::memcpy(b + 4 + 12, "comment", 7);
    b[4 + 22 + 3] = 0x10;  // date
    b[4 + 26 + 3] = 5;     // data size
    // block list: just the end mark (2 zero bytes at stream 30), then the data at stream 32
    std::memcpy(b + 4 + 32, "\x01\x02\x03\x04\x05", 5);
    img[kInternal + kCartridge + 3] = 0x7e;  // trailing state is kept

    check(bup_load_bytes(img, error), error.c_str());
    check(bup_save_count(0) == 1, "one internal save");
    check(bup_save_count(1) == 0, "no cartridge");
    std::vector<std::uint8_t> out;
    check(bup_save_image(out, error), error.c_str());
    check(out == img, "a one-block save writes back to the same bytes");

    // The oracle's pinned image.
    std::ifstream f(STRATOS_SOURCE_DIR "/local/oracle/saveram/baseline.bin", std::ios::binary);
    if (!f) {
        std::printf(failures ? "" : "ok (no pinned save RAM: image part skipped)\n");
        return failures ? 1 : 0;
    }
    std::vector<std::uint8_t> base((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    check(bup_load_bytes(base, error), error.c_str());
    const std::size_t internal = bup_save_count(0), cartridge = bup_save_count(1);
    check(cartridge >= 1, "the cartridge holds a save (SEGARALLY_0)");
    std::vector<std::uint8_t> once, twice;
    check(bup_save_image(once, error), error.c_str());
    check(bup_load_bytes(once, error), error.c_str());
    check(bup_save_count(0) == internal && bup_save_count(1) == cartridge, "every save survives a write-back");
    check(bup_save_image(twice, error), error.c_str());
    check(once == twice, "a second write-back gives the same bytes");
    std::printf("pinned image: %zu internal, %zu cartridge saves; write-back %s the image\n", internal, cartridge,
                once == base ? "equals" : "differs from");
    if (failures == 0) std::printf("ok\n");
    return failures == 0 ? 0 : 1;
}
