#include "extended_ram.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "ps2_runtime.h"
#include "ps2_runtime_macros.h"
#include "runtime/ps2_save_state.h"
#include "ps2x/state_io.h"

void sub_0032B4E0_0x32b4e0(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime);
void sub_0032A850_0x32a850(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime);

namespace toa::extended_ram
{
namespace
{
constexpr uint32_t kAlloc = TOA_A(0x32B4E0u);     // (heap, size): first fit, leaf
constexpr uint32_t kCreate = TOA_A(0x32A850u);    // makes the heap over the free EE RAM
constexpr uint32_t kHeapTable = TOA_A(0x5D8010u); // 12 bytes a heap: +4 free list, +8 used list
constexpr uint32_t kHeapIndex = TOA_A(0x5D68ACu); // the heap malloc uses, -1 before it is made
// A block: +0 previous, +4 next, +8 size. The mark sits before the region, so a state carries it with the region.
constexpr uint32_t kMark = PS2_EXT_RAM_BASE, kMagic = 0x58414F54u; // "TOAX"
constexpr uint32_t kRegion = PS2_EXT_RAM_BASE + 0x1000u, kRegionSize = PS2_EXT_RAM_SIZE - 0x2000u;
constexpr uint32_t kPage = 0x1000u;

enum class Mode { Off, On, Only } g_mode = Mode::On;
bool g_failed = false;

uint32_t r32(const uint8_t *rdram, uint32_t a)
{
    uint32_t v;
    std::memcpy(&v, rdram + (a & PS2_RAM_MASK), 4u);
    return v;
}
void w32(uint8_t *rdram, uint32_t a, uint32_t v) { std::memcpy(rdram + (a & PS2_RAM_MASK), &v, 4u); }

// The region becomes the last block of the heap's free list.
void graft(uint8_t *rdram, uint32_t heap)
{
    const uint32_t entry = r32(rdram, kHeapTable) + 12u * heap;
    uint32_t last = 0u, count = 0u, low = 0u;
    for (uint32_t b = r32(rdram, entry + 4u); b != 0u; b = r32(rdram, b + 4u))
    {
        if (b >= PS2_EXT_RAM_BASE || ++count > 1000000u)
        {
            g_failed = true;
            std::fprintf(stderr, "[ext-ram] the heap's free list is not as expected (block 0x%x): the game keeps its 32 MB\n", b);
            return;
        }
        last = b;
        low += r32(rdram, b + 8u);
    }
    w32(rdram, kRegion, last);
    w32(rdram, kRegion + 4u, 0u);
    w32(rdram, kRegion + 8u, kRegionSize);
    w32(rdram, last != 0u ? last + 4u : entry + 4u, kRegion);
    w32(rdram, kMark, kMagic);
    std::fprintf(stderr, "[ext-ram] %u MB added to the game's heap (%u KB were free in %u blocks)\n", kRegionSize >> 20, low >> 10, count);
    if (g_mode == Mode::Only) // test: the low blocks leave the free list for good
    {
        w32(rdram, entry + 4u, kRegion);
        w32(rdram, kRegion, 0u);
        std::fprintf(stderr, "[ext-ram] test: everything allocated from now on lives above 32 MB\n");
    }
}

void alloc(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    if (ctx->pc == kAlloc && r32(rdram, kMark) != kMagic && !g_failed)
        if (const uint32_t heap = GPR_U32(ctx, 4); heap < 4u && heap == r32(rdram, kHeapIndex))
            graft(rdram, heap);
    sub_0032B4E0_0x32b4e0(rdram, ctx, runtime);
}

void create(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    if (ctx->pc == kCreate) // a new heap: the region belongs to none
        w32(rdram, kMark, 0u);
    sub_0032A850_0x32a850(rdram, ctx, runtime);
}
} // namespace

bool active() { return g_mode != Mode::Off && !g_failed; }

void install(PS2Runtime &runtime)
{
    // A state holds the region's pages that are not all zero.
    ps2x::savestate::registerExtension(
        "extended-ram",
        [&runtime](ps2x::state::Writer &out) {
            const uint8_t *ext = runtime.memory().getRDRAM() + PS2_EXT_RAM_BASE;
            static const uint8_t zero[kPage] = {};
            std::vector<uint32_t> pages;
            for (uint32_t p = 0; p < PS2_EXT_RAM_SIZE / kPage; ++p)
                if (std::memcmp(ext + p * kPage, zero, kPage) != 0)
                    pages.push_back(p);
            uint32_t count = static_cast<uint32_t>(pages.size());
            ps2x::state::field(out, count);
            for (uint32_t p : pages)
            {
                ps2x::state::field(out, p);
                out.raw(ext + p * kPage, kPage);
            }
        },
        [&runtime](ps2x::state::Reader &in) {
            uint8_t *ext = runtime.memory().getRDRAM() + PS2_EXT_RAM_BASE;
            uint32_t count = 0u;
            ps2x::state::field(in, count);
            for (uint32_t i = 0; i < count; ++i)
            {
                uint32_t p = 0u;
                ps2x::state::field(in, p);
                if (p >= PS2_EXT_RAM_SIZE / kPage)
                    throw ps2x::state::Error("extended RAM page out of range");
                in.raw(ext + p * kPage, kPage);
            }
        });
    const char *v = std::getenv("TOA_EXT_RAM");
    const std::string mode = v ? v : "";
    g_mode = mode == "0" || mode == "off" ? Mode::Off : mode == "only" ? Mode::Only : Mode::On;
    if (g_mode == Mode::Off)
    {
        std::fprintf(stderr, "[ext-ram] off: the game keeps its 32 MB\n");
        return;
    }
    if (!runtime.replaceFunction(kAlloc, &alloc) || !runtime.replaceFunction(kCreate, &create))
    {
        g_mode = Mode::Off;
        std::fprintf(stderr, "[ext-ram] hooks missing: the game keeps its 32 MB\n");
    }
}
} // namespace toa::extended_ram
