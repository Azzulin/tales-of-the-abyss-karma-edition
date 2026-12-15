#pragma once

class PS2Runtime;

namespace toa::undub_talk
{
    // An undubbed image's SLUS_213.86 differs from the USA one in one word: the script "talk" command (sub_00244550)
    // has a nop at 0x2445e8 where the USA code skips the voice in skits (mode 11). The recompiled code comes from the
    // USA word, so when the disc image's own SLUS_213.86 has that word 0 (the ELF in memory only when the image's word
    // cannot be read: the extracted disc folder can stem from another image) this binds a copy of the function whose
    // branch is never taken; skits then play their voices. An unknown word binds nothing. One log line every boot
    // names both words and their files. Call after loadELF, with the I/O paths set.
    void install(PS2Runtime &runtime);
}
