#pragma once

#include "runtime/ps2_save_state.h"

#include <cstddef>
#include <cstdint>

class PS2Runtime;

// state-image-1213: a save state made with another disc image is not loaded (the undub moves every CVM file, so such a
// state reads the wrong sectors: silent skits, broken data). The image's identity is the game's own CVM file table in
// EE RAM (9 rows: sector + size, filled when the game opens its files), which every state already carries. Since
// es-core-1214 also the executable: a patched image (another executable, the same CVM table) passes the table check, so
// states carry the running ELF's SHA-1 (ELFC footer) and one of another ELF is refused too.
namespace toa::state_image
{
    // The check itself (pure, unit-tested): Refuse when both ELF digests are known and differ, or when the 9 rows
    // differ (reason names the first differing file); Allow otherwise, with a warning in reason when the state has no
    // ELF digest (an older build's) or either table is still empty.
    ps2x::savestate::LoadCheck compare(const uint8_t *stateRdram, const uint8_t *liveRdram, const char *stateElfSha1,
                                       const char *liveElfSha1, char *reason, size_t reasonSize,
                                       const char **refusedMessage);

    // Registers compare as the runtime's load check and the running ELF's SHA-1 as the states' digest;
    // TOA_STATE_IMAGE_CHECK=0 leaves both off.
    void install(PS2Runtime &runtime);
}
