#include "npc_unstick.h"

#include "field60_rules.h"
#include "ps2_runtime.h"
#include "ps2_runtime_macros.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>


namespace toa::npc_unstick
{
namespace
{
    constexpr uint32_t kMover = TOA_A(0x28E3E0u);      // oCNpc move step, once per tick per NPC ($a0 = the NPC)
    constexpr uint32_t kCurrentMap = TOA_A(0x5D7AE0u); // the field's current map
    constexpr uint32_t kVarTable = TOA_A(0x5F4FC0u);   // pointer to the script variables: 8 B each, int value at +4
    constexpr uint32_t kStoryVar = 0x88u;              // story progress
    // oCNpc fields (the mover's reads): position, walk target, move mode (1 = walk to the target), busy (the script
    // waits on it), distance kind (bit 6: 3D, else x/z)
    constexpr uint32_t kPos = 0x18u, kTarget = 0x6D4u, kMode = 0x6CEu, kBusy = 0x6CDu, kKind = 0x780u;
    constexpr float kNear = 6.0f, kStep = 0.05f;
    constexpr int kStillCalls = 30; // ~1 s at 30 ticks
    constexpr int kSlots = 16;

    PS2Runtime::RecompiledFunction g_orig = nullptr;
    // EE thread only (the mover runs on it)
    struct Watch { uint32_t obj; float d; int still; };
    Watch g_watch[kSlots] = {};
    bool g_any = false;
    unsigned g_snaps = 0;

    bool inRam(uint32_t a, uint32_t n) { return a < PS2_RAM_SIZE && n <= PS2_RAM_SIZE - a; }
    uint32_t load32(const uint8_t *rdram, uint32_t a)
    {
        uint32_t v = 0;
        if (inRam(a, 4))
            std::memcpy(&v, rdram + a, 4);
        return v;
    }
    float loadf(const uint8_t *rdram, uint32_t a)
    {
        const uint32_t v = load32(rdram, a);
        float f;
        std::memcpy(&f, &v, 4);
        return f;
    }
    void storef(uint8_t *rdram, uint32_t a, float f)
    {
        if (inRam(a, 4))
            std::memcpy(rdram + a, &f, 4);
    }

    bool held(const uint8_t *rdram)
    {
        const uint32_t vars = load32(rdram, kVarTable);
        return vars != 0u && field60::rules::hold30(load32(rdram, kCurrentMap), load32(rdram, vars + kStoryVar * 8u + 4u));
    }

    void check(uint8_t *rdram, uint32_t obj)
    {
        if (!inRam(obj, kKind + 1u) || rdram[obj + kMode] != 1u || rdram[obj + kBusy] == 0u)
        {
            for (Watch &s : g_watch) // not walking (arrived, idle, another move): a later walk starts its count afresh
                if (s.obj == obj)
                    s = {};
            return;
        }
        const bool d3 = (rdram[obj + kKind] & 0x40u) != 0u;
        const float dx = loadf(rdram, obj + kTarget) - loadf(rdram, obj + kPos);
        const float dy = d3 ? loadf(rdram, obj + kTarget + 4u) - loadf(rdram, obj + kPos + 4u) : 0.0f;
        const float dz = loadf(rdram, obj + kTarget + 8u) - loadf(rdram, obj + kPos + 8u);
        const float d = std::sqrt(dx * dx + dy * dy + dz * dz);
        Watch *w = nullptr, *free = nullptr;
        for (Watch &s : g_watch)
        {
            if (s.obj == obj)
                w = &s;
            else if (!free && s.obj == 0u)
                free = &s;
        }
        if (!(d >= 1.0f && d < kNear) || !std::isfinite(d))
        {
            if (w)
                *w = {};
            return;
        }
        if (!w)
        {
            if (!free)
                return;
            *free = {obj, d, 0};
            g_any = true;
            return;
        }
        w->still = w->d - d > kStep ? 0 : w->still + 1;
        w->d = d;
        if (w->still < kStillCalls)
            return;
        // put it on the target; the original then takes its own arrival path (busy 0, idle animation, facing)
        storef(rdram, obj + kPos, loadf(rdram, obj + kTarget));
        if (d3)
            storef(rdram, obj + kPos + 4u, loadf(rdram, obj + kTarget + 4u));
        storef(rdram, obj + kPos + 8u, loadf(rdram, obj + kTarget + 8u));
        *w = {};
        if (g_snaps++ < 32u)
            std::fprintf(stderr, "[npc-unstick] obj %08x map %u: stood %.1f short of its walk target, put on it\n", obj,
                         load32(rdram, kCurrentMap), d);
    }

    void mover(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        if (ctx->pc == kMover)
        {
            if (held(rdram))
                check(rdram, GPR_U32(ctx, 4));
            else if (g_any)
            {
                for (Watch &s : g_watch)
                    s = {};
                g_any = false;
            }
        }
        g_orig(rdram, ctx, runtime);
    }
}

void install(PS2Runtime &)
{
    const char *value = std::getenv("TOA_NPC_UNSTICK");
    if (value && std::strcmp(value, "0") == 0)
        return;
    const uint32_t base = g_ps2RecompiledFunctionTableBase, end = g_ps2RecompiledFunctionTableEnd;
    PS2Runtime::RecompiledFunction *slot =
        kMover >= base && kMover < end ? &g_ps2RecompiledFunctionTable[(kMover - base) >> 2] : nullptr;
    if (!slot || !*slot || *slot == &mover)
    {
        std::fprintf(stderr, "[npc-unstick] off: the mover is missing from the table\n");
        return;
    }
    g_orig = *slot;
    *slot = &mover;
}
}
