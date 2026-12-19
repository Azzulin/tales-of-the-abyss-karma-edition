#include "ng_plus.h"

#include "ps2_runtime.h"
#include "ps2_runtime_macros.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

void sub_00340E90_0x340e90(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime);

// How the game keeps Grade (SLUS-21386 addresses):
//  - Grade is s32 at g_Game (*0x5D7808) + 0x3D0BC, internal = shown x 100, clamped to +-999,999,999 by sub_002301B0;
//    the shop shows internal / 100 (sub_003AA1B0 -> +0x1B8) and charges cost x 100 (sub_003A9830).
//  - The shop's open routine sub_003AA1B0 first refunds the bonuses in the bit mask g_Game + 0x3D0C0 (28 items) and
//    then adds 150,000 internal (the +1,500 clear bonus).
//  - The New Game reset sub_00231540 sets Grade to 0 but leaves the mask, so a bonus bought earlier in the same run would
//    stay in the next new game: clearBought() is called for every new game.
namespace toa::ng_plus
{
namespace
{
    constexpr uint32_t kGamePtr = TOA_A(0x5D7808u);
    constexpr uint32_t kMenuManager = TOA_A(0x638A00u);
    constexpr uint32_t kMenuOpen = TOA_A(0x638A04u);
    constexpr uint32_t kGradeOff = 0x3D0BCu, kBoughtOff = 0x3D0C0u;
    constexpr uint32_t kShopBonus = 150000u;   // internal Grade the shop adds when it opens
    constexpr uint32_t kDefaultShown = 10000u; // what the shop shows by default
    constexpr uint32_t kMaxShown = 9999999u;
    constexpr uint32_t kRamMask = PS2_RAM_SIZE - 1u;

    uint32_t rd32(const uint8_t *rdram, uint32_t a)
    {
        uint32_t v = 0u;
        std::memcpy(&v, rdram + (a & kRamMask & ~3u), 4u);
        return v;
    }
    void wr32(uint8_t *rdram, uint32_t a, uint32_t v) { std::memcpy(rdram + (a & kRamMask & ~3u), &v, 4u); }

    uint32_t readSetting()
    {
        const char *text = std::getenv("TOA_NGPLUS_GRADE");
        if (text == nullptr || *text == '\0')
            return kDefaultShown;
        char *end = nullptr;
        const unsigned long v = std::strtoul(text, &end, 10);
        if (end == text || *end != '\0' || v > kMaxShown)
        {
            std::fprintf(stderr, "[ng-plus] TOA_NGPLUS_GRADE=%s is not 0..%u: %u\n", text, kMaxShown, kDefaultShown);
            return kDefaultShown;
        }
        return static_cast<uint32_t>(v);
    }
}

uint32_t shopGrade()
{
    static const uint32_t value = readSetting();
    return value;
}

void prepareFreshGame(uint8_t *rdram)
{
    const uint32_t game = rd32(rdram, kGamePtr);
    if (game == 0u)
        return;
    const uint64_t want = uint64_t{shopGrade()} * 100u;
    const uint32_t internal = want > kShopBonus ? static_cast<uint32_t>(want - kShopBonus) : 0u;
    wr32(rdram, game + kGradeOff, internal);
    wr32(rdram, game + kBoughtOff, 0u);
    std::fprintf(stderr, "[ng-plus] fresh game: Grade %u internal (shop shows %llu with its +1500)\n", internal,
                 static_cast<unsigned long long>((uint64_t{internal} + kShopBonus) / 100u));
}

void clearBought(uint8_t *rdram)
{
    if (const uint32_t game = rd32(rdram, kGamePtr); game != 0u)
        wr32(rdram, game + kBoughtOff, 0u);
}

void openShop(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    SET_GPR_U32(ctx, 4, kMenuManager);
    SET_GPR_U32(ctx, 5, 0x7Fu);
    ctx->pc = TOA_A(0x340E90u); // its entry (the generated code resumes by pc)
    sub_00340E90_0x340e90(rdram, ctx, runtime);
}

bool menuOpen(const uint8_t *rdram)
{
    return rd32(rdram, kMenuOpen) != 0u;
}
}
