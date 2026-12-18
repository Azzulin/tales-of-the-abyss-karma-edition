#pragma once
#include <cstdint>

struct R5900Context;

namespace toa::ram_guard
{
// Diagnosis (Windows hosts): TOA_RAM_GUARD="0-1000,57C000-57D000" makes those ranges of EE RAM read-only from the moment
// arm() is called; each write there is let through and logged with its value, the EE's registers and the host's call stack
// (module offsets, for llvm-symbolizer). At most three reports for one writing instruction. Nothing happens without the variable.
void arm(uint8_t *rdram, const R5900Context *ctx);
} // namespace toa::ram_guard
