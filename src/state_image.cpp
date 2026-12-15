#include "state_image.h"

#include "elf_digest.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>

namespace toa::state_image
{
    namespace
    {
        // The game's CVM file table (sceCdSearchFile results, one row per file: u32 sector, u32 size, name), EV first so
        // the voice file is the one named when the whole layout moved.
        constexpr uint32_t kRows[] = {TOA_A(0x527970u) /* EV */,  TOA_A(0x527a48u) /* ROOT */, TOA_A(0x527a00u) /* BGM */,
                                      TOA_A(0x5279b8u) /* BTL */, TOA_A(0x527928u) /* FIELD */, TOA_A(0x5278e0u) /* MAP */,
                                      TOA_A(0x527898u) /* MOV */, TOA_A(0x527850u) /* NPC */,  TOA_A(0x527808u) /* SE */};
        constexpr size_t kNameOffset = 8u;
        constexpr size_t kNameSize = 16u;
        constexpr const char *kRefused = "Load refused: this state was saved with another disc image";
        constexpr const char *kRefusedElf = "Load refused: this state was saved with another game executable";

        uint32_t word(const uint8_t *ram, uint32_t address)
        {
            uint32_t value;
            std::memcpy(&value, ram + address, sizeof value);
            return value;
        }

        bool empty(const uint8_t *ram)
        {
            for (uint32_t row : kRows)
                if (word(ram, row) != 0u || word(ram, row + 4u) != 0u)
                    return false;
            return true;
        }

        // "\TO7EV.CVM;1" -> "TO7EV.CVM" (the name as stored in the row, NUL-padded).
        void fileName(const uint8_t *ram, uint32_t row, char (&out)[kNameSize + 1u])
        {
            size_t n = 0u;
            for (size_t i = 0u; i < kNameSize; ++i)
            {
                const char c = static_cast<char>(ram[row + kNameOffset + i]);
                if (c == '\0' || c == ';')
                    break;
                if (c == '\\' && n == 0u)
                    continue;
                out[n++] = (c >= 0x20 && c < 0x7f) ? c : '?';
            }
            out[n] = '\0';
            if (n == 0u)
                std::snprintf(out, sizeof out, "CVM file");
        }

        ps2x::savestate::LoadCheck compareRows(const uint8_t *stateRdram, const uint8_t *liveRdram, char *reason,
                                               size_t reasonSize, const char **refusedMessage)
        {
            using ps2x::savestate::LoadCheck;
            if (empty(stateRdram))
            {
                std::snprintf(reason, reasonSize, "no disc layout in the state (saved before the game opened its files): loaded without the image check");
                return LoadCheck::Allow;
            }
            if (empty(liveRdram))
            {
                std::snprintf(reason, reasonSize, "no disc layout in this session yet: loaded without the image check");
                return LoadCheck::Allow;
            }
            for (uint32_t row : kRows)
            {
                const uint32_t stateLsn = word(stateRdram, row), stateSize = word(stateRdram, row + 4u);
                const uint32_t liveLsn = word(liveRdram, row), liveSize = word(liveRdram, row + 4u);
                if (stateLsn == liveLsn && stateSize == liveSize)
                    continue;
                char name[kNameSize + 1u];
                fileName(liveRdram, row, name);
                // Sizes in MB; in bytes when that hides the difference.
                const bool bytes = stateSize != liveSize && stateSize / 1000000u == liveSize / 1000000u;
                char stateText[24], liveText[24];
                if (bytes)
                {
                    std::snprintf(stateText, sizeof stateText, "%#x bytes", stateSize);
                    std::snprintf(liveText, sizeof liveText, "%#x bytes", liveSize);
                }
                else
                {
                    std::snprintf(stateText, sizeof stateText, "%u MB", stateSize / 1000000u);
                    std::snprintf(liveText, sizeof liveText, "%u MB", liveSize / 1000000u);
                }
                std::snprintf(reason, reasonSize,
                              "saved with another disc image (%s at sector %#x, %s; this image has it at %#x, %s). Load it with "
                              "the image it was saved with, or load your save from the memory card.",
                              name, stateLsn, stateText, liveLsn, liveText);
                *refusedMessage = kRefused;
                return LoadCheck::Refuse;
            }
            return LoadCheck::Allow;
        }
    }

    ps2x::savestate::LoadCheck compare(const uint8_t *stateRdram, const uint8_t *liveRdram, const char *stateElfSha1,
                                       const char *liveElfSha1, char *reason, size_t reasonSize,
                                       const char **refusedMessage)
    {
        using ps2x::savestate::LoadCheck;
        if (stateElfSha1 && liveElfSha1 && std::strcmp(stateElfSha1, liveElfSha1) != 0)
        {
            std::snprintf(reason, reasonSize,
                          "saved with another game executable (%s sha1 %.8s; this session runs %.8s). Load it "
                          "with the image it was saved with, or load your save from the memory card.",
                          TOA_S("SLUS_213.86"), stateElfSha1, liveElfSha1);
            *refusedMessage = kRefusedElf;
            return LoadCheck::Refuse;
        }
        reason[0] = '\0';
        const LoadCheck rows = compareRows(stateRdram, liveRdram, reason, reasonSize, refusedMessage);
        if (rows == LoadCheck::Refuse || stateElfSha1 || !liveElfSha1)
            return rows;
        const size_t used = std::strlen(reason);
        std::snprintf(reason + used, reasonSize - used, "%sno executable digest in the state (saved by an older build): "
                      "loaded without the executable check", used ? "; " : "");
        return rows;
    }

    void install(PS2Runtime &)
    {
        if (const char *knob = std::getenv("TOA_STATE_IMAGE_CHECK"); knob && std::strcmp(knob, "0") == 0)
        {
            std::cerr << "[savestate] disc image check off (TOA_STATE_IMAGE_CHECK=0): states from another image load" << std::endl;
            return;
        }
        ps2x::savestate::setElfDigest(toa::elf_digest::runningElfSha1());
        ps2x::savestate::registerLoadCheck(&compare);
    }
}
