#pragma once
// The two releases the port runs (jp-disc-1213): the USA disc (SLUS-21386, program toa) and the Japanese disc
// (SLPS-25586, program toa_jp, its own disc-jp/ folder). The chosen disc image's serial picks one.
#include "disc.h"

#include <cstddef>
#include <iterator>
#include <string>

namespace toa
{
    struct Release
    {
        const char *id;         // "usa" | "jp", for the page
        const char *label;      // "USA" | "Japan"
        const char *serial;     // "SLUS-21386"
        const char *bootElf;    // "SLUS_213.86": the last file of `files`, so a folder with it is complete
        const char *discFolder; // the game's files next to the launcher: "disc" | "disc-jp"
        const char *cardFolder; // the game's memory cards next to it: "memcards" | "memcards-jp"
        const char *game;       // the game program without ".exe": "toa" | "toa_jp"
        const DiscFile *files;
        size_t fileCount;
    };

    const Release &usaRelease();
    const Release &jpRelease();
    // nullptr for a disc the port does not run.
    const Release *releaseForSerial(const std::string &serial);
    // For messages: "the USA release (SLUS-21386) or the Japanese release (SLPS-25586)".
    std::string supportedReleases();
    // The release's game files folder, searched from the program's folder upwards (findDiscFolder for each release).
    fs::path findReleaseDiscFolder(const Release &release, const fs::path &exeDir);
}
