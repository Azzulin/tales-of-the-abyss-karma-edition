// Saves page > Import PCSX2 saves: the game's saves of a memory card image (.ps2), a .psu export or a folder (a PCSX2 folder card or
// one save folder) go into savedata\<serial>\. The source is only read and nothing in savedata is overwritten. The card and save file
// formats are the game's own code (ps2x/iop/toasave.h), built once per release: save_import.cpp (USA), save_import_jp.cpp (Japan).
#pragma once

#include "release.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace toa::saveimport
{
    struct Item
    {
        std::string name;   // the save's folder name on the card (printable ASCII)
        std::string status; // "imported" | "same" (already in savedata) | "aside" (system data kept next to the one in use) | "skipped"
        int from = -1;      // the save's number in the source; -1: not a numbered save
        int to = -1;        // the number it has in savedata now
        std::string place;  // where the save was made, when it reads
        bool autosave = false; // moved because its own number is the one the autosave uses
        std::string reason; // why it was skipped
    };

    struct Result
    {
        std::vector<Item> items;
        uint64_t others = 0;      // saves of other games in the source
        bool cardInFolder = false; // nothing found, but the folder holds .ps2 files
        std::string backup;       // the backup set made before the first write; empty when there was nothing to copy or write
    };

    // Reads and checks the whole source, then writes. False with `error`: savedata is as it was. The caller makes sure the game is closed
    // and uses one file per save. root: the folder with savedata\.
    bool run(const fs::path &source, const fs::path &root, const Release &release, Result &result, std::string &error);

    // The file name of the save in `folder` (savedata\<serial>\) that holds the game's autosave, by the game's own rule (its
    // Save and Load lists mark the same one); empty when there is none or the release has no autosave.
    std::string autosaveFile(const fs::path &folder, const Release &release);
}
