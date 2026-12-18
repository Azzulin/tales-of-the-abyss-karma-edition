#include "battle_free_run.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "ps2_runtime.h"
#include "ps2_runtime_macros.h"
#include "runtime/ee_hold.h"

extern const uint32_t g_ps2RecompiledFunctionTableBase_btl;
extern const uint32_t g_ps2RecompiledFunctionTableEnd_btl;
extern PS2Runtime::RecompiledFunction g_ps2RecompiledFunctionTable_btl[];

namespace toa::battle_free_run
{
#if !(defined(TOA_REGION_JP) && TOA_REGION_JP)
namespace
{
constexpr uint32_t kMover = TOA_A(0x663EA0u);       // BTL: a party actor's movement and actions for one frame (actor)
constexpr uint32_t kHasSkill = TOA_A(0x69E100u);    // BTL: (actor, skill) nonzero when the character has that AD skill
constexpr uint32_t kSkillReturn = TOA_A(0x664264u); // the free run branch's call of it, with skill 5
constexpr uint32_t kBattlePtr = TOA_A(0x5D86E0u);   // *(gp - 0x4E10): the battle's state block
constexpr uint32_t kPadsPtr = TOA_A(0x5D8078u);     // *(gp - 0x5478): 4 pads of 0x7C bytes
constexpr uint32_t kFreeRunSkill = 5u;

constexpr uint32_t kMaskAttack = 0x22B0u, kMaskArte = 0x22B2u, kMaskGuard = 0x22B4u, kMaskFreeRun = 0x22BEu; // u16, battle state
constexpr uint32_t kActorControl = 0x249u; // u8: bits 0..2 control mode (2 auto), bits 6..7 the pad
constexpr uint32_t kPadSize = 0x7Cu, kPadLeftX = 0x30u, kPadLeftY = 0x34u, kPadHeld = 0x38u;
constexpr uint32_t kDpad = 0xF000u;
constexpr float kDeadZone = 0.5f; // the mover's own

PS2Runtime::RecompiledFunction g_mover = nullptr, g_hasSkill = nullptr;
bool g_inMover = false;   // a mover call with the mask held by us (the EE thread)
uint64_t g_runs = 0;      // frames run freely through the stick

template <typename T> T read(const uint8_t *rdram, uint32_t address)
{
    T value{};
    address &= PS2_RAM_MASK;
    if (address <= PS2_RAM_SIZE - sizeof(T))
        std::memcpy(&value, rdram + address, sizeof(T));
    return value;
}

template <typename T> void write(uint8_t *rdram, uint32_t address, T value)
{
    address &= PS2_RAM_MASK;
    if (address <= PS2_RAM_SIZE - sizeof(T))
        std::memcpy(rdram + address, &value, sizeof(T));
}

// The pad block of the player who controls this actor, or 0 when the stick should not run it.
uint32_t stickRun(const uint8_t *rdram, uint32_t actor)
{
    const uint32_t battle = read<uint32_t>(rdram, kBattlePtr), pads = read<uint32_t>(rdram, kPadsPtr);
    if (battle == 0u || pads == 0u || actor == 0u)
        return 0u;
    const uint8_t control = read<uint8_t>(rdram, actor + kActorControl);
    if ((control & 7u) == 2u) // auto: the AI moves it
        return 0u;
    const uint32_t pad = pads + (control >> 6) * kPadSize;
    const uint32_t held = read<uint32_t>(rdram, pad + kPadHeld);
    const uint32_t actions = read<uint16_t>(rdram, battle + kMaskAttack) | read<uint16_t>(rdram, battle + kMaskArte) |
                             read<uint16_t>(rdram, battle + kMaskGuard);
    const uint16_t freeRun = read<uint16_t>(rdram, battle + kMaskFreeRun);
    if (freeRun == 0u || (held & kDpad) != 0u || (held & actions) != 0u || (held & freeRun) != 0u)
        return 0u; // the d-pad keeps the line; an action, or the button itself, as in the game
    const float x = read<float>(rdram, pad + kPadLeftX), y = read<float>(rdram, pad + kPadLeftY);
    return std::sqrt(x * x + y * y) >= kDeadZone ? pad : 0u;
}

// TOA_FREE_RUN_LOG=1 (diagnosis): one line every 120 mover calls with what the stick rule saw.
void diagnose(const uint8_t *rdram, uint32_t actor)
{
    static const bool on = [] { const char *v = std::getenv("TOA_FREE_RUN_LOG"); return v && *v == '1'; }();
    static uint64_t calls = 0;
    if (!on || calls++ % 120u != 0u)
        return;
    const uint32_t battle = read<uint32_t>(rdram, kBattlePtr), pads = read<uint32_t>(rdram, kPadsPtr);
    const uint8_t control = read<uint8_t>(rdram, actor + kActorControl);
    const uint32_t pad = pads + (control >> 6) * kPadSize;
    std::fprintf(stderr, "[free-run] actor %08x control %02x pad %08x held %08x left %.2f,%.2f masks %04x %04x %04x run %04x\n", actor, control, pad,
                 read<uint32_t>(rdram, pad + kPadHeld), read<float>(rdram, pad + kPadLeftX), read<float>(rdram, pad + kPadLeftY),
                 read<uint16_t>(rdram, battle + kMaskAttack), read<uint16_t>(rdram, battle + kMaskArte), read<uint16_t>(rdram, battle + kMaskGuard),
                 read<uint16_t>(rdram, battle + kMaskFreeRun));
}

void mover(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    if (ctx->pc == kMover)
        diagnose(rdram, getRegU32(ctx, 4));
    const uint32_t pad = ctx->pc == kMover ? stickRun(rdram, getRegU32(ctx, 4)) : 0u;
    if (pad == 0u)
    {
        g_mover(rdram, ctx, runtime);
        return;
    }
    const uint32_t battle = read<uint32_t>(rdram, kBattlePtr);
    const uint32_t held = read<uint32_t>(rdram, pad + kPadHeld);
    write<uint32_t>(rdram, pad + kPadHeld, held | read<uint16_t>(rdram, battle + kMaskFreeRun));
    g_inMover = true;
    {
        const ps2x::EeHold hold; // the pad and the flag are put back when the mover is done
        g_mover(rdram, ctx, runtime);
    }
    g_inMover = false;
    // Put back what the pad read: other battle code (attack variants, guard moves) reads it later in the frame.
    if (read<uint32_t>(rdram, pad + kPadHeld) == (held | read<uint16_t>(rdram, battle + kMaskFreeRun)))
        write<uint32_t>(rdram, pad + kPadHeld, held);
    if (g_runs++ == 0u)
        std::fprintf(stderr, "[free-run] the left stick runs freely (first time)\n");
}

void hasSkill(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    if (g_inMover && ctx->pc == kHasSkill && getRegU32(ctx, 31) == kSkillReturn && getRegU32(ctx, 5) == kFreeRunSkill)
    {
        setReturnU32(ctx, 1u);
        ctx->pc = kSkillReturn;
        return;
    }
    g_hasSkill(rdram, ctx, runtime);
}

bool bind(uint32_t address, PS2Runtime::RecompiledFunction fn, PS2Runtime::RecompiledFunction &orig)
{
    const uint32_t base = g_ps2RecompiledFunctionTableBase_btl, end = g_ps2RecompiledFunctionTableEnd_btl;
    if (address < base || address >= end || (address & 3u) != 0u)
        return false;
    PS2Runtime::RecompiledFunction &slot = g_ps2RecompiledFunctionTable_btl[(address - base) >> 2];
    if (!slot)
        return false;
    orig = slot;
    slot = fn;
    return true;
}
} // namespace

void install(PS2Runtime &)
{
    const char *mode = std::getenv("TOA_FREE_RUN");
    if (mode && std::string(mode) == "original")
    {
        std::fprintf(stderr, "[free-run] the game's own rule (free run button and skill)\n");
        return;
    }
    if (!bind(kMover, &mover, g_mover) || !bind(kHasSkill, &hasSkill, g_hasSkill))
    {
        std::fprintf(stderr, "[free-run] hooks missing: free run keeps the game's own rule\n");
        return;
    }
    std::fprintf(stderr, "[free-run] on: the left stick runs freely in battle, the d-pad keeps the line\n");
}
#else
void install(PS2Runtime &) {}
#endif
} // namespace toa::battle_free_run
