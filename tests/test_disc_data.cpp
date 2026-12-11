// Question: does the C++ disc layer read the owner's CHD exactly as tools/extract_disc.py did (values from
// local/disc/manifest.txt): track layout, the raw SHA1 of track01 and of two audio tracks, the file count, and
// 0RALLY.DAT's place, size and SHA1? Skips (77) when the disc image is not in local/.
#include <filesystem>
#include <string>

#include "cd/chd_disc.h"
#include "cd/iso9660.h"
#include "cd/sha1.h"
#include "check.h"

using namespace stratos::cd;

int main() {
    const std::string path = std::string(STRATOS_SOURCE_DIR) + "/local/Sega Rally Championship (USA).chd";
    if (!std::filesystem::exists(path)) {
        std::printf("skipped: no disc image at %s\n", path.c_str());
        return 77;
    }
    std::string error;
    auto disc = ChdDisc::open(path, error);
    CHECK(disc != nullptr);
    if (!disc) {
        std::fprintf(stderr, "open: %s\n", error.c_str());
        return 1;
    }
    CHECK_EQ(disc->tracks().size(), std::size_t(17));
    const Track& t1 = disc->tracks().front();
    CHECK_EQ(t1.number, 1);
    CHECK_EQ(t1.type, "MODE1_RAW");
    CHECK_EQ(t1.frames, 13328u);
    CHECK_EQ(t1.pregap, 0u);

    Sha1 h;
    std::uint8_t raw[kRawSectorBytes];
    bool ok = true;
    for (std::uint32_t i = 0; ok && i < t1.frames; ++i) {
        ok = disc->read_track_raw(t1, i, raw);
        if (ok) h.update(raw);
    }
    CHECK(ok);
    CHECK_EQ(h.finish_hex(), "a7305950c44839ad4008b29b1db442df2ffddd7c");

    // Audio: stored big-endian in the CHD, read back as the little-endian .bin (first and last audio track).
    const Track& t2 = disc->tracks()[1];
    const Track& t17 = disc->tracks().back();
    for (const auto& [t, want] : {std::pair{&t2, "6314c31f2507aa6a916b48d08dcc262852d14b5f"},
                                  std::pair{&t17, "adaf4c7881366f6110c57fa520e293c30e15d3ab"}}) {
        Sha1 a;
        for (std::uint32_t i = 0; ok && i < t->frames; ++i) {
            ok = disc->read_track_raw(*t, i, raw);
            if (ok) a.update(raw);
        }
        CHECK(ok);
        CHECK_EQ(a.finish_hex(), std::string(want));
    }

    auto iso = Iso9660::mount(*disc, error);
    CHECK(iso.has_value());
    if (!iso) {
        std::fprintf(stderr, "mount: %s\n", error.c_str());
        return 1;
    }
    CHECK_EQ(iso->files().size(), std::size_t(185));
    const FileEntry* f = iso->find("0RALLY.DAT");
    CHECK(f != nullptr);
    if (f) {
        CHECK_EQ(f->lba, 25u);
        CHECK_EQ(f->size, 236180u);
        std::vector<std::uint8_t> body;
        CHECK(iso->read(*f, body, error));
        CHECK_EQ(Sha1::hex_of(body), "51138c5c65eca3571ae23bf6aeb88be0de124fb8");
    }
    return stratos::test::result();
}
