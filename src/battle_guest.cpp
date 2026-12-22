#include "battle_guest.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "battle_files.h"
#include "battle_roster.h"
#include "ps2_runtime.h"
#include "ps2_runtime_macros.h"
#include "runtime/ee_hold.h"

extern const uint32_t g_ps2RecompiledFunctionTableBase_btl;
extern const uint32_t g_ps2RecompiledFunctionTableEnd_btl;
extern PS2Runtime::RecompiledFunction g_ps2RecompiledFunctionTable_btl[];

namespace toa::battle_guest
{
#if !(defined(TOA_REGION_JP) && TOA_REGION_JP)
namespace
{
// Battle overlay.
constexpr uint32_t kFrame = TOA_A(0x64FBB0u);      // the battle's frame dispatcher, on B+0x68
constexpr uint32_t kTeardown = TOA_A(0x69D6E0u);   // the battle's end
constexpr uint32_t kDecide = TOA_A(0x665A70u);     // (actor) what a fighter asks for this frame
constexpr uint32_t kSelectMove = TOA_A(0x68C730u); // (actor, move) takes a move of the enemy's own file
constexpr uint32_t kHasSkill = TOA_A(0x69E100u);   // (actor, skill) an AD skill of the character's record
constexpr uint32_t kHitTest = TOA_A(0x699030u);    // (blow, actor) whether a blow reaches someone, and what it does then
constexpr uint32_t kNeutral = TOA_A(0x658340u);    // (actor, 0, 1, 1; f12 blend) drops what is under way, back to standing
constexpr uint32_t kBattlePtr = TOA_A(0x5D86E0u), kPadsPtr = TOA_A(0x5D8078u);

constexpr uint32_t kActors = 0x99070u, kActorSize = 0x2D10u, kCount = 0x2290u, kOrder = 0x2292u, kEnemyOrder = kOrder + 8u, kFight = 6u;
constexpr uint32_t kMaskAttack = 0x22B0u, kMaskArte = 0x22B2u, kFormation = 0x5ECu, kMystic = 0x233Cu, kPaused = 0x2278u;
constexpr uint32_t kOurFormation = 0xD5400u; // in the part the roster adds to the battle's block
// An actor.
constexpr uint32_t kState = 4u, kRecord = 0x28u, kVitals = 0x2Cu, kStats = 0x30u, kTarget = 0x40u, kAction = 0x68u, kRequest = 0x6Au;
constexpr uint32_t kControl = 0x249u, kSide = 0x24Au, kId = 0x24Cu, kPosition = 0x2800u, kFacing = 0x2810u, kHome = 0x2824u, kArte = 0x2B44u, kArteTimeline = 0x2B50u, kMotion = 0x2BE8u, kCasting = 0x21Cu;
constexpr uint32_t kPlaceInRow = 0x2B90u, kMoveCount = 0x120u, kVitalsSize = 0x2Cu;
constexpr uint32_t kPadLeftX = 0x30u, kPadLeftY = 0x34u, kPadHeld = 0x38u, kPadPressed = 0x40u;

PS2Runtime::RecompiledFunction g_hitTest = nullptr, g_frame = nullptr, g_teardown = nullptr, g_decide = nullptr, g_hasSkill = nullptr;
uint8_t *g_rdram = nullptr;
Plan g_plan, g_always; // the next battle's; TOA_GUEST: every battle's
enum class Phase { None, Staged, Loading, Crossed } g_phase = Phase::None;
struct Ally
{
    uint32_t actor = 0u; // its index
    uint32_t place = 0u; // in the enemies' order as the battle was made
    uint32_t slot = 0u;  // in the party
};
std::array<Ally, 8> g_allies{};
uint32_t g_parked = 0u; // the actor index of the member whose place the guest took
bool g_log = false, g_findClock = false;
int g_audit = -1, g_nextMove = 0; // TOA_GUEST_AUDIT=FRAMES[:FIRST]
uint32_t g_masks = 0u; // the pad's attack and arte buttons, as the party's own code reads them; that code finds none while a guest fights
bool g_quick = false;  // TOA_GUEST_WIN=1 (tests): the enemies have 1 HP

template <typename T> T read(uint32_t a)
{
    T v{};
    if ((a & PS2_RAM_MASK) <= PS2_RAM_SIZE - sizeof(T))
        std::memcpy(&v, g_rdram + (a & PS2_RAM_MASK), sizeof(T));
    return v;
}
template <typename T> void write(uint32_t a, T v)
{
    if ((a & PS2_RAM_MASK) <= PS2_RAM_SIZE - sizeof(T))
        std::memcpy(g_rdram + (a & PS2_RAM_MASK), &v, sizeof(T));
}
uint32_t r32(uint32_t a) { return read<uint32_t>(a); }
uint8_t r8(uint32_t a) { return read<uint8_t>(a); }
uint32_t battle() { return r32(kBattlePtr); }
uint32_t actorAt(uint32_t B, uint32_t index) { return B + kActors + index * kActorSize; }
PS2Runtime::RecompiledFunction &btl(uint32_t address) { return g_ps2RecompiledFunctionTable_btl[(address - g_ps2RecompiledFunctionTableBase_btl) >> 2]; }

// The formation: the game's own kind of entry (64 bytes, "BTEG"), in our part of the battle's block.
void writeFormation(uint32_t B)
{
    const uint32_t e = B + kOurFormation;
    for (uint32_t i = 0; i < 64u; i += 4u)
        write<uint32_t>(e + i, 0u);
    write<uint32_t>(e, 0x47455442u);
    uint32_t kinds = 0u;
    uint16_t kind[8]{};
    for (uint32_t i = 0; i < g_plan.count; ++i)
    {
        const uint32_t k = static_cast<uint32_t>(std::find(kind, kind + kinds, g_plan.fighters[i]) - kind);
        if (k == kinds)
            kind[kinds++] = g_plan.fighters[i];
        write<uint8_t>(e + 8u + i, static_cast<uint8_t>(k));
    }
    write<uint8_t>(e + 4u, static_cast<uint8_t>(g_plan.count));
    write<uint8_t>(e + 5u, static_cast<uint8_t>(kinds));
    write<uint8_t>(e + 6u, g_plan.noEscape ? 0x80u : 0u);
    for (uint32_t i = 0; i < kinds; ++i)
        write<uint16_t>(e + 0x18u + 2u * i, kind[i]);
    write<uint32_t>(B + kFormation, e);
}

// Their blows and shots go where they face; the party's own code turns its fighters, an enemy's file expects its AI to have done it.
void face(uint32_t actor)
{
    const uint32_t at = r32(actor + kTarget);
    if (at < 0x100000u)
        return;
    const float x = read<float>(at + kPosition) - read<float>(actor + kPosition), z = read<float>(at + kPosition + 8u) - read<float>(actor + kPosition + 8u);
    if (x * x + z * z > 1.0f)
        write<float>(actor + kFacing, std::atan2(x, z) * 57.29578f);
}

// What an enemy's shots are made of: the game takes it from the enemy's own file for the side of the enemies only (0x690A28, 0x69CCB8), and for
// the party's side from the actor's own pointers, which a move of an enemy's file leaves at 0. Their shots flew, and were nothing.
constexpr uint32_t kShots = 0x29B4u, kBlows = 0x29B0u, kFiles = 0xC0000u, kFileSize = 0x1374u;
void ownShots(uint32_t B, uint32_t actor)
{
    const uint32_t file = B + kFiles + ((r8(actor + kSide) >> 2) & 7u) * kFileSize;
    if (r32(actor + kShots) == 0u)
        write<uint32_t>(actor + kShots, r32(file - 0x12F4u)), write<uint32_t>(actor + kBlows, r32(file - 0x12F8u));
}

// ---- Portraits. The HUD shows the picture of the actor's id, from a sheet with four 64x64 pictures for each of the party. The generals have none
// there; their files have a face of 32x32 for the announcement of their artes. It is enlarged from the player's disc into the sheet as
// the game unpacks it, over the pictures of the member whose place they take (and, for one ally, of one who is not in the battle).
constexpr uint32_t kUnpack = TOA_A(0x335100u), kGamePtr = TOA_A(0x5D7808u), kLineUp = 0x661u, kFaceSheet = 140896u, kFaceIcon = 248u * 4u;
constexpr uint8_t kAllysId = 3u; // Jade's: no code of the battle asks for him by his number (Anise's and Guy's are asked for)
struct FileAt
{
    uint16_t fighter;
    uint32_t offset, length; // in BTL_ENM.BIN
};
constexpr FileAt kFaceFiles[] = {{274u, 0x3865800u, 0x69000u}, {281u, 0x3AAB000u, 0x90800u}};
struct Face
{
    std::vector<uint8_t> pixels, palette; // as a sheet has them: 4096 and 1024 bytes
};
PS2Runtime::RecompiledFunction g_unpack = nullptr;
bool g_faces[2]{}; // the player's, the ally's: in the sheet of this battle

Face makeFace(uint16_t fighter)
{
    const auto *at = std::find_if(std::begin(kFaceFiles), std::end(kFaceFiles), [&](const FileAt &f) { return f.fighter == fighter; });
    std::vector<uint8_t> packed, d;
    if (at == std::end(kFaceFiles) || !battle_files::read("BTL_ENM.BIN", packed, at->offset, at->length) || !battle_files::unpack(packed, d) || d.size() < kFaceIcon + 4u)
        return {};
    auto word = [&](size_t a) {
        uint32_t v = 0u;
        if (a + 4u <= d.size())
            std::memcpy(&v, &d[a], 4u);
        return v;
    };
    const size_t tim = word(kFaceIcon), picture = tim + 16u, image = picture + 48u, palette = image + 512u;
    if (word(tim) != 0x324D4954u || word(picture + 4u) != 64u || word(picture + 8u) != 512u || palette + 64u > d.size())
        return {};
    auto dot = [&](int x, int y, float w, float (&sum)[4]) {
        if (x < 0 || y < 0 || x > 31 || y > 31)
            return;
        const uint8_t two = d[image + static_cast<size_t>(y) * 16u + static_cast<size_t>(x) / 2u], *q = &d[palette + 4u * ((x & 1) != 0 ? two >> 4 : two & 15u)];
        const float a = q[3] / 128.0f * w;
        sum[0] += q[0] * a, sum[1] += q[1] * a, sum[2] += q[2] * a, sum[3] += a;
    };
    Face f;
    f.pixels.assign(4096u, 0u), f.palette.assign(1024u, 0u);
    std::vector<uint32_t> colours{0u}; // the first is nothing
    for (int y = 4; y < 60; ++y)
        for (int x = 0; x < 64; ++x)
        {
            if (static_cast<float>(x) > 63.5f - static_cast<float>(y - 4) * (7.5f / 56.0f)) // the box leans, and its right side cuts the picture
                continue;
            const float u = (static_cast<float>(x) + 0.5f) / 2.0f - 0.5f, v = (static_cast<float>(y) - 3.5f) / 2.0f + 1.0f;
            const int x0 = static_cast<int>(std::floor(u)), y0 = static_cast<int>(std::floor(v));
            const float fx = u - static_cast<float>(x0), fy = v - static_cast<float>(y0);
            float sum[4]{};
            dot(x0, y0, (1 - fx) * (1 - fy), sum), dot(x0 + 1, y0, fx * (1 - fy), sum), dot(x0, y0 + 1, (1 - fx) * fy, sum), dot(x0 + 1, y0 + 1, fx * fy, sum);
            if (sum[3] < 0.5f)
                continue;
            auto level = [&](int k) { return static_cast<uint32_t>(std::clamp(sum[k] / sum[3], 0.0f, 255.0f)); };
            uint32_t best = 0u;
            for (const uint32_t mask : {0xF8F8F8u, 0xF0F0F0u}) // a colour of the 255 there is room for
            {
                const uint32_t colour = ((level(0) | level(1) << 8 | level(2) << 16) & mask) | 0x80000000u;
                best = static_cast<uint32_t>(std::find(colours.begin(), colours.end(), colour) - colours.begin());
                if (best < colours.size())
                    break;
                if (colours.size() < (mask == 0xF8F8F8u ? 200u : 256u))
                {
                    colours.push_back(colour);
                    break;
                }
                best = 1u;
            }
            f.pixels[static_cast<size_t>(y) * 64u + static_cast<size_t>(x)] = static_cast<uint8_t>(best);
        }
    for (uint32_t i = 0; i < colours.size(); ++i)
        std::memcpy(&f.palette[4u * ((i & ~0x18u) | ((i & 8u) << 1) | ((i & 0x10u) >> 1))], &colours[i], 4u); // the GS's palette order
    return f;
}

void putFaces(uint32_t sheet)
{
    const uint32_t G = r32(kGamePtr);
    g_faces[0] = g_faces[1] = false;
    if (r8(G + kLineUp + 1u) != 0u) // others of the party are in the battle: their pictures stay
        return;
    for (uint32_t i = 0; i < 2u && i < g_plan.allies; ++i)
    {
        const uint32_t own = i == 0u ? r8(G + kLineUp) : kAllysId, id = own == 7u ? 1u : own; // Asch has Luke's place in it
        const Face f = makeFace(g_plan.fighters[i]);
        if (f.pixels.empty() || id == 0u || id > 6u)
            continue;
        uint32_t picture = sheet + r32(sheet + 4u * id) + 16u;
        for (uint32_t k = 0; k < 4u && r32(picture + 4u) == 0x400u && r32(picture + 8u) == 0x1000u; ++k)
        {
            const uint32_t image = picture + (r32(picture + 12u) & 0xFFFFu);
            for (uint32_t b = 0; b < 4096u; ++b)
                write<uint8_t>(image + b, f.pixels[b]);
            for (uint32_t b = 0; b < 1024u; ++b)
                write<uint8_t>(image + 4096u + b, f.palette[b]);
            picture += r32(picture);
            g_faces[i] = true;
        }
    }
}

void unpacked(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime) // (to, packed)
{
    g_rdram = rdram;
    const uint32_t to = getRegU32(ctx, 4), from = getRegU32(ctx, 5), back = getRegU32(ctx, 31);
    if (ctx->pc != kUnpack || (g_phase != Phase::Staged && g_phase != Phase::Loading) || read<uint32_t>(from + 5u) != kFaceSheet)
        return g_unpack(rdram, ctx, runtime);
    {
        const ps2x::EeHold hold(60000000u); // all of it at once: 140 KB
        g_unpack(rdram, ctx, runtime);
    }
    if (ctx->pc == back && r32(to) == 7u)
        putFaces(to);
}

// The allies leave the enemies' order for the party's. An index in the orders is an actor's, less four for the enemies'.
void cross(uint32_t B)
{
    const uint32_t enemies = r8(B + kCount + 1u);
    const uint32_t allies = std::min(g_plan.allies, enemies);
    g_parked = r8(B + kOrder);
    const uint32_t lender = actorAt(B, g_parked);
    for (uint32_t i = 0; i < allies; ++i)
    {
        Ally &a = g_allies[i];
        a.place = i;
        a.actor = 4u + r8(B + kEnemyOrder + i);
        a.slot = i == 0u ? 0u : r8(B + kCount) + 0u;
        const uint32_t actor = actorAt(B, a.actor);
        write<uint8_t>(actor + kSide, r8(actor + kSide) & 0xFCu);
        write<uint32_t>(actor + kRecord, r32(lender + kRecord));
        write<uint8_t>(actor + kId, i == 1u && g_faces[1] ? kAllysId : r8(lender + kId));
        write<uint32_t>(actor + kPlaceInRow, r32(lender + kPlaceInRow) + i);
        write<uint32_t>(actor + kTarget, actorAt(B, 4u + r8(B + kEnemyOrder + allies)));
        const float back = i == 0u ? 0.0f : 140.0f * static_cast<float>(i);
        for (const uint32_t at : {kPosition, kHome})
            for (uint32_t k = 0; k < 3u; ++k)
                write<float>(actor + at + 4u * k, read<float>(lender + at + 4u * k) + (k == 2u ? back : 0.0f));
        face(actor);
        write<uint8_t>(B + kOrder + a.slot, static_cast<uint8_t>(a.actor));
        if (i == 0u)
        {
            // The strength the record of the member they stand in for gives: level, HP, TP, attacks, defences.
            std::memcpy(g_rdram + (r32(actor + kVitals) & PS2_RAM_MASK), g_rdram + (r32(lender + kVitals) & PS2_RAM_MASK), kVitalsSize);
            write<uint8_t>(actor + kControl, r8(actor + kControl) & 0x38u); // manual, pad 1
            battle_roster::parkFighter(g_rdram, g_parked);
            battle_roster::followFighter(g_rdram, 0u, lender, actor);
        }
        else
            write<uint8_t>(B + kCount, static_cast<uint8_t>(a.slot + 1u));
    }
    for (uint32_t i = 0; i + allies < 8u; ++i)
        write<uint8_t>(B + kEnemyOrder + i, r8(B + kEnemyOrder + i + allies));
    for (uint32_t i = 0; i < allies; ++i)
        write<uint8_t>(B + kEnemyOrder + 8u - allies + i, static_cast<uint8_t>(g_allies[i].actor - 4u));
    write<uint8_t>(B + kCount + 1u, static_cast<uint8_t>(enemies - allies));
    // Their attack and arte buttons are no one's: the party's code also takes them up in the middle of a blow, to chain the lender's artes.
    g_masks = r32(B + kMaskAttack);
    write<uint32_t>(B + kMaskAttack, 0u);
    if (g_quick)
        for (uint32_t i = 0; i < enemies - allies; ++i)
            write<uint32_t>(r32(actorAt(B, 4u + r8(B + kEnemyOrder + i)) + kVitals) + 4u, 1u);
    // The enemies aim at whoever is there now.
    for (uint32_t i = 0; i < enemies - allies; ++i)
        write<uint32_t>(actorAt(B, 4u + r8(B + kEnemyOrder + i)) + kTarget, actorAt(B, g_allies[0].actor));
    std::fprintf(stderr, "[guest] actor %u takes the place of actor %u (id %u); %u with the party, %u against\n", g_allies[0].actor, g_parked, r8(lender + kId),
                 r8(B + kCount), r8(B + kCount + 1u));
}

// The battle goes away: everyone where the game put them, for it frees them by those lists.
void crossBack(uint32_t B)
{
    const uint32_t allies = std::min(g_plan.allies, 8u), against = r8(B + kCount + 1u);
    write<uint32_t>(B + kMaskAttack, g_masks);
    write<uint8_t>(B + kOrder, static_cast<uint8_t>(g_parked));
    write<uint8_t>(B + kCount, static_cast<uint8_t>(r8(B + kCount) - (allies - 1u)));
    for (uint32_t i = 8u; i-- > allies;)
        write<uint8_t>(B + kEnemyOrder + i, r8(B + kEnemyOrder + i - allies));
    for (uint32_t i = 0; i < allies; ++i)
    {
        const uint32_t actor = actorAt(B, g_allies[i].actor);
        write<uint8_t>(B + kEnemyOrder + i, static_cast<uint8_t>(g_allies[i].actor - 4u));
        write<uint8_t>(actor + kSide, r8(actor + kSide) | 1u);
        write<uint32_t>(actor + kRecord, 0u);
    }
    write<uint8_t>(B + kCount + 1u, static_cast<uint8_t>(against + allies));
    battle_roster::followFighter(g_rdram, 0u, actorAt(B, g_allies[0].actor), actorAt(B, g_parked));
    battle_roster::unparkFighter(g_rdram, g_parked);
}

// ---- What the pad asks for. Move numbers of the fighter's file: attack none/side/up/down, arte none/side/up/down, L1 + the same.
struct Moves
{
    const char *name;
    std::array<int, 4> attack, arte, more;
    std::array<uint32_t, 4> cost; // TP of the artes the file has none for (it takes the spells' own); each blow that lands gives 2 back
};
constexpr Moves kMoves[] = {
    {"Legretta", {0, 3, 2, 7}, {4, 5, 8, 6}, {15, 17, 9, 13}, {16u, 16u, 0u, 16u}},
};

constexpr uint32_t kRemembered = 24u;
struct Pressed
{
    int move = -1;
    uint32_t cost = 0u;
    uint32_t left = 0u; // frames it is still remembered
    bool arte = false;
} g_wanted;
bool g_landed = false, g_blows = false; // the attack under way has hit; it is an attack, which an arte may cut short then

const Moves *movesOf(uint32_t actor)
{
    char name[25]{};
    for (uint32_t i = 0; i < 24u; ++i)
        name[i] = read<char>(r32(actor + kStats) + i);
    for (const Moves &m : kMoves)
        if (std::strncmp(name, m.name, std::strlen(m.name)) == 0)
            return &m;
    return nullptr;
}

Pressed askedFor(uint32_t actor)
{
    const uint32_t pad = r32(kPadsPtr), pressed = r32(pad + kPadPressed), held = r32(pad + kPadHeld);
    const bool attack = (pressed & g_masks & 0xFFFFu) != 0u, arte = (pressed & (g_masks >> 16)) != 0u;
    const Moves *moves = movesOf(actor);
    if ((!attack && !arte) || !moves)
        return {};
    const float x = read<float>(pad + kPadLeftX), y = read<float>(pad + kPadLeftY);
    const uint32_t way = std::fabs(x) > 0.5f || (held & 0xA000u) != 0u ? 1u : y < -0.5f || (held & 0x1000u) != 0u ? 2u : y > 0.5f || (held & 0x4000u) != 0u ? 3u : 0u;
    if (attack)
        return {moves->attack[way], 0u, kRemembered, false};
    const bool more = (held & 0x0400u) != 0u;
    return {(more ? moves->more : moves->arte)[way], more ? 0u : moves->cost[way], kRemembered, true};
}

// Every change of state, action or motion, with the frame (TOA_GUEST_LOG=1).
uint32_t g_clock = 0u;
void follow(uint32_t actor)
{
    static uint32_t before = 0u;
    const uint32_t state = r8(actor + kState), action = r8(actor + kAction), motion = r32(actor + kMotion);
    const uint32_t now = (state << 24) | (action << 16) | (motion & 0xFFFFu);
    if (!g_log || now == before)
        return;
    before = now;
    std::fprintf(stderr, "[guest] %5u state %2u action %2u motion %02x at %.0f %.0f %.0f HP %u TP %u\n", g_clock, state, action, motion, read<float>(actor + kPosition),
                 read<float>(actor + kPosition + 4u), read<float>(actor + kPosition + 8u), r32(r32(actor + kVitals) + 4u), r32(r32(actor + kVitals) + 8u));
}
// TOA_GUEST_LOG=2: the words of the fighter that count up or down evenly while an arte is cast (to find its clock).
void findClock(uint32_t actor)
{
    static std::vector<float> f0;
    static std::vector<int32_t> i0, even;
    const uint32_t n = kActorSize / 4u;
    if (r8(actor + kAction) != 9u)
        return void(f0.clear());
    const bool first = f0.empty();
    if (first)
        f0.assign(n, 0.0f), i0.assign(n, 0), even.assign(n, 0);
    for (uint32_t k = 0; k < n; ++k)
    {
        const float f = read<float>(actor + 4u * k);
        const int32_t i = read<int32_t>(actor + 4u * k);
        if (!first && ((std::fabs(f - f0[k]) > 0.01f && std::fabs(f - f0[k]) < 20.0f) || std::abs(i - i0[k]) == 1))
            ++even[k];
        f0[k] = f, i0[k] = i;
        if (even[k] == 100)
            std::fprintf(stderr, "[guest] clock? +%x %g %d\n", 4u * k, f, i), ++even[k];
    }
}
void followLife(uint32_t B)
{
    static uint32_t before[16]{};
    for (uint32_t side = 0; side < 2u; ++side)
        for (uint32_t i = 0; i < r8(B + kCount + side) && i < 8u; ++i)
        {
            const uint32_t actor = actorAt(B, r8(B + kOrder + 8u * side + i) + 4u * side), hp = r32(r32(actor + kVitals) + 4u);
            uint32_t &last = before[8u * side + i];
            if (side == 1u && hp < last && last - hp > 0u && r8(fighter() + kAction) != 0u)
            {
                const uint32_t v = r32(fighter() + kVitals);
                g_landed = true;
                write<uint32_t>(v + 8u, std::min(r32(v + 0x10u), r32(v + 8u) + 2u));
            }
            if (g_log && hp < last)
                std::fprintf(stderr, "[guest] %5u     %s %u: %u HP fewer, %u left\n", g_clock, side ? "enemy" : "party", i, last - hp, hp);
            last = hp;
        }
}

int auditMove(uint32_t actor)
{
    static int stood = 0;
    stood = r8(actor + kState) == 1u && r8(actor + kAction) == 0u ? stood + 1 : 0;
    const int count = static_cast<int>(r32(r32(actor + kStats) + kMoveCount));
    if (g_audit < 0 || g_clock < static_cast<uint32_t>(g_audit) || stood < 12 || g_nextMove >= count)
        return -1;
    stood = 0;
    std::fprintf(stderr, "[guest] audit: move %d of %d\n", g_nextMove, count);
    return g_nextMove++;
}

// ---- Hooks.
void decide(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    g_rdram = rdram;
    const uint32_t actor = getRegU32(ctx, 4);
    if (ctx->pc != kDecide || g_phase != Phase::Crossed || actor != fighter())
        return g_decide(rdram, ctx, runtime);
    const ps2x::EeHold hold;
    const uint32_t back = getRegU32(ctx, 31);
    g_decide(rdram, ctx, runtime);
    const uint8_t action = r8(actor + kAction);
    if (ctx->pc != back)
        return;
    // An enemy's move is made with a long rest after it (state 8, then action 11), for the party to strike back: hers can be cut short there too.
    const bool resting = (action == 8u && r8(actor + kState) == 8u) || (action == 11u && r8(actor + kState) == 1u);
    if (g_wanted.left != 0u && (resting || (action == 8u && g_blows && g_landed && g_wanted.arte)))
    {
        SET_GPR_U32(ctx, 4, actor);
        SET_GPR_U32(ctx, 5, 0u);
        SET_GPR_U32(ctx, 6, 1u);
        SET_GPR_U32(ctx, 7, 1u);
        ctx->f[12] = 8.0f;
        SET_GPR_U32(ctx, 31, back);
        ctx->pc = kNeutral;
        btl(kNeutral)(rdram, ctx, runtime);
        if (ctx->pc != back)
            return;
        write<uint8_t>(actor + kState, 1u); // standing: left in the blow's state (7) with nothing under way, no move started again until someone hit her
    }
    else if (action != 0u && action != 3u)
        return;
    int move = auditMove(actor);
    bool arte = true;
    const uint32_t tp = r32(actor + kVitals) + 8u;
    if (move < 0 && g_wanted.left != 0u && r32(tp) >= g_wanted.cost)
        move = g_wanted.move, arte = g_wanted.arte, write<uint32_t>(tp, r32(tp) - g_wanted.cost);
    g_wanted.left = 0u;
    if (move < 0 || move >= static_cast<int>(r32(r32(actor + kStats) + kMoveCount)))
        return;
    if (g_log)
        std::fprintf(stderr, "[guest] %5u move %d\n", g_clock, move);
    g_blows = !arte, g_landed = false;
    face(actor);
    write<uint32_t>(actor + kArte, 0u); // a move without an arte would keep the one before
    write<uint32_t>(actor + kArteTimeline, 0u);
    SET_GPR_U32(ctx, 4, actor);
    SET_GPR_U32(ctx, 5, static_cast<uint32_t>(move));
    SET_GPR_U32(ctx, 31, back);
    ctx->pc = kSelectMove;
    btl(kSelectMove)(rdram, ctx, runtime);
    write<uint8_t>(actor + kRequest, 0x20u); // start it
}

void hasSkill(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    g_rdram = rdram;
    const uint32_t actor = getRegU32(ctx, 4), skill = getRegU32(ctx, 5);
    if (ctx->pc != kHasSkill || g_phase != Phase::Crossed || actor != fighter())
        return g_hasSkill(rdram, ctx, runtime);
    setReturnU32(ctx, skill == 1u || skill == 5u || skill == 6u ? 1u : 0u); // back step, free run, overlimit; the record's others are its owner's
    ctx->pc = getRegU32(ctx, 31);
}

// TOA_GUEST_LOG=1: each test of a blow of the fighter's against someone (a blow: attacker, shot, shape, x, y, z).
void hitTest(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    const uint32_t blow = getRegU32(ctx, 4), target = getRegU32(ctx, 5), entry = ctx->pc;
    g_hitTest(rdram, ctx, runtime);
    if (entry != kHitTest || g_phase != Phase::Crossed)
        return;
    const uint32_t shot = r32(blow + 4u), shape = r32(blow + 8u), place = (r8(target + kControl) >> 3) & 7u;
    static uint32_t told = 0u;
    if (++told < 400u)
        std::fprintf(stderr, "[guest] %5u blow of %s (shot %x) at %.0f %.0f %.0f, target %.0f %.0f %.0f place %u: kind %u reach %.0f height %.0f, before %d, answer %x, pc %s\n", g_clock, r32(blow) == fighter() ? "hers" : "another", shot,
                     read<float>(blow + 12u), read<float>(blow + 16u), read<float>(blow + 20u), read<float>(target + kPosition), read<float>(target + kPosition + 4u),
                     read<float>(target + kPosition + 8u), place, r8(shape + 0x11u), read<float>(shape + 8u), read<float>(shape + 4u),
                     read<int16_t>((shot ? shot + 0xC0u : r32(blow) + 0x78u) + 2u * place), getRegU32(ctx, 2), ctx->pc == getRegU32(ctx, 31) ? "back" : "inside");
}

void frame(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    g_rdram = rdram;
    if (const uint32_t B = ctx->pc == kFrame ? battle() : 0u; B != 0u)
    {
        const uint32_t state = r8(B + 0x68u);
        if (g_phase == Phase::None && g_always.count != 0u && state == 1u)
            stage(g_always);
        if (g_phase == Phase::Staged && state == 1u)
            writeFormation(B), g_phase = Phase::Loading;
        else if (g_phase == Phase::Loading && (state == 5u || state == kFight))
            cross(B), g_phase = Phase::Crossed, g_clock = 0u, g_wanted = {};
        if (g_phase == Phase::Crossed && state == kFight)
        {
            ++g_clock;
            for (uint32_t i = 0; i < g_plan.allies && i < 8u; ++i)
                ownShots(B, actorAt(B, g_allies[i].actor));
            // The enemies' casting is slow, for someone to run in and stop it (5 to 9 s): hers three times as fast, about the party's.
            if (const uint32_t left = r32(fighter() + kCasting); r8(fighter() + kAction) == 9u && r32(B + kPaused) == 0u && left > 3u && left < 3000u)
                write<uint32_t>(fighter() + kCasting, left - 2u);
            follow(fighter());
            // The player's own has fallen: an ally of so many HP would go on for minutes with nothing to be done. The next blow is their last too.
            static uint32_t fallen = 0u;
            fallen = r32(r32(fighter() + kVitals) + 4u) == 0u ? fallen + 1u : 0u;
            if (fallen > 180u)
                for (uint32_t i = 1u; i < g_plan.allies; ++i)
                    if (const uint32_t life = r32(actorAt(B, g_allies[i].actor) + kVitals) + 4u; r32(life) > 1u)
                        write<uint32_t>(life, 1u);
            followLife(B);
            if (g_findClock)
                findClock(fighter());
            if (r32(B + kPaused) == 0u)
            {
                if (const Pressed now = askedFor(fighter()); now.move >= 0)
                    g_wanted = now;
                else if (g_wanted.left != 0u)
                    --g_wanted.left;
            }
        }
        if (static uint32_t last = 0u; g_log && state != last)
            std::fprintf(stderr, "[guest] battle state %u\n", last = state);
    }
    g_frame(rdram, ctx, runtime);
}

void teardown(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    g_rdram = rdram;
    if (ctx->pc == kTeardown && g_phase != Phase::None && g_phase != Phase::Staged)
    {
        if (const uint32_t B = battle(); B != 0u && g_phase == Phase::Crossed)
            crossBack(B);
        g_phase = Phase::None;
    }
    g_teardown(rdram, ctx, runtime);
}

bool bind(uint32_t address, PS2Runtime::RecompiledFunction fn, PS2Runtime::RecompiledFunction &original)
{
    if (address < g_ps2RecompiledFunctionTableBase_btl || address >= g_ps2RecompiledFunctionTableEnd_btl || !btl(address))
        return false;
    original = btl(address);
    btl(address) = fn;
    return true;
}
} // namespace

void stage(const Plan &plan)
{
    if (!battle_roster::ready() || !g_frame || plan.count <= plan.allies || plan.count > 8u)
    {
        std::fprintf(stderr, "[guest] this battle has no guest%s\n", battle_roster::ready() ? "" : ": the roster is off");
        return;
    }
    g_plan = plan;
    g_phase = Phase::Staged;
}
void clear()
{
    if (g_phase == Phase::Staged)
        g_phase = Phase::None;
}
uint32_t fighter() { return g_phase == Phase::Crossed && g_rdram ? actorAt(battle(), g_allies[0].actor) : 0u; }
uint32_t ally(uint32_t index) { return g_phase == Phase::Crossed && index + 1u < g_plan.allies ? actorAt(battle(), g_allies[index + 1u].actor) : 0u; }
uint32_t enemy(uint32_t index)
{
    const uint32_t B = g_phase == Phase::Crossed ? battle() : 0u;
    return B != 0u && index < r8(B + kCount + 1u) ? actorAt(B, 4u + r8(B + kEnemyOrder + index)) : 0u;
}

void install(PS2Runtime &runtime)
{
    g_unpack = runtime.lookupFunction(kUnpack);
    if (!g_unpack || !runtime.replaceFunction(kUnpack, &unpacked))
        std::fprintf(stderr, "[guest] no portraits\n");
    const char *log = std::getenv("TOA_GUEST_LOG"), *audit = std::getenv("TOA_GUEST_AUDIT");
    g_log = log && (*log == '1' || *log == '2'), g_findClock = log && *log == '2';
    const char *win = std::getenv("TOA_GUEST_WIN");
    g_quick = win && *win == '1';
    g_audit = audit ? std::atoi(audit) : -1;
    if (const char *first = audit ? std::strchr(audit, ':') : nullptr)
        g_nextMove = std::atoi(first + 1);
    // TOA_GUEST=ALLIES:ID,ID,... (tests): every battle is this one.
    if (const char *t = std::getenv("TOA_GUEST"); t && *t)
    {
        g_always.allies = static_cast<uint32_t>(std::max(1, std::atoi(t)));
        for (const char *p = std::strchr(t, ':'); p && g_always.count < 8u; p = std::strchr(p + 1, ','))
            g_always.fighters[g_always.count++] = static_cast<uint16_t>(std::atoi(p + 1));
    }
    if (!bind(kFrame, &frame, g_frame) || !bind(kTeardown, &teardown, g_teardown) || !bind(kDecide, &decide, g_decide) || !bind(kHasSkill, &hasSkill, g_hasSkill))
        g_frame = nullptr, std::fprintf(stderr, "[guest] functions missing: off\n");
    if (g_log)
        bind(kHitTest, &hitTest, g_hitTest);
}
#else
void stage(const Plan &) {}
void clear() {}
uint32_t fighter() { return 0u; }
uint32_t enemy(uint32_t) { return 0u; }
uint32_t ally(uint32_t) { return 0u; }
void install(PS2Runtime &) {}
#endif
} // namespace toa::battle_guest
