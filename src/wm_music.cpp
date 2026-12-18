#include "wm_music.h"

#include "ps2_runtime.h"
#include "ps2_runtime_macros.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

void sub_00337940_0x337940(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime);

// GitHub issue 11 (wm-music-1213). The world map overlay (OV_PDVD_FIELD: world map entry sub_0065CCD0 /
// sub_00652AD0 / sub_0065F480, vehicle change sub_00683480) picks its music from script variable 0x152, 0x153 or
// 0x154 by vehicle (work + 0x550 = 0 / 1 / 2) and plays it with sub_00337940(id) -> sub_003374A0(id, 0, 0x7F, 0).
// Id 0 is "keep the current track": it is not in the stream table at 0x540A20, so nothing changes. The scripts set
// 0x152-0x154 only through one shared script function; its "keep" pattern (0 / 0 / 0) is set from the Kaitzur /
// Katsbert ferry events on (story variable 0x88 about 1007000) and stays until the fall of Akzeriuth (0x88 1012999 ->
// 2013000), so in that stretch the world map keeps the last town's track (Desert Oasis, Baticul, ...). Before it the
// variables hold 2 / 8 / 7, after it 3 / 3 / 3 and then 2 / 8 / 7 again.
//
// The replacement turns that 0 into the world map theme 2 / 8 / 7 by vehicle (sequenced tracks), only when every
// one of these holds:
//   - the call comes from the world map code: overlay id 3 (FIELD) and $ra inside the overlay's range;
//   - the map is the world map (8000);
//   - story variable 0x88 is in [kStoryLo, kStoryHi): Katsbert ferry .. fall of Akzeriuth;
//   - variables 0x152-0x154 are all 0.
// Anything else runs unchanged. A later 0 / 0 / 0 stretch (Yulia City .. Aramis Spring) is left as it is and named
// once per vehicle. Script music commands reach sub_003374A0 through sub_00338A00 and are not affected. No game
// variable is written.
namespace toa::wm_music
{
namespace
{
    constexpr uint32_t kEntry = TOA_A(0x337940u);       // play main BGM(a0 = id): sub_003374A0(id, 0, 0x7F, 0)
    constexpr uint32_t kOverlayId = TOA_A(0x64B884u);   // id in the loaded overlay's header: 3 = FIELD (world map)
    constexpr uint32_t kOverlayLo = TOA_A(0x64B880u);   // overlay load range (all four overlays share it)
    constexpr uint32_t kOverlayHi = TOA_A(0x6D0580u);
    constexpr uint32_t kCurMap = TOA_A(0x5D7AE0u);      // current map id; 8000 = world map
    constexpr uint32_t kWorldMap = 8000u;
    constexpr uint32_t kVarTable = TOA_A(0x5F4FC0u);    // pointer to the script variables: 8 B each, int value at +4
    constexpr uint32_t kWork = TOA_A(0x5D9008u);        // pointer to the world map work area; vehicle byte at +0x550
    constexpr uint32_t kVehicleOff = 0x550u;
    constexpr uint32_t kStoryVar = 0x88u;        // story progress (1EEESSS: episode, step)
    constexpr uint32_t kStoryLo = 1007000u;      // Kaitzur / Katsbert ferry (the "keep" set starts around here)
    constexpr uint32_t kStoryHi = 2013000u;      // fall of Akzeriuth: the scripts set 3 / 3 / 3 again
    constexpr uint32_t kMusicVar = 0x152u;       // 0x152-0x154 by vehicle
    constexpr uint32_t kTheme[3] = {2u, 8u, 7u}; // what 0x152 / 0x153 / 0x154 hold before the stretch

    constexpr uint32_t kAdxBgm = TOA_A(0x5D68CCu);      // s16 id of the ADX track playing on the main BGM channel
    constexpr uint32_t kSeenMax = 32u;           // bound on the "not changed" lines

    bool g_enabled = true;
    bool g_logged = false;
    uint64_t g_seen[kSeenMax] = {};
    uint32_t g_seenCount = 0u;

    bool inRam(uint32_t address, uint32_t size)
    {
        return address < PS2_RAM_SIZE && size <= PS2_RAM_SIZE - address;
    }

    // Plain EE RAM reads (main RAM only; every address here is a game global or a pointer read from one).
    uint32_t rd32(const uint8_t *rdram, uint32_t address)
    {
        uint32_t v = 0u;
        address &= PS2_RAM_MASK;
        if (inRam(address, 4u))
            std::memcpy(&v, rdram + address, 4u);
        return v;
    }

