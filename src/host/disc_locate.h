// Where `stratos play` finds the owner's disc image (week-1 item: owner one-click portable build). The repository and
// the portable folder hold no game data; the player points the port at their own CHD, or puts it beside the exe.
#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace stratos::host {

// The image's name as the dev tree keeps it (CLAUDE.md): local/<this>.
inline constexpr const char* kDiscFileName = "Sega Rally Championship (USA).chd";

struct DiscChoice {
    bool found = false;
    std::filesystem::path path;               // the image chosen (found), or the explicit path that is missing
    std::string rule;                         // which rule chose it: "--disc", "STRATOS_DISC", "settings", "beside the exe", "dev tree"
    std::vector<std::filesystem::path> tried; // every place looked at, in order (for the message when none is found)
    std::string note;                         // why the search stopped early (an explicit path missing, several CHDs)
};

// The order, first match wins:
//   1. `flag` (--disc), 2. `env` (STRATOS_DISC), 3. `setting` (stratos.ini [game] disc, relative to `settings_dir`):
//      each one explicit, so a missing file stops the search there (the player named it);
//   4. beside the exe: kDiscFileName, else the only *.chd there (several others: stop, the player must choose);
//   5. the dev tree: local/<kDiscFileName> in `cwd`, then in `exe_dir` and each of its parents.
DiscChoice locate_play_disc(const std::string& flag, const std::string& env, const std::string& setting,
                            const std::filesystem::path& settings_dir, const std::filesystem::path& exe_dir,
                            const std::filesystem::path& cwd);

// A message for the player when nothing was found: what was tried and how to fix it.
std::string disc_not_found_message(const DiscChoice& choice, const std::filesystem::path& settings_path);

}  // namespace stratos::host
