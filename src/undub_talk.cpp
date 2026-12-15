#include "undub_talk.h"

#include "ps2_runtime.h"
#include "ps2_runtime_macros.h"
#include "ps2_syscalls.h"
#include "ps2_stubs.h"
#include "runtime/ps2_cd_image.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>

#ifdef PS2_FUNCTION_LOG_TRACKER
#include "ps2_log.h"
#endif

// The generated function (the USA copy), put back when binding the copy fails part way.
void sub_00244550_0x244550(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime);

namespace
{
#include "../generated/undub_talk_variant.inc" // sub_00244550_undub, written by tools/gen_undub_talk.py (USA only)

    constexpr uint32_t kBranch = 0x2445E8u;     // beq $a1,$v1 (mode 11: skip the talk's voice); 0 in the undub ELF
    constexpr uint32_t kUsaWord = 0x10A3001Eu;
    // The function's entry and every point the dispatcher can resume it at: all must run the copy.
    constexpr uint32_t kEntries[] = {0x244550u, 0x2445D0u, 0x2445D4u, 0x244624u, 0x24463Cu,
                                     0x24465Cu, 0x24466Cu, 0x24467Cu, 0x244694u};
}

namespace
{
    constexpr uint64_t kBranchFileOffset = 0x1446E8u; // kBranch in SLUS_213.86 (first LOAD segment at file 0x100000)

    enum class Word { Usa, Zero, Unknown, Unread };

    Word classify(bool read, uint32_t word)
    {
        if (!read)
            return Word::Unread;
        return word == kUsaWord ? Word::Usa : word == 0u ? Word::Zero : Word::Unknown;
    }

    std::string utf8(const std::filesystem::path &path)
    {
        const std::u8string text = path.u8string();
        return std::string(text.begin(), text.end());
    }

    std::string wordText(bool read, uint32_t word)
    {
        char text[16];
        if (!read)
            return "unread";
        std::snprintf(text, sizeof(text), "%08x", word);
        return text;
    }

    // The word in the disc image's own SLUS_213.86. The image supplies every sector the game reads (the voices too),
    // while the ELF in memory comes from the extracted disc folder, which can stem from another image.
    bool readImageWord(uint32_t &word)
    {
        PS2CdImage &image = PS2CdImage::instance();
        PS2CdImage::Entry entry;
        if (!image.ensureOpenFromIoPaths() || !image.find("cdrom0:\\SLUS_213.86;1", entry) || entry.directory ||
            entry.size < kBranchFileOffset + sizeof(word))
            return false;
        return image.read(uint64_t{entry.lba} * PS2CdImage::kSectorSize + kBranchFileOffset, &word, sizeof(word));
    }

    bool bindCopy(PS2Runtime &runtime)
    {
        for (const uint32_t entry : kEntries)
        {
            if (!runtime.replaceFunction(entry, &sub_00244550_undub))
            {
                // A part bound would mix both copies; put the USA one back everywhere.
                std::fprintf(stderr, "[undub] could not bind 0x%x: skit voices left as in the USA code\n", entry);
                for (const uint32_t back : kEntries)
                    runtime.replaceFunction(back, &sub_00244550_0x244550);
                return false;
            }
        }
        return true;
    }
}

namespace toa::undub_talk
{
void install(PS2Runtime &runtime)
{
    uint32_t elfWord = 0u;
    std::memcpy(&elfWord, runtime.memory().getRDRAM() + kBranch, sizeof(elfWord));
    uint32_t isoWord = 0u;
    const bool isoRead = readImageWord(isoWord);
    const Word elf = classify(true, elfWord);
    const Word iso = classify(isoRead, isoWord);
    // The image decides (its sectors hold the voices); the ELF only when the image's word cannot be read. An unknown
    // word on either side binds nothing.
    const bool unknown = elf == Word::Unknown || iso == Word::Unknown;
    const bool on = !unknown && (iso == Word::Unread ? elf == Word::Zero : iso == Word::Zero) && bindCopy(runtime);
    const PS2Runtime::IoPaths &paths = PS2Runtime::getIoPaths();
    std::fprintf(stderr, "[undub] talk word 0x%x: elf=%s (%s) iso=%s (%s) -> skit voices %s%s\n", kBranch,
                 wordText(true, elfWord).c_str(), utf8(paths.elfPath).c_str(), wordText(isoRead, isoWord).c_str(),
                 utf8(paths.cdImage).c_str(), on ? "on" : "off", unknown ? " (unknown word: USA code kept)" : "");
    if (elf != Word::Unknown && iso != Word::Unread && iso != Word::Unknown && elf != iso)
        std::fprintf(stderr, "[undub] the disc folder's SLUS_213.86 comes from another image than the disc image\n");
}
}