    uint32_t rd16(const uint8_t *rdram, uint32_t address)
    {
        uint16_t v = 0u;
        address &= PS2_RAM_MASK;
        if (inRam(address, 2u))
            std::memcpy(&v, rdram + address, 2u);
        return v;
    }

    uint32_t rd8(const uint8_t *rdram, uint32_t address)
    {
        address &= PS2_RAM_MASK;
        return inRam(address, 1u) ? rdram[address] : 0u;
    }

    uint32_t var(const uint8_t *rdram, uint32_t table, uint32_t index)
    {
        return rd32(rdram, table + index * 8u + 4u);
    }

    // The theme to play instead of id 0, or 0 when the call is not the world map's "keep" inside the stretch.
    uint32_t replacement(uint8_t *rdram, R5900Context *ctx)
    {
        if (static_cast<int16_t>(GPR_U32(ctx, 4) & 0xFFFFu) != 0)
            return 0u;
        const uint32_t ra = GPR_U32(ctx, 31);
        if (ra < kOverlayLo || ra >= kOverlayHi || rd32(rdram, kOverlayId) != 3u || rd32(rdram, kCurMap) != kWorldMap)
            return 0u;
        const uint32_t table = rd32(rdram, kVarTable) & PS2_RAM_MASK;
        if (table == 0u || !inRam(table, (kMusicVar + 3u) * 8u))
            return 0u;
        for (uint32_t i = 0u; i < 3u; ++i)
            if (var(rdram, table, kMusicVar + i) != 0u)
                return 0u;
        const uint32_t story = var(rdram, table, kStoryVar);
        const uint32_t work = rd32(rdram, kWork) & PS2_RAM_MASK;
        const uint32_t vehicle = (work != 0u && inRam(work + kVehicleOff, 1u)) ? rd8(rdram, work + kVehicleOff) : 0u;
        if (story < kStoryLo || story >= kStoryHi)
        {
            // Not rewritten: a 0 / 0 / 0 set outside the stretch (Yulia City .. Aramis Spring). One line per
            // (episode, vehicle).
            const uint64_t key = (uint64_t(story / 1000u) << 8) | (vehicle & 0xFFu);
            bool seen = false;
            for (uint32_t i = 0u; i < g_seenCount; ++i)
                seen = seen || g_seen[i] == key;
            if (!seen && g_seenCount < kSeenMax)
            {
                g_seen[g_seenCount++] = key;
                std::fprintf(stderr, "[wm-music] world map entry keeps the previous track, not changed: story %u "
                                     "(outside %u-%u), vehicle %u, ADX track %d still playing\n",
                             story, kStoryLo, kStoryHi - 1u, vehicle,
                             static_cast<int>(static_cast<int16_t>(rd16(rdram, kAdxBgm))));
            }
            return 0u;
        }
        const uint32_t theme = kTheme[vehicle < 3u ? vehicle : 0u];
        if (!g_logged)
        {
            g_logged = true;
            std::fprintf(stderr, "[wm-music] world map entry would keep the previous track (story %u, vehicle %u, "
                                 "ADX track %d): playing world map theme %u (TOA_WM_MUSIC_FIX=0 keeps the retail "
                                 "behaviour)\n",
                         story, vehicle, static_cast<int>(static_cast<int16_t>(rd16(rdram, kAdxBgm))), theme);
        }
        return theme;
    }

    void handler(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        if (g_enabled && ctx->pc == kEntry)
        {
            if (const uint32_t theme = replacement(rdram, ctx))
                SET_GPR_U64(ctx, 4, theme);
        }
        sub_00337940_0x337940(rdram, ctx, runtime);
    }
}

void install(PS2Runtime &runtime)
{
    const char *value = std::getenv("TOA_WM_MUSIC_FIX");
    g_enabled = !(value && std::strcmp(value, "0") == 0);
    if (!g_enabled)
    {
        std::fprintf(stderr, "[wm-music] off (TOA_WM_MUSIC_FIX=0)\n");
        return;
    }
    if (!runtime.replaceFunction(kEntry, &handler))
    {
        std::fprintf(stderr, "[wm-music] could not bind 0x%x: the world map may keep an event track (issue 11)\n",
                     kEntry);
        return;
    }
    std::fprintf(stderr, "[wm-music] on: world map theme from the Katsbert ferry to the fall of Akzeriuth "
                         "(story %u-%u) when the scripts leave it at 0\n", kStoryLo, kStoryHi - 1u);
}
}
