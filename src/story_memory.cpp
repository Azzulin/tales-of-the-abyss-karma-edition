#include "story_memory.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <utility>

#include "battle_roster.h"
#include "ps2_runtime.h"
#include "ps2_runtime_macros.h"
#include "ram_guard.h"
#include "runtime/ee_hold.h"
#include "script_scene.h"

namespace toa::story_memory
{
namespace
{
std::atomic<bool> g_active{false};
}
bool active() { return g_active.load(std::memory_order_relaxed); }

#if !(defined(TOA_REGION_JP) && TOA_REGION_JP)
namespace
{
using script_scene::kStep;

constexpr uint32_t kFrame = TOA_A(0x32E140u); // once a game frame (guide.cpp)
constexpr uint32_t kSaveBuild = TOA_A(0x2E2850u); // (slot, menu): the save's data from the game's own (an allocation, then copies)
constexpr uint32_t kGamePtr = TOA_A(0x5D7808u), kVariablesPtr = TOA_A(0x5F4FC0u), kMapNow = TOA_A(0x5D7AE0u);
constexpr uint32_t kBattlePtr = TOA_A(0x5D86E0u), kRequestPtr = TOA_A(0x5D780Cu);
// What the save holds of the game (the builder reads no further) and of the scripts' variables; the map and the next map are left
// as they are when the game is put back, so that it changes to Sheridan by itself.
constexpr uint32_t kGameSize = 0x2A60u, kVariablesSize = 0x8000u, kWhereFrom = 0x3ACu, kWhereTo = 0x3E0u;
constexpr uint32_t kRecords = 0x690u, kRecordSize = 0x350u, kFlags = 0x58u;
constexpr uint32_t kActors = 0x99070u, kActorSize = 0x2D10u, kCount = 0x2290u, kOrder = 0x2292u, kFightState = 6u;

PS2Runtime::RecompiledFunction g_frame = nullptr, g_saveBuild = nullptr, g_spotWrite = nullptr;
uint8_t *g_rdram = nullptr;
std::vector<uint8_t> g_game, g_variables; // as it was when the memory began
std::vector<Story> g_stories;
const Story *g_story = nullptr; // the one being lived, or in its present
const Battle *g_battle = nullptr; // the one the port started, for the scaling
bool g_scaled = false;
bool g_log = false;
char g_quick = 0; // TOA_ASCH_FIGHT (tests): "win", the enemies have 1 HP; "lose", until a battle is lost Asch has, then as "win"
bool g_strengthen = true; // TOA_ASCH_STRENGTH=0: Asch as the game's record has him (tests)

uint8_t *at(uint32_t a) { return g_rdram + (a & PS2_RAM_MASK); }
uint32_t r32(uint32_t a)
{
    uint32_t v;
    std::memcpy(&v, at(a), 4u);
    return v;
}
void w32(uint32_t a, uint32_t v) { std::memcpy(at(a), &v, 4u); }
bool pointer(uint32_t a) { return a >= 0x100000u && a < PS2_RAM_SIZE - 0x1000u; }
uint32_t variables() { return r32(kVariablesPtr); }
uint32_t variable(uint32_t n) { return r32(variables() + 8u * n + 4u); }
void setVariable(uint32_t n, uint32_t v) { w32(variables() + 8u * n + 4u, v); }

// Where the leader stands and how the camera looks: a save's builder writes them into the game data first (0x2C85C0), from the running
// scene. Done here as the memory begins, for a save made during it.
constexpr uint32_t kSceneAt = TOA_A(0x5D7AE4u), kSpotWrite = TOA_A(0x2C85C0u), kCameraMore = TOA_A(0x5E60DCu);
constexpr uint32_t kCamera = 0x4D848u, kCameraSize = 0x484u; // in the game data
std::vector<uint8_t> g_camera;
bool g_building = false;
void keepSpot(uint32_t G)
{
    g_camera.assign(at(G + kCamera), at(G + kCamera) + kCameraSize);
    const uint32_t scene = r32(kSceneAt), leader = pointer(scene) ? r32(scene + 0x104u) : 0u;
    if (!pointer(leader))
        return;
    std::memcpy(&g_game[0x3CCu], at(leader + 0x18u), 12u);
    std::memcpy(&g_game[0x3D8u], at(leader + 0x58u), 4u);
    if (const uint32_t c = r32(scene + 0xC4u); pointer(c))
        std::memcpy(&g_camera[0], at(c), 0x300u);
    std::memcpy(&g_camera[0x320u], at(scene + 0xDCu), 0x10u);
    std::memcpy(&g_camera[0x330u], at(scene + 0x20u), 0x10u);
    std::memcpy(&g_camera[0x400u], at(kCameraMore), 0x84u);
}

// Who walks: the models of the party on the maps come from a table of file names, one for each costume (0x539990), and are loaded again
// when the byte at gp-0x57AC is set (after a battle, or here) and a map is entered (0x2C7E00). A story's character takes the
// place of Asch's file name; the letters are guest memory, so that a save state holds them too.
constexpr uint32_t kWalkerFile = TOA_A(0x57B890u), kLoadWalkers = TOA_A(0x5D7D44u);
void walkAs(const char *file)
{
    char now[16]{}, name[16]{};
    std::memcpy(now, at(kWalkerFile), 16u);
    std::snprintf(name, sizeof(name), "%s", file && *file ? file : "npc/ash00.npc");
    if (std::memcmp(now, name, 16u) == 0 || std::memcmp(now, "npc/", 4u) != 0)
        return;
    std::memcpy(at(kWalkerFile), name, 16u);
    at(kLoadWalkers)[0] = 1u;
}

const Story &storyOf(uint32_t number)
{
    for (const Story &s : g_stories)
        if (s.number == number)
            return s;
    return g_stories.front();
}

void keep(uint32_t G)
{
    g_game.assign(at(G), at(G) + kGameSize);
    keepSpot(G);
    g_variables.assign(at(variables()), at(variables()) + kVariablesSize);
    for (const uint32_t n : {kState, kStage, kFight, kLight, kAnswer, kAfter, kWhich, kThought}) // a save made meanwhile holds the game before it, with none of these
        std::memset(g_variables.data() + 8u * n + 4u, 0, 4u);
    g_story = &storyOf(variable(kWhich));
    g_active.store(true, std::memory_order_relaxed);
    std::fprintf(stderr, "[memory] %s: the memory begins: the game is kept (step %u, map %d)\n", g_story->name.c_str(), r32(variables() + 8u * kStep + 4u),
                 static_cast<int32_t>(r32(kMapNow)));
}

void putBack(uint32_t G, bool lived)
{
    const uint32_t thought = variable(kThought);
    std::memcpy(at(G), g_game.data(), kWhereFrom);
    std::memcpy(at(G + kWhereTo), g_game.data() + kWhereTo, kGameSize - kWhereTo);
    std::memcpy(at(variables()), g_variables.data(), kVariablesSize);
    if (lived)
    {
        const uint32_t seen = g_story->seen;
        at(G + kFlags + seen / 8u)[0] |= static_cast<uint8_t>(1u << (seen % 8u));
        setVariable(kState, 7u), setVariable(kLight, 1u), setVariable(kWhich, g_story->number), setVariable(kThought, thought);
    }
    walkAs(nullptr);
    g_game.clear(), g_variables.clear();
    g_active.store(false, std::memory_order_relaxed);
    std::fprintf(stderr, "[memory] the memory %s: the game is put back (step %u)\n", lived ? "ends" : "is let go of", r32(variables() + 8u * kStep + 4u));
}

// Asch with Luke's level and strength (what Luke wears counts), whole: as the resonance's Asch (battle_roster.cpp).
// Asch alone in the line-up. The game's command adds him after the others, and taking them out leaves him in a reserve's place with
// no one in the four active ones: a battle then opens with nobody and never ends loading.
// The field's leader is G+0x660 (and +0x65F): after a battle the field puts that one back on the map, whoever leads the line-up, and
// the game's 412 does not change it (Luke walked on after the first battle in the tower).
constexpr uint32_t kLineUp = 0x661u, kPlaces = 8u, kLeader = 0x65Fu;
void alone(uint32_t G)
{
    for (uint32_t i = 0; i < kPlaces; ++i)
        at(G + kLineUp + i)[0] = i == 0u ? 7u : 0u;
    at(G + kLeader)[0] = at(G + kLeader + 1u)[0] = 7u;
}

// HP and TP full: at each of the memory's stages, for its battles are balanced one by one, and when one is lived again.
void whole(uint32_t G)
{
    const uint32_t asch = G + kRecords + 6u * kRecordSize;
    w32(asch + 0x1Cu, r32(asch + 0x24u));
    w32(asch + 0x20u, r32(asch + 0x28u));
    w32(asch + 0x84u, 0u); // fallen (bit 0: a battle begun with it is lost at once) and the other states
}

void strengthen(uint32_t G)
{
    const uint32_t luke = G + kRecords, asch = G + kRecords + 6u * kRecordSize;
    at(asch + 0x10u)[0] = at(luke + 0x10u)[0];
    std::memcpy(at(asch + 0x18u), at(luke + 0x18u), 0x70u);
    whole(G);
    walkAs(g_story ? g_story->walker.c_str() : nullptr);
    if (g_story && !g_story->shown.empty())
    {
        char name[16]{}; // a record begins with it; the game put back has its own again
        std::snprintf(name, sizeof(name), "%s", g_story->shown.c_str());
        std::memcpy(at(asch), name, sizeof(name));
    }
    std::fprintf(stderr, "[memory] the character at level %u, HP %u, TP %u\n", at(asch + 0x10u)[0], r32(asch + 0x1Cu), r32(asch + 0x20u));
}

// In the battle request: how the battle ended (0 won, 1 lost, 2 fled; the main loop at 0x119390 makes 1 the game over, unless bit 0 of
// +0x4B is set, which it clears after each battle).
constexpr uint32_t kOutcome = 0x28u, kMayLose = 0x4Bu;
void startBattle(uint32_t G, uint32_t number)
{
    const uint32_t request = r32(kRequestPtr);
    g_battle = nullptr;
    for (const Battle &b : g_story->battles)
        if (b.number == number)
            g_battle = &b;
    if (!pointer(request) || !g_battle)
        return void(std::fprintf(stderr, "[memory] no battle %u\n", number));
    if (g_battle->guest.count != 0u)
        battle_guest::stage(g_battle->guest);
    w32(request + 8u, g_battle->stage);
    w32(request + 0xCu, g_battle->formation);
    w32(request + 0x14u, g_battle->music);
    w32(request + kOutcome, 0u);
    at(request + kMayLose)[0] |= 1u; // as the game's own battles that may be lost: back to the field, no game over
    w32(G + 0x3ACu, 0x80060008u); // the battle's mode, the field's as the one before
    g_scaled = false;
    std::fprintf(stderr, "[memory] battle %u: formation %u, %u of our own\n", number, g_battle->formation, g_battle->guest.count);
}

// The game's enemies were made for a party of four at their own level: here they meet one, at theirs. Their level is brought to
// his, then their HP made for one fighter's blows and their strength for one target's guard.
void scale(uint32_t B, uint32_t G)
{
    const uint32_t level = at(G + kRecords + 6u * kRecordSize + 0x10u)[0];
    const float health = g_battle ? g_battle->health : 1.0f, strength = g_battle ? g_battle->strength : 1.0f;
    const uint32_t enemies = at(B + kCount + 1u)[0];
    for (uint32_t i = 0; i < enemies && i < 8u; ++i)
    {
        const uint32_t actor = B + kActors + (at(B + kOrder + 8u + i)[0] + 4u) * kActorSize, v = r32(actor + 0x2Cu);
        if (!pointer(v))
            continue;
        const uint32_t own = std::max(1u, r32(v));
        const float ratio = std::clamp((static_cast<float>(level) + 1.0f) / static_cast<float>(own), 0.6f, 2.5f);
        auto times = [&](uint32_t a, float f) { w32(a, std::max(1u, static_cast<uint32_t>(std::lround(static_cast<double>(r32(a)) * f)))); };
        const float hp = std::pow(ratio, 1.25f) * health;
        times(v + 4u, hp), times(v + 0xCu, hp);
        times(v + 0x14u, ratio * strength), times(v + 0x1Cu, ratio * strength); // physical and fonic attack
        times(v + 0x18u, ratio), times(v + 0x20u, ratio);                       // defences
        if (g_log)
            std::fprintf(stderr, "[memory] enemy %u: level %u to the character's %u, HP %u, attack %u, defence %u\n", i, own, level, r32(v + 4u), r32(v + 0x14u),
                         r32(v + 0x18u));
        if (g_quick == 'w')
            w32(v + 4u, 1u);
    }
}
// TOA_ASCH_FIGHT=lose: at 1 HP the whole fight (left alone he eats an Apple Gel and wins).
void frail(uint32_t B)
{
    const uint32_t guest = battle_guest::fighter();
    if (const uint32_t asch = r32((guest ? guest : B + kActors) + 0x2Cu); pointer(asch) && r32(asch + 4u) > 1u)
        w32(asch + 4u, 1u);
}

// The link's light over the scenes (as mirror_quest.cpp draws its own).
void light(uint32_t G)
{
    static uint32_t phase = 0u, frames = 0u, from = 0u;
    constexpr uint32_t kGather = 66u, kOpen = 44u, kHeld = 600u;
    const uint32_t map = r32(kMapNow);
    const bool field = (r32(G + 0x3ACu) & 0xFFu) == 6u;
    const std::vector<int32_t> &maps = (g_story ? *g_story : storyOf(variable(kWhich))).maps;
    const bool here = field && std::find(maps.begin(), maps.end(), static_cast<int32_t>(map)) != maps.end();
    // The white holds while one map goes and the next comes, and opens there by itself.
    uint32_t now = here ? variable(kLight) : field && phase == 1u ? 1u : 0u;
    if (here && phase == 1u && now == 1u && map != from)
        now = 2u, setVariable(kLight, 2u);
    if (now == 0u && phase == 0u)
        return;
    if (now == 1u && phase != 1u)
        from = map;
    frames = now == phase ? frames + 1u : 0u;
    phase = now;
    if (phase == 2u && frames > kOpen) // over: else it would open again after the next battle
        setVariable(kLight, 0u), phase = 0u;
    battle_roster::Resonance r;
    r.named = false;
    r.shown = (phase == 1u && frames <= kGather + kHeld) || (phase == 2u && frames <= kOpen);
    r.gather = phase == 1u ? std::min(1.0f, static_cast<float>(frames) / kGather) : 1.0f;
    r.emerge = phase == 2u ? std::min(1.0f, static_cast<float>(frames) / kOpen) : 0.0f;
    r.camera[0] = r.camera[5] = r.camera[10] = 1.0f;
    r.at[0] = 0.5f, r.at[1] = 0.52f, r.at[2] = 1.0f;
    battle_roster::showLight(r);
}

// TOA_<NAME>_TEST=N (tests): from the first walk on a field, the memory as if lived up to the story's test N, or the present it begins in
// (without a memory card: the game's story is left at that step).
int32_t g_test = -1;
void test(uint32_t G)
{
    static uint32_t frames = 0u;
    if (++frames < 120u)
        return;
    const Story &s = *g_story;
    const Test &t = s.tests[std::min(static_cast<size_t>(g_test), s.tests.size() - 1u)];
    if (!t.lived)
    {
        setVariable(kStep, std::max(s.firstStep, variable(kStep)));
        if (s.firstFlag != 0u)
            at(G + kFlags + s.firstFlag / 8u)[0] |= static_cast<uint8_t>(1u << (s.firstFlag % 8u));
        for (const uint32_t f : s.testFlags)
            at(G + kFlags + f / 8u)[0] |= static_cast<uint8_t>(1u << (f % 8u));
    }
    else
    {
        setVariable(kWhich, s.number);
        keep(G);
        alone(G);
        if (g_strengthen)
            strengthen(G);
        setVariable(kState, 2u), setVariable(kStage, t.stage), setVariable(kAfter, t.after), setVariable(kStep, s.then);
    }
    w32(G + 0x3C4u, static_cast<uint32_t>(t.map));
    std::memcpy(at(G + 0x3CCu), &t.x, 4u), std::memcpy(at(G + 0x3D0u), &t.y, 4u), std::memcpy(at(G + 0x3D4u), &t.z, 4u), std::memcpy(at(G + 0x3D8u), &t.facing, 4u);
    w32(G + 0x3C8u, r32(G + 0x3C8u) + 0x40u);
    std::fprintf(stderr, "[memory] test %d of %s: map %d\n", g_test, s.name.c_str(), t.map);
    g_test = -1;
}

// TOA_ASCH_WHERE=FILE (tests, tools/play_plan.py "walk"): the map and the leader's place on the field, written a few times a second.
std::string g_where;
void tellWhere(uint32_t G)
{
    static uint32_t frames = 0u;
    if (g_where.empty() || ++frames % 6u != 0u || (r32(G + 0x3ACu) & 0xFFu) != 6u)
        return;
    const uint32_t scene = r32(TOA_A(0x5D7AE4u));
    if (!pointer(scene) || !pointer(r32(scene + 0xC0u)) || !pointer(r32(r32(scene + 0xC0u))))
        return;
    for (uint32_t node = r32(r32(r32(scene + 0xC0u)) + 4u), n = 0u; pointer(node) && n < 600u; node = r32(node + 12u), ++n)
        if (const uint32_t thing = r32(node); pointer(thing) && r32(thing + 0x14u) >= 1u && r32(thing + 0x14u) <= 7u)
        {
            float p[3];
            std::memcpy(p, at(thing + 0x18u), 12u);
            FILE *f = std::fopen(g_where.c_str(), "w");
            static bool told = false;
            if (!told)
                told = true, std::fprintf(stderr, "[memory] where: %s %s\n", g_where.c_str(), f ? "written" : "cannot be written");
            if (f)
                std::fprintf(f, "%d %.1f %.1f %.1f %u\n", static_cast<int32_t>(r32(kMapNow)), p[0], p[1], p[2], frames), std::fclose(f);
            return;
        }
}

void tick()
{
    const uint32_t G = r32(kGamePtr);
    if (!pointer(G) || !pointer(variables()))
        return;
    const uint32_t mode = r32(G + 0x3ACu) & 0xFFu, state = variable(kState);
    if (g_log)
    {
        static uint32_t before[8]{};
        uint32_t now[8];
        for (uint32_t i = 0u; i < 8u; ++i)
            now[i] = variable(kState + i);
        if (std::memcmp(now, before, sizeof(now)) != 0)
            std::memcpy(before, now, sizeof(now)), std::fprintf(stderr, "[memory] map %d: state %u, stage %u, fight %u, light %u, answer %u, after %u, story %u, thought %u\n",
                                                                static_cast<int32_t>(r32(kMapNow)), now[0], now[1], now[2], now[3], now[4], now[5], now[6], now[7]);
    }
    tellWhere(G);
    if (g_test >= 0 && mode == 6u && !g_active)
        return test(G);
    if (state == 1u && !g_active)
        keep(G), setVariable(kState, 2u);
    else if (state == 4u && g_active)
    {
        alone(G);
        if (g_strengthen)
            strengthen(G);
        setVariable(kState, 2u);
    }
    else if (state == 5u && g_active)
        whole(G), setVariable(kState, 2u);
    else if ((state == 6u || state == 8u) && g_active)
        putBack(G, state == 6u);
    else if (g_active && state != 2u)
    {
        // Another game was loaded (or the memory's game was lost and one was loaded): what was kept is not that game's.
        g_game.clear(), g_variables.clear();
        g_active.store(false, std::memory_order_relaxed);
        battle_guest::clear();
        walkAs(nullptr);
        std::fprintf(stderr, "[memory] the memory was left (state %u): nothing put back\n", state);
    }
    if (!g_active)
    {
        if (state == 0u && variable(kLight) == 0u && g_test < 0)
            g_story = nullptr;
        if (mode == 6u)
            light(G);
        return;
    }
    // For the log: how long the fight itself lasted (not the results) and how the character came out of it.
    static uint32_t battleFrames = 0u, left[3]{};
    if (const uint32_t B = mode == 8u ? r32(kBattlePtr) : 0u; pointer(B) && r32(B + 0x68u) == kFightState)
    {
        ++battleFrames;
        const uint32_t guest = battle_guest::fighter(), life = r32((guest ? guest : B + kActors) + 0x2Cu);
        if (pointer(life))
            left[0] = r32(life + 4u), left[1] = r32(life + 0xCu), left[2] = r32(life + 8u);
    }
    else if (battleFrames != 0u)
    {
        std::fprintf(stderr, "[memory] battle %u: the fight lasted %.1f s; HP %u of %u left, TP %u\n", g_battle ? g_battle->number : 0u, battleFrames / 60.0, left[0], left[1],
                     left[2]);
        battleFrames = 0u;
    }
    // The battle is over and the field is back: which scene goes on.
    static bool fought = false;
    if (mode == 8u)
        fought = true;
    else if (mode == 6u && std::exchange(fought, false))
        if (const uint32_t request = r32(kRequestPtr), then = variable(kAfter); pointer(request) && then > kFought && then < kFought + kLost)
        {
            const uint32_t outcome = r32(request + kOutcome);
            if (g_quick == 'l' && outcome == 1u)
                g_quick = 'w';
            setVariable(kAfter, then - kFought + (outcome == 0u || (g_battle && g_battle->mayEndEitherWay) ? 0u : kLost));
            std::fprintf(stderr, "[memory] the battle was %s\n", outcome == 0u ? "won" : outcome == 1u ? "lost" : "fled from");
        }
    if (mode == 6u)
    {
        // Half a second after the scene that asked for it has ended and the party walks.
        static uint32_t waited = 0u;
        if (const uint32_t formation = variable(kFight); formation == 0u)
            waited = 0u;
        else if (++waited >= 30u)
            waited = 0u, setVariable(kFight, 0u), startBattle(G, formation);
        g_scaled = false;
        light(G);
    }
    else if (mode == 8u && !g_scaled)
    {
        const uint32_t B = r32(kBattlePtr);
        if (pointer(B) && r32(B + 0x68u) == kFightState && (!g_battle || g_battle->guest.count == 0u || battle_guest::fighter() != 0u))
            scale(B, G), g_scaled = true;
    }
    if (const uint32_t B = r32(kBattlePtr); mode == 8u && g_quick == 'l' && pointer(B) && r32(B + 0x68u) == kFightState)
        frail(B);
}

void frame(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    if (ctx->pc == kFrame)
    {
        g_rdram = rdram, tick();
        if (g_test < 0 && active()) // TOA_RAM_GUARD (diagnosis): who writes where, during the memory too
            ram_guard::arm(rdram, ctx);
    }
    g_frame(rdram, ctx, runtime);
}

void spotWrite(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    if (ctx->pc == kSpotWrite && g_building) // the kept ones are in place
        ctx->pc = getRegU32(ctx, 31);
    else
        g_spotWrite(rdram, ctx, runtime);
}

// A save made while the memory is lived is the game as it was when it began: loaded, it is the game before the memory.
void saveBuild(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    const uint32_t G = r32(kGamePtr);
    if (ctx->pc != kSaveBuild || !g_active || !pointer(G) || g_game.size() != kGameSize)
        return g_saveBuild(rdram, ctx, runtime);
    // It copies and sums 48 KB: far over a hold's usual millisecond. Cut short, its second half was built from the memory's own data.
    const ps2x::EeHold hold(60000000u);
    const uint32_t home = getRegU32(ctx, 31);
    std::vector<uint8_t> game(at(G), at(G) + kGameSize), vars(at(variables()), at(variables()) + kVariablesSize),
        camera(at(G + kCamera), at(G + kCamera) + kCameraSize);
    std::memcpy(at(G), g_game.data(), kGameSize);
    std::memcpy(at(G + kCamera), g_camera.data(), kCameraSize);
    std::memcpy(at(variables()), g_variables.data(), kVariablesSize);
    g_building = true;
    g_saveBuild(rdram, ctx, runtime);
    g_building = false;
    std::memcpy(at(G + kCamera), camera.data(), kCameraSize);
    std::memcpy(at(G), game.data(), kGameSize);
    std::memcpy(at(variables()), vars.data(), kVariablesSize);
    if (ctx->pc != home)
        std::fprintf(stderr, "[memory] the save was not built in one go: it may hold the memory's own data\n");
    std::fprintf(stderr, "[memory] a save during the memory holds the game from before it (map %d, step %u)\n",
                 static_cast<int32_t>(g_game.size() >= 0x3C8u ? *reinterpret_cast<const uint32_t *>(&g_game[0x3C4u]) : 0u),
                 *reinterpret_cast<const uint32_t *>(&g_variables[8u * kStep + 4u]));
}
} // namespace

void add(Story story) { g_stories.push_back(std::move(story)); }

void install(PS2Runtime &runtime)
{
    if (g_stories.empty())
        return;
    const char *log = std::getenv("TOA_ASCH_LOG");
    g_log = log && *log == '1';
    const char *strength = std::getenv("TOA_ASCH_STRENGTH");
    g_strengthen = !(strength && *strength == '0');
    if (const char *f = std::getenv("TOA_ASCH_FIGHT"); f && (*f == 'w' || *f == 'l'))
        g_quick = *f;
    if (const char *w = std::getenv("TOA_ASCH_WHERE"); w && *w)
        g_where = w, std::fprintf(stderr, "[memory] the leader's place goes to %s\n", w);
    for (const Story &s : g_stories)
    {
        std::string variable = "TOA_" + s.name + "_TEST";
        std::transform(variable.begin(), variable.end(), variable.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
        if (const char *t = std::getenv(variable.c_str()); t && *t && !s.tests.empty())
            g_test = std::max(0, std::atoi(t)), g_story = &s;
    }
    g_frame = runtime.lookupFunction(kFrame);
    g_saveBuild = runtime.lookupFunction(kSaveBuild);
    g_spotWrite = runtime.lookupFunction(kSpotWrite);
    if (!g_frame || !runtime.replaceFunction(kFrame, &frame))
        std::fprintf(stderr, "[memory] no frame hook: the side stories cannot run\n");
    if (!g_saveBuild || !g_spotWrite || !runtime.replaceFunction(kSaveBuild, &saveBuild) || !runtime.replaceFunction(kSpotWrite, &spotWrite))
        std::fprintf(stderr, "[memory] no save hook\n");
}
#else
void add(Story) {}
void install(PS2Runtime &) {}
#endif
} // namespace toa::story_memory
