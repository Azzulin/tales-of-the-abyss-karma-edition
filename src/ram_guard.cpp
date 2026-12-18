#include "ram_guard.h"

#ifdef _WIN32
// Before windows.h: it defines names these headers use (STATUS_BREAKPOINT).
#include "ps2_runtime.h"
#include "ps2_runtime_macros.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <unordered_map>
#include <vector>

namespace toa::ram_guard
{
namespace
{
struct Range
{
    uint32_t from, to;
};
std::vector<Range> g_ranges;
uint8_t *g_rdram = nullptr;
const R5900Context *g_ctx = nullptr;
uintptr_t g_module = 0u;
constexpr uintptr_t kPage = 0x1000u;
thread_local uintptr_t t_page = 0u;    // opened for the instruction being stepped
thread_local uint32_t t_report = ~0u;  // guest address to show after it

void protect(uintptr_t page, DWORD how)
{
    DWORD old = 0;
    VirtualProtect(reinterpret_cast<void *>(page), kPage, how, &old);
}

bool watchedPage(uintptr_t page)
{
    const uintptr_t base = reinterpret_cast<uintptr_t>(g_rdram);
    for (const Range &r : g_ranges)
        if (page + kPage > base + r.from && page < base + r.to)
            return true;
    return false;
}

LONG CALLBACK handler(EXCEPTION_POINTERS *e)
{
    const EXCEPTION_RECORD &r = *e->ExceptionRecord;
    if (r.ExceptionCode == EXCEPTION_SINGLE_STEP && t_page != 0u)
    {
        if (t_report != ~0u)
            std::fprintf(stderr, "[ram-guard]   0x%x now %08x %08x\n", t_report, *reinterpret_cast<uint32_t *>(g_rdram + (t_report & ~3u)),
                         *reinterpret_cast<uint32_t *>(g_rdram + (t_report & ~3u) + 4u));
        t_report = ~0u;
        protect(t_page, PAGE_READONLY);
        t_page = 0u;
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    if (r.ExceptionCode != EXCEPTION_ACCESS_VIOLATION || r.NumberParameters < 2 || r.ExceptionInformation[0] != 1u)
        return EXCEPTION_CONTINUE_SEARCH;
    const uintptr_t at = r.ExceptionInformation[1], page = at & ~(kPage - 1u);
    if (!watchedPage(page))
        return EXCEPTION_CONTINUE_SEARCH;
    const uint32_t guest = static_cast<uint32_t>(at - reinterpret_cast<uintptr_t>(g_rdram));
    bool inside = false;
    for (const Range &range : g_ranges)
        inside = inside || (guest >= range.from && guest < range.to);
    static std::unordered_map<uintptr_t, int> seen;
    static int total = 0;
    if (inside && total < 200 && seen[e->ContextRecord->Rip]++ < 3)
    {
        ++total;
        const R5900Context &c = *g_ctx;
        std::fprintf(stderr, "[ram-guard] write at 0x%x, host +0x%llx, pc 0x%x ra 0x%x sp 0x%x a0 %x a1 %x a2 %x a3 %x s0 %x s1 %x s2 %x s3 %x\n", guest,
                     static_cast<unsigned long long>(e->ContextRecord->Rip - g_module), c.pc, getRegU32(&c, 31), getRegU32(&c, 29), getRegU32(&c, 4),
                     getRegU32(&c, 5), getRegU32(&c, 6), getRegU32(&c, 7), getRegU32(&c, 16), getRegU32(&c, 17), getRegU32(&c, 18), getRegU32(&c, 19));
        void *frames[40];
        const USHORT n = CaptureStackBackTrace(0, 40, frames, nullptr);
        std::fprintf(stderr, "[ram-guard]   stack");
        for (USHORT i = 0; i < n; ++i)
            std::fprintf(stderr, " 0x%llx", static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(frames[i]) - g_module));
        std::fprintf(stderr, "\n[ram-guard]   guest");
        // The EE stack's words that follow a call (jal or jalr two instructions before).
        const uint32_t sp = getRegU32(&c, 29) & PS2_RAM_MASK;
        int shown = 0;
        for (uint32_t a = sp & ~7u; a < sp + 0x800u && a + 4u <= PS2_RAM_SIZE && shown < 16; a += 8u)
        {
            const uint32_t ra = *reinterpret_cast<const uint32_t *>(g_rdram + a);
            if (ra < 0x100008u || ra >= 0x6D0580u || (ra & 3u) != 0u)
                continue;
            const uint32_t op = *reinterpret_cast<const uint32_t *>(g_rdram + ra - 8u);
            if ((op >> 26) == 3u || ((op >> 26) == 0u && (op & 0x3Fu) == 9u))
                std::fprintf(stderr, " 0x%x", ra), ++shown;
        }
        std::fprintf(stderr, "\n");
        t_report = guest;
    }
    protect(page, PAGE_READWRITE);
    t_page = page;
    e->ContextRecord->EFlags |= 0x100u; // one step, then read-only again
    return EXCEPTION_CONTINUE_EXECUTION;
}
} // namespace

void arm(uint8_t *rdram, const R5900Context *ctx)
{
    static bool done = false;
    const char *text = std::getenv("TOA_RAM_GUARD");
    if (done || !text || !*text)
        return;
    done = true;
    for (const char *p = text; *p;)
    {
        char *end = nullptr;
        const uint32_t from = std::strtoul(p, &end, 16);
        if (*end != '-')
            break;
        const uint32_t to = std::strtoul(end + 1, &end, 16);
        if (to > from && to <= PS2_RAM_SIZE)
            g_ranges.push_back({from, to});
        p = *end == ',' ? end + 1 : end;
        if (*end != ',')
            break;
    }
    g_rdram = rdram;
    g_ctx = ctx;
    g_module = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    AddVectoredExceptionHandler(1, &handler);
    for (const Range &r : g_ranges)
    {
        const uintptr_t base = reinterpret_cast<uintptr_t>(rdram);
        for (uintptr_t page = (base + r.from) & ~(kPage - 1u); page < base + r.to; page += kPage)
            protect(page, PAGE_READONLY);
        std::fprintf(stderr, "[ram-guard] 0x%x..0x%x guarded\n", r.from, r.to);
    }
}
} // namespace toa::ram_guard
#else
namespace toa::ram_guard
{
void arm(uint8_t *, const R5900Context *) {}
} // namespace toa::ram_guard
#endif
