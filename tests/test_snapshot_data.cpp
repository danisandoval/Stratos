// Question: does a snapshot restore the whole machine (sat/snapshot.h)? `stratos run --snapcheck F,N` takes a
// snapshot at the first race frame point from field F, runs N fields, restores it and runs the same N fields again;
// it fails unless every memory image, device register file and VDP1 frame is equal at both ends. Here: from lap 1
// of race_drive.inp through 600 fields of driving. Skips (77) without the disc or the oracle run it aligns to.
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>

int main() {
    const std::filesystem::path root = STRATOS_SOURCE_DIR;
    const auto disc = root / "local/Sega Rally Championship (USA).chd";
    const auto align = root / "local/oracle/drive_a/scenes.tsv";
    if (!std::filesystem::exists(disc) || !std::filesystem::exists(align)) {
        std::printf("skipped: no disc image or local/oracle/drive_a\n");
        return 77;
    }
    const auto out = std::filesystem::temp_directory_path() / "stratos_test_snapshot";
    const std::string command = "\"\"" + std::string(STRATOS_EXE) + "\" run --disc \"" + disc.string() + "\" --input \"" +
                                (root / "tools/oracle/inputs/race_drive.inp").string() + "\" --input-align \"" +
                                align.string() + "\" --fields 5100 --snapcheck 4400,600 --out \"" + out.string() + "\"\"";
    const int status = std::system(command.c_str());
    std::printf("stratos run --snapcheck: exit %d\n", status);
    return status == 0 ? 0 : 1;
}
