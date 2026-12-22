#include "battle_general.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "ps2_runtime.h"
#include "ps2_runtime_macros.h"
#include "runtime/ee_hold.h"

extern const uint32_t g_ps2RecompiledFunctionTableBase_btl;
extern const uint32_t g_ps2RecompiledFunctionTableEnd_btl;
extern PS2Runtime::RecompiledFunction g_ps2RecompiledFunctionTable_btl[];

namespace toa::battle_general
{
#if !(defined(TOA_REGION_JP) && TOA_REGION_JP)
namespace
{
constexpr uint32_t kDecide = TOA_A(0x665A70u);     // BTL: (actor) what a fighter asks for this frame, by its control mode
constexpr uint32_t kSelectMove = TOA_A(0x68C730u); // BTL: (actor, move) an enemy takes a move of its file: range, target, arte
constexpr uint32_t kHeld = TOA_A(0x67CF10u);       // BTL: () the fighter the player holds: the first of the party who is not automatic
constexpr uint32_t kHasSkill = TOA_A(0x69E100u);   // BTL: (actor, skill) an AD skill; an enemy has none, so it could not step back
constexpr uint32_t kBattlePtr = TOA_A(0x5D86E0u);
constexpr uint32_t kPadsPtr = TOA_A(0x5D8078u);
constexpr uint32_t kActors = 0x99070u, kActorSize = 0x2D10u, kEnemies = 0x2291u, kEnemyOrder = 0x229Au;
constexpr uint32_t kMaskAttack = 0x22B0u, kMaskArte = 0x22B2u;
constexpr uint32_t kControl = 0x249u, kRequest = 0x6Au, kAction = 0x68u, kStats = 0x30u, kMoveCount = 0x120u;
constexpr uint32_t kPadLeftX = 0x30u, kPadLeftY = 0x34u, kPadHeld = 0x38u, kPadPressed = 0x40u;

constexpr uint32_t kState = 4u, kMotion = 0x2BE8u, kPosition = 0x2800u, kCameraActor = 0x10Cu, kLeader = 0x2240u, kVitals = 0x2Cu, kArte = 0x2B44u, kArteTimeline = 0x2B50u, kSide = 0x24Au, kRecord = 0x28u, kTarget = 0x40u;

PS2Runtime::RecompiledFunction g_decide = nullptr, g_held = nullptr, g_hasSkill = nullptr;
int g_enemy = -1;
bool g_quiet = false; // TOA_PLAY_QUIET=1: the party stands still, each change of the fighter is written to the log
int g_audit = -1;     // TOA_PLAY_AUDIT=FRAMES[:FIRST]: after so many frames the fighter does every move of its file (from FIRST) by itself, one after another
int g_nextMove = 0;
bool g_ally = false; // TOA_PLAY_ALLY=1: the fighter is of the party's side, with the party leader's record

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

// Move numbers of the enemy's file (tools and tables: docs/fork/god-generals.md): attack none/side/down, arte none/side/up/down, L1 + the same.
struct Moves
{
    const char *name;
    std::array<int, 3> attack;
    std::array<int, 4> arte, more;
};
constexpr Moves kMoves[] = {
    {"Sync", {0, 1, 2}, {4, 6, 8, 5}, {21, 22, 24, 25}},
    {"Legretta", {0, 3, 7}, {2, 5, 4, 8}, {15, 17, 9, 19}},
    {"Largo", {0, 1, 2}, {3, 4, 5, 7}, {10, 11, 6, 12}},
    {"Arietta", {0, 1, 1}, {5, 6, 4, 2}, {5, 6, 9, 10}},
    {"Asch", {0, 1, 1}, {2, 3, 4, 5}, {6, 7, 8, 9}},
    {"Van", {0, 0, 0}, {1, 2, 3, 4}, {6, 12, 14, 15}},
};

int chooseMove(const uint8_t *rdram, uint32_t actor, uint32_t battle, uint32_t pad)
{
    const uint32_t pressed = read<uint32_t>(rdram, pad + kPadPressed), held = read<uint32_t>(rdram, pad + kPadHeld);
    const bool attack = (pressed & read<uint16_t>(rdram, battle + kMaskAttack)) != 0u, arte = (pressed & read<uint16_t>(rdram, battle + kMaskArte)) != 0u;
    if (!attack && !arte)
        return -1;
    char name[25]{};
    const uint32_t stats = read<uint32_t>(rdram, actor + kStats);
    for (int i = 0; i < 24; ++i)
        name[i] = read<char>(rdram, stats + i);
    const Moves *moves = nullptr;
    for (const Moves &m : kMoves)
        if (std::strncmp(name, m.name, std::strlen(m.name)) == 0)
            moves = &m;
    const float x = read<float>(rdram, pad + kPadLeftX), y = read<float>(rdram, pad + kPadLeftY);
    const bool side = std::fabs(x) > 0.5f || (held & 0xA000u) != 0u, up = y < -0.5f || (held & 0x1000u) != 0u, down = y > 0.5f || (held & 0x4000u) != 0u;
    int move = 0;
    if (moves)
        move = attack ? moves->attack[side ? 1 : down ? 2 : 0] : ((held & 0x0400u) != 0u ? moves->more : moves->arte)[side ? 1 : up ? 2 : down ? 3 : 0];
    const int count = static_cast<int>(read<uint32_t>(rdram, stats + kMoveCount));
    std::fprintf(stderr, "[general] %s: %s, move %d of %d\n", name, attack ? "attack" : "arte", move, count);
    return move < count ? move : -1;
}

// Every change of state, action or motion of the fighter, with its place.
void follow(const uint8_t *rdram, uint32_t actor, uint32_t frame)
{
    static uint32_t before = 0u;
    const uint32_t state = read<uint8_t>(rdram, actor + kState), action = read<uint8_t>(rdram, actor + kAction), motion = read<uint32_t>(rdram, actor + kMotion);
    const uint32_t now = (state << 24) | (action << 16) | (motion & 0xFFFFu);
    if (now == before)
        return;
    before = now;
    std::fprintf(stderr, "[general] %5u state %2u action %2u motion %02x at %.0f %.0f %.0f\n", frame, state, action, motion, read<float>(rdram, actor + kPosition),
                 read<float>(rdram, actor + kPosition + 4u), read<float>(rdram, actor + kPosition + 8u));
}

// The next move of the audit once the fighter stood a moment, or -1.
int auditMove(const uint8_t *rdram, uint32_t actor, uint32_t frame)
{
    static int stood = 0;
    const bool standing = read<uint8_t>(rdram, actor + kState) == 1u && read<uint8_t>(rdram, actor + kAction) == 0u;
    stood = standing ? stood + 1 : 0;
    const int count = static_cast<int>(read<uint32_t>(rdram, read<uint32_t>(rdram, actor + kStats) + kMoveCount));
    if (g_audit < 0 || frame < static_cast<uint32_t>(g_audit) || stood < 12 || g_nextMove >= count)
        return -1;
    stood = 0;
    std::fprintf(stderr, "[general] audit: move %d of %d\n", g_nextMove, count);
    return g_nextMove++;
}

void decide(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    const uint32_t actor = getRegU32(ctx, 4), battle = read<uint32_t>(rdram, kBattlePtr), pads = read<uint32_t>(rdram, kPadsPtr);
    if (ctx->pc != kDecide || battle == 0u || pads == 0u || g_enemy >= read<uint8_t>(rdram, battle + kEnemies))
        return g_decide(rdram, ctx, runtime);
    const uint32_t actors = battle + kActors, played = actors + (4u + read<uint8_t>(rdram, battle + kEnemyOrder + g_enemy)) * kActorSize;
    if (actor != played)
    {
        if (actor < actors + 4u * kActorSize && (read<uint8_t>(rdram, actor + kControl) & 7u) < 2u) // the party's leader goes to the AI
            write<uint8_t>(rdram, actor + kControl, (read<uint8_t>(rdram, actor + kControl) & 0xF8u) | 2u);
        if (g_quiet && actor >= actors + 4u * kActorSize)
        {
            static uint32_t before[32]{};
            const uint32_t i = (actor - actors) / kActorSize, left = read<uint32_t>(rdram, read<uint32_t>(rdram, actor + kVitals) + 4u);
            if (i < 32u && left < before[i])
                std::fprintf(stderr, "[general]       enemy %u: %u HP fewer, %u left\n", i, before[i] - left, left);
            if (i < 32u)
                before[i] = left;
        }
        if (!g_quiet || (actor >= actors + 4u * kActorSize && !g_ally))
            return g_decide(rdram, ctx, runtime);
        const uint32_t vitals = read<uint32_t>(rdram, actor + kVitals), hp = read<uint32_t>(rdram, vitals + 4u), most = read<uint32_t>(rdram, vitals + 0xCu);
        write<uint8_t>(rdram, actor + kRequest, 0u); // nobody decides for them
        if (actor < actors + 4u * kActorSize && hp != 0u && hp < most)
        {
            std::fprintf(stderr, "[general]       hit: party member %u loses %u HP (given back)\n", (actor - actors) / kActorSize, most - hp);
            write<uint32_t>(rdram, vitals + 4u, most);
        }
        ctx->pc = getRegU32(ctx, 31);
        return;
    }
    static uint32_t frame = 0u;
    ++frame;
    if (g_quiet)
        follow(rdram, actor, frame);
    if (g_ally)
    {
        write<uint8_t>(rdram, actor + kSide, read<uint8_t>(rdram, actor + kSide) & 0xFCu);
        write<uint32_t>(rdram, actor + kRecord, read<uint32_t>(rdram, actors + kRecord));
        if (read<uint32_t>(rdram, actor + kTarget) < actors + 4u * kActorSize || read<uint32_t>(rdram, actor + kTarget) == actor)
            write<uint32_t>(rdram, actor + kTarget, actors + (4u + (g_enemy == 0 ? 1u : 0u)) * kActorSize);
    }
    write<uint32_t>(rdram, battle + kCameraActor, actor);
    write<uint32_t>(rdram, battle + kLeader, actor);
    const ps2x::EeHold hold;
    const uint32_t back = getRegU32(ctx, 31);
    write<uint8_t>(rdram, actor + kControl, read<uint8_t>(rdram, actor + kControl) & 0x38u); // manual, pad 1
    const uint32_t masks = read<uint32_t>(rdram, battle + kMaskAttack);
    write<uint32_t>(rdram, battle + kMaskAttack, 0u); // the party's attacks and artes are not this fighter's
    g_decide(rdram, ctx, runtime);
    write<uint32_t>(rdram, battle + kMaskAttack, masks);
    const uint8_t action = read<uint8_t>(rdram, actor + kAction);
    if (ctx->pc != back || (action != 0u && action != 3u))
        return;
    int move = auditMove(rdram, actor, frame);
    if (move < 0)
        move = chooseMove(rdram, actor, battle, pads);
    if (move < 0)
        return;
    write<uint32_t>(rdram, actor + kArte, 0u); // a move without an arte would keep the one before
    write<uint32_t>(rdram, actor + kArteTimeline, 0u);
    SET_GPR_U32(ctx, 4, actor);
    SET_GPR_U32(ctx, 5, static_cast<uint32_t>(move));
    SET_GPR_U32(ctx, 31, back);
    ctx->pc = kSelectMove;
    g_ps2RecompiledFunctionTable_btl[(kSelectMove - g_ps2RecompiledFunctionTableBase_btl) >> 2](rdram, ctx, runtime);
    write<uint8_t>(rdram, actor + kRequest, 0x20u); // start it
}
uint32_t playedActor(const uint8_t *rdram)
{
    const uint32_t battle = read<uint32_t>(rdram, kBattlePtr);
    if (battle == 0u || g_enemy >= read<uint8_t>(rdram, battle + kEnemies))
        return 0u;
    return battle + kActors + (4u + read<uint8_t>(rdram, battle + kEnemyOrder + g_enemy)) * kActorSize;
}

void hasSkill(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    const uint32_t skill = getRegU32(ctx, 5);
    if (ctx->pc != kHasSkill || (skill != 1u && skill != 5u) || getRegU32(ctx, 4) != playedActor(rdram)) // backstep, free run
        return g_hasSkill(rdram, ctx, runtime);
    setReturnU32(ctx, 1u);
    ctx->pc = getRegU32(ctx, 31);
}

// The camera and whoever else asks for the player's fighter get this one.
void held(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    const uint32_t actor = playedActor(rdram);
    if (ctx->pc != kHeld || actor == 0u)
        return g_held(rdram, ctx, runtime);
    setReturnU32(ctx, actor);
    ctx->pc = getRegU32(ctx, 31);
}

void bind(uint32_t address, PS2Runtime::RecompiledFunction fn, PS2Runtime::RecompiledFunction &original)
{
    PS2Runtime::RecompiledFunction &slot = g_ps2RecompiledFunctionTable_btl[(address - g_ps2RecompiledFunctionTableBase_btl) >> 2];
    original = slot;
    slot = fn;
}
} // namespace

void install(PS2Runtime &)
{
    const char *enemy = std::getenv("TOA_PLAY_ENEMY");
    if (!enemy || !*enemy)
        return;
    g_enemy = std::atoi(enemy);
    const char *quiet = std::getenv("TOA_PLAY_QUIET"), *audit = std::getenv("TOA_PLAY_AUDIT");
    const char *ally = std::getenv("TOA_PLAY_ALLY");
    g_ally = ally && *ally == '1';
    g_quiet = quiet && *quiet == '1';
    g_audit = audit ? std::atoi(audit) : -1;
    if (const char *first = audit ? std::strchr(audit, ':') : nullptr)
        g_nextMove = std::atoi(first + 1);
    bind(kDecide, &decide, g_decide);
    bind(kHeld, &held, g_held);
    bind(kHasSkill, &hasSkill, g_hasSkill);
    std::fprintf(stderr, "[general] study: the player holds enemy %d of each battle\n", g_enemy);
}
#else
void install(PS2Runtime &) {}
#endif
} // namespace toa::battle_general
