#pragma once
#include <cstdint>

class PS2Runtime;

// The port's own 96 MB of EE RAM above the retail console's 32 (PS2_EXT_RAM_BASE up, runtime/ps2_memory.h), given to the
// game's heap as a second free region. The heap (sub_0032A850 makes it, sub_0032B4E0 allocates: first fit on a free list in
// address order) uses its own 32 MB part first and goes on above it, so nothing the game does in its own memory moves, and
// no allocation fails for want of console memory: what this port adds (the battle's whole cast kept loaded, larger models
// and textures) uses the game's own loaders. TOA_EXT_RAM=0 leaves the game its 32 MB; TOA_EXT_RAM=only (test) fills the
// low part's free blocks so that everything allocated afterwards lives above it.
namespace toa::extended_ram
{
void install(PS2Runtime &runtime);
bool active();
} // namespace toa::extended_ram
