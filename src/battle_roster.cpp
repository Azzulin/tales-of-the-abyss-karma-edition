#include "battle_roster.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <mutex>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

#include "battle_files.h"
#include "extended_ram.h"
#include "mirror_quest.h"
#include "ps2_runtime.h"
#include "ps2_runtime_macros.h"
#include "ram_guard.h"
#include "runtime/ee_hold.h"
#include "runtime/ps2_save_state.h"

extern const uint32_t g_ps2RecompiledFunctionTableBase_btl;
extern const uint32_t g_ps2RecompiledFunctionTableEnd_btl;
extern PS2Runtime::RecompiledFunction g_ps2RecompiledFunctionTable_btl[];

namespace toa::battle_roster
{
namespace
{
std::mutex g_viewMutex;
View g_view;
} // namespace

Resonance g_sceneLight;
void showLight(const Resonance &light)
{
    const std::lock_guard<std::mutex> lock(g_viewMutex);
    g_sceneLight = light;
}
Resonance sceneLight()
{
    const std::lock_guard<std::mutex> lock(g_viewMutex);
    return g_sceneLight;
}

View view()
{
    const std::lock_guard<std::mutex> lock(g_viewMutex);
    return g_view;
}

#if !(defined(TOA_REGION_JP) && TOA_REGION_JP)
namespace
{
// ---- The game. Battle overlay (BTL):
constexpr uint32_t kFrame = TOA_A(0x64FBB0u);     // the battle's frame dispatcher, on B+0x68
constexpr uint32_t kTeardown = TOA_A(0x69D6E0u);  // the battle's end: every fighter, model slot and weapon set
constexpr uint32_t kBlockReturn = TOA_A(0x67D2B8u); // malloc's return in the maker of the battle's state block
constexpr uint32_t kRegistry = TOA_A(0x69D9E0u);  // (id): the character's object in the resource registry, loaded if pending
constexpr uint32_t kVectorAt = TOA_A(0x668950u);  // (vector, index): the element (8 bytes; +4 the model)
constexpr uint32_t kUnitSelf = TOA_A(0x6886F0u);  // (actor): its unit in the battle's update lists, at actor+0
constexpr uint32_t kActorReset = TOA_A(0x667C10u); // (actor, side, slot): state, flags and parameter blocks as at the start
constexpr uint32_t kBind = TOA_A(0x667DB0u);      // (actor, model slot, id): model instance, motions, the character's tables
constexpr uint32_t kActorBones = TOA_A(0x6678F0u);
constexpr uint32_t kBody = TOA_A(0x68A950u);      // (actor, actor+0x2800, A.h[0x264+2i], 0, t0 = *0x5D6AB8; f12, f13): a body
constexpr uint32_t kMotion = TOA_A(0x660420u);    // (actor, motion, flags, 0; f12 speed, f13 blend)
constexpr uint32_t kActorHome = TOA_A(0x665B20u); // (out, actor): three floats for actor+0x2824
constexpr uint32_t kWeaponLoad = TOA_A(0x6A1310u);   // (archive, set, parameters)
constexpr uint32_t kWeaponCreate = TOA_A(0x6A11C0u); // (actor weapon, set, parameters)
constexpr uint32_t kWeaponAttach = TOA_A(0x6A1070u); // (actor, actor weapon, index, A.b[0x2504+i], 1)
constexpr uint32_t kWeaponFree = TOA_A(0x6A1A90u);   // (set)
constexpr uint32_t kAiSetup = TOA_A(0x666360u);
constexpr uint32_t kFaceSet = TOA_A(0x6601F0u);      // (actor, 0, 0)
constexpr uint32_t kArteSetup = TOA_A(0x662F60u);
constexpr uint32_t kPart = TOA_A(0x68EC80u);         // (model instance, part, 0)
constexpr uint32_t kRefresh = TOA_A(0x668010u);      // (actor): control mode, HP, TP and status from the character's record
constexpr uint32_t kStore = TOA_A(0x667EE0u);        // (actor): the other way, as the battle's end does for the active ones
constexpr uint32_t kTurnTo = TOA_A(0x669EC0u);       // (actor, target, 1, 0, 0): faces the target
constexpr uint32_t kNeutral = TOA_A(0x658340u);     // (actor, 0, 1, 1; f12 blend): drops the arte under way, back to the standing motion
constexpr uint32_t kActorClean = TOA_A(0x668830u);
constexpr uint32_t kEffect = TOA_A(0x689120u); // (actor, where, follows, bank, effect, 1 = also while paused; f12 size): a common effect
constexpr uint32_t kSound = TOA_A(0x6AD320u);  // (id): the battle's menu sounds
constexpr uint32_t kSoundChosen = 1u, kSoundBack = 2u, kSoundNo = 3u, kSoundMove = 5u;
constexpr uint32_t kDecide = TOA_A(0x665A70u), kAsksFor = 0x6Au;
constexpr uint32_t kStill = TOA_A(0x67D1F0u);    // (B, owner, 8, frames, -1): all stands still but the owner, as in an overlimit
constexpr uint32_t kCameraTo = TOA_A(0x655A40u); // (B+0xA8, 0, actor, 4; f12 1000, f13 0, f14 0.1): the overlimit's close look at a fighter
constexpr uint32_t kDim = TOA_A(0x67B250u);      // (B, 0, frames, 0x80; f12 how much): the field darkens
constexpr uint32_t kSoundAt = TOA_A(0x6ACF30u);  // (id, position): a sound of the battle
constexpr uint32_t kFind = TOA_A(0x67CDD0u); // (id, standing): the fighter with that character or enemy id, 0 when not in the field
// The last boss's script (enemy 0x11A) needs Luke and Tear: it looks them up once and later uses them without a check.
constexpr uint32_t kLastBossScript = TOA_A(0x6B9EF0u), kLastBossScriptEnd = TOA_A(0x6BAC00u);
// What slides in while the battle menu's pause lasts: the items found so far, the tactics' sign.
constexpr uint32_t kPauseList = TOA_A(0x66AE30u), kPauseSign = TOA_A(0x67C2F0u);
constexpr uint32_t kNameTable = TOA_A(0x6C2030u);    // [7 characters][11 costumes] of battle file names
constexpr uint32_t kSetupWord = TOA_A(0x5D6AB8u);
// Main executable.
constexpr uint32_t kMalloc = TOA_A(0x32AAB0u), kFree = TOA_A(0x32AA70u);
constexpr uint32_t kAnimDestroy = TOA_A(0x20F330u), kAnimLoad = TOA_A(0x20F420u); // (animation[, {pointer, size}])
constexpr uint32_t kClumpDestroy = TOA_A(0x20C9C0u), kClumpLoad = TOA_A(0x20CB00u); // (model[, {pointer, size}])
constexpr uint32_t kFaceReset = TOA_A(0x208730u);      // (actor+0x2C8)
constexpr uint32_t kRecordStatus = TOA_A(0x28BA60u);   // (record, flag, on): flag 1 is fallen
constexpr uint32_t kUnload = TOA_A(0x296600u);         // (registry object): drops what it holds
constexpr uint32_t kUnloadReturn = TOA_A(0x1178C4u);   // its call at the battle's start, per character (s3 = id)
// Data.
constexpr uint32_t kGamePtr = TOA_A(0x5D7808u), kBattlePtr = TOA_A(0x5D86E0u), kPadsPtr = TOA_A(0x5D8078u);

// The battle's state block B.
constexpr uint32_t kRetailBlock = 0xC8C20u;
constexpr uint32_t kOpening = 5u, kFight = 6u;  // B+0x68
constexpr uint32_t kCount = 0x2290u, kOrder = 0x2292u, kClock = 0x224Cu, kPaused = 0x2278u, kLeader = 0x2240u, kCameraActor = 0x10Cu;
constexpr uint32_t kMystic = 0x233Cu; // the fighter whose mystic arte runs: the game hides their side and the HUD until it ends
constexpr uint32_t kMenuPause = 2u; // a bit of B+0x2278: the battle menu's; 1 is Start's, 8 an overlimit's or mystic arte's
// A fighter's colour (s16 each: red, green, blue, 0x80 as painted) and how solid they are drawn (0..255).
constexpr uint32_t kColour = 0x27F8u, kSolid = 0x27FEu, kTintFrames = 0x28B4u, kMiddle = 0x2854u;
constexpr uint32_t kUnits = 0x3480u, kUnitSize = 0x300u, kRunHeads = kUnits + 0x60010u, kKindHeads = kUnits + 0x60F10u, kKinds = 4u;
constexpr uint32_t kSlotTable = 0x67DE8u, kSlotTableStep = 0xCu;
constexpr uint32_t kActors = 0x99070u, kActorSize = 0x2D10u, kModelSlots = 0xBB4A0u, kModelSlotSize = 0xA38u;
constexpr uint32_t kAnims = 0x34u, kAnimSize = 0x20u, kAnimCount = 0xA34u;
constexpr uint32_t kWeapons = 0xC3BC0u, kWeaponSetSize = 0x64u; // W: +0x18 + set*0x50 parameters, +0x1F8 + set*0x64 sets
constexpr uint32_t kActorWeapon = 0x4E0u, kActorWeaponSize = 0x278u;
constexpr uint32_t kWeaponBase = 0xBEu, kWeaponTable = 12u;
// Character records in the game data G.
constexpr uint32_t kLineUp = 0x661u, kRecords = 0x690u, kRecordSize = 0x350u, kRecordHp = 0x1Cu;
constexpr uint32_t kLuke = 1u, kAnise = 4u, kGuy = 5u, kAsch = 7u;
constexpr uint32_t kStillOwner = 0x2264u, kCameraOn = 0xA8u + 0x88u, kSysPtr = TOA_A(0x5D802Cu);

// What this module adds to the block: actors 17..19 (the first whose place lies after the retail block) and model slots
// 35..37 sit where the game's own index arithmetic finds them.
// Two of the game's common effects (0x689120, bank 0; "!cmd effect ID 0" shows one) make the light a swap happens in.
constexpr uint32_t kShafts = 2u, kRing = 8u; // shafts of light with sparks from the ground; a soft rainbow ring that opens
constexpr uint32_t kReserves = 3u, kFirstActor = 17u, kFirstModel = 35u;
static_assert(kActors + kFirstActor * kActorSize >= kRetailBlock);
static_assert(kModelSlots + kFirstModel * kModelSlotSize >= kActors + (kFirstActor + kReserves) * kActorSize);
constexpr uint32_t kSets = 0xD4000u, kSetsStep = 0x200u; // per reserve: two weapon sets (+0, +0x80), their parameters (+0x100, +0x180)
static_assert(kSets >= kModelSlots + (kFirstModel + kReserves) * kModelSlotSize);
constexpr uint32_t kState = 0xD4800u, kBlock = 0xD6000u;
constexpr uint32_t kPhase = kState + 0x00u;      // Phase
constexpr uint32_t kReady = kState + 0x04u;      // reserves set up, as bits
constexpr uint32_t kStarted = kState + 0x08u;    // reserves whose set-up began, as bits
constexpr uint32_t kReserveIds = kState + 0x0Cu; // u8[3]: who was set up in actor 17 + i
constexpr uint32_t kPlaces = kState + 0x10u;     // u8[3]: the actor in each reserve place
constexpr uint32_t kNextSwap = kState + 0x14u;   // battle clock from which a swap is allowed
constexpr uint32_t kSwaps = kState + 0x18u;
constexpr uint32_t kOurPause = kState + 0x1Cu;   // 1 while the choice holds the battle's menu pause
constexpr uint32_t kNeeded = kState + 0x20u;     // characters the battle's script needs in the field, as bits (1 << id)
constexpr uint32_t kTwin = kState + 0x24u;       // place + 1 of an Asch who is not in the line-up, here for the resonance only
constexpr uint32_t kLoan = kState + 0x28u;       // place + 1 that holds Luke while Asch stands in for him
constexpr uint32_t kLoanSlot = kState + 0x2Cu, kLoanEnd = kState + 0x30u; // the party slot, and the battle clock at which it ends
constexpr uint32_t kTwinRecord = 0xD5000u;       // his character record: Asch's artes and sword with Luke's level and strength
static_assert(kTwinRecord + kRecordSize <= kBlock);
constexpr uint32_t kNodeKinds = kState + 0x100u; // [fighter 0..6][20] the kind list's head of each parked unit
constexpr uint32_t kMaxNodes = 20u;
enum Phase : uint32_t { Fresh = 0x524F5330u, Building = 0x524F5331u, Ready = 0x524F5332u, Off = 0x524F5333u };

constexpr uint32_t kPadSize = 0x7Cu, kPadHeld = 0x38u, kPadWords = 5u; // +0x38.. held, changed, pressed, released, repeated
constexpr uint32_t kStick = 0x30u, kCircle = 0x20u, kTriangle = 0x10u, kStart = 0x800u;
constexpr uint32_t kUp = 0x1000u, kRight = 0x2000u, kDown = 0x4000u, kLeft = 0x8000u, kDpad = 0xF000u;

uint8_t *g_rdram = nullptr;
PS2Runtime::RecompiledFunction g_frame = nullptr, g_teardown = nullptr, g_malloc = nullptr, g_unload = nullptr, g_find = nullptr, g_pauseList = nullptr, g_pauseSign = nullptr, g_decide = nullptr;
std::unordered_map<uint32_t, PS2Runtime::RecompiledFunction> g_main;
bool g_newBlock = false;  // the block was just made: its added part is still to be cleared
uint32_t g_button = 0x0001u; // L2
uint32_t g_interval = 480u;  // battle frames between swaps
bool g_log = false;
bool g_choice = true; // the player may swap; off (TOA_PARTY=0) while the resonance or Legretta's battles still need the rest
bool g_resonance = true;
bool g_resonanceLearned = false; // TOA_RESONANCE=1: without its side quest (tests)
uint32_t g_resonanceButton = 0x0400u; // R3
uint32_t g_resonanceCost = 40u, g_resonanceFrames = 1800u; // TP; battle frames Asch stays

uint32_t r32(uint32_t a)
{
    uint32_t v;
    std::memcpy(&v, g_rdram + (a & PS2_RAM_MASK), 4u);
    return v;
}
uint32_t r16(uint32_t a)
{
    uint16_t v;
    std::memcpy(&v, g_rdram + (a & PS2_RAM_MASK), 2u);
    return v;
}
uint8_t r8(uint32_t a) { return g_rdram[a & PS2_RAM_MASK]; }
void w32(uint32_t a, uint32_t v) { std::memcpy(g_rdram + (a & PS2_RAM_MASK), &v, 4u); }
void w16(uint32_t a, uint32_t v)
{
    const uint16_t h = static_cast<uint16_t>(v);
    std::memcpy(g_rdram + (a & PS2_RAM_MASK), &h, 2u);
}
void w8(uint32_t a, uint32_t v) { g_rdram[a & PS2_RAM_MASK] = static_cast<uint8_t>(v); }

uint32_t battle() { return r32(kBattlePtr); }
uint32_t game() { return r32(kGamePtr); }
uint32_t actorAt(uint32_t B, uint32_t index) { return B + kActors + index * kActorSize; }
uint32_t record(uint32_t id) { return game() + kRecords + (id - 1u) * kRecordSize; }
uint32_t vitals(uint32_t actor) { return r32(actor + 0x2Cu); } // +4 HP, +8 TP, +0xC HP max, +0x10 TP max
uint32_t fighterOf(uint32_t index) { return index < 4u ? index : index - kFirstActor + 4u; } // 0..6

const char *name(uint32_t id)
{
    static const char *const names[] = {"-", "Luke", "Tear", "Jade", "Anise", "Guy", "Natalia", "Asch"};
    return id < 8u ? names[id] : "?";
}

// ---- The update lists. A unit is in two: the order it runs in (+0 next, +4 previous) and its kind's (+8, +0xC).
template <typename Each> void ownUnits(uint32_t actor, Each each)
{
    uint32_t n = 0u;
    if (const uint32_t unit = r32(actor))
        each(n, unit);
    ++n;
    for (uint32_t i = 0; i < 16u; ++i, ++n)
        if (const uint32_t unit = i < r16(actor + 0x26Cu) ? r32(actor + 0x254u + 4u * i) : 0u)
            each(n, unit);
    for (uint32_t i = 0; i < 2u; ++i, ++n)
        if (const uint32_t unit = r32(actor + kActorWeapon + i * kActorWeaponSize))
            each(n, unit);
}

void unlink(uint32_t node, uint32_t field) // left pointing at itself, as an own list: the game can still free it
{
    const uint32_t next = r32(node + field), previous = r32(node + field + 4u);
    w32(previous + field, next);
    w32(next + field + 4u, previous);
    w32(node + field, node);
    w32(node + field + 4u, node);
}

void linkLast(uint32_t head, uint32_t node, uint32_t field) // as 0x68AE90 does for a new unit
{
    const uint32_t last = r32(head + field + 4u);
    w32(node + field, head);
    w32(node + field + 4u, last);
    w32(last + field, node);
    w32(head + field + 4u, node);
}

void park(uint32_t B, uint32_t index)
{
    const uint32_t kinds = B + kNodeKinds + fighterOf(index) * kMaxNodes * 4u;
    ownUnits(actorAt(B, index), [&](uint32_t n, uint32_t unit) {
        if (r32(unit) == unit)
            return; // already out
        uint32_t head = 0u;
        for (uint32_t p = r32(unit + 8u), steps = 0u; steps < 600u && head == 0u; p = r32(p + 8u), ++steps)
            if (p >= B + kKindHeads && p < B + kKindHeads + kKinds * kUnitSize)
                head = p;
        if (head == 0u)
        {
            std::fprintf(stderr, "[roster] unit 0x%x of actor %u is in no list\n", unit, index);
            return;
        }
        w32(kinds + 4u * n, head);
        unlink(unit, 0u);
        unlink(unit, 8u);
    });
}

void unpark(uint32_t B, uint32_t index)
{
    const uint32_t kinds = B + kNodeKinds + fighterOf(index) * kMaxNodes * 4u;
    ownUnits(actorAt(B, index), [&](uint32_t n, uint32_t unit) {
        const uint32_t head = r32(kinds + 4u * n);
        if (r32(unit) != unit || head == 0u)
            return;
        linkLast(B + kRunHeads + (r8(unit + 0x11u) % 5u) * kUnitSize, unit, 0u);
        linkLast(head, unit, 8u);
    });
}

// ---- Guest calls run one after another from a hook; one may be interrupted, and then it comes back through the hook's entry.
using Args = std::array<uint32_t, 6>; // a0..a3, t0, t1
struct Call
{
    uint32_t address;
    bool overlay;
    std::function<Args()> args;
    std::function<void(uint32_t)> after = nullptr;
    std::function<bool()> when = nullptr; // false: skipped (decided when it comes)
    bool floats = false;
    float f12 = 0.0f, f13 = 0.0f, f14 = 0.0f;
};
struct Runner
{
    std::vector<Call> calls;
    size_t step = 0u;
    bool entered = false; // a call was made and is not back yet
    std::array<uint64_t, 6> saved{}; // a0..a3, t0, ra of the hooked call
    bool idle() const { return step >= calls.size(); }
    void add(Call call)
    {
        if (idle())
            calls.clear(), step = 0u;
        calls.push_back(std::move(call));
    }
} g_build, g_end;

PS2Runtime::RecompiledFunction btl(uint32_t address)
{
    const uint32_t base = g_ps2RecompiledFunctionTableBase_btl, end = g_ps2RecompiledFunctionTableEnd_btl;
    return address < base || address >= end || (address & 3u) != 0u ? nullptr : g_ps2RecompiledFunctionTable_btl[(address - base) >> 2];
}

constexpr int kSavedRegisters[6] = {4, 5, 6, 7, 8, 31};

// Runs the calls from the hook at `home`; false: one was interrupted, the hook returns and is entered again when it ends.
// budgetMs: stops between two calls after that long (0: never), to go on at the next frame.
bool run(Runner &r, uint32_t home, double budgetMs, uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    const auto start = std::chrono::steady_clock::now();
    if (r.entered)
    {
        r.entered = false;
        if (r.calls[r.step].after)
            r.calls[r.step].after(getRegU32(ctx, 2));
        ++r.step;
    }
    else
        for (int i = 0; i < 6; ++i)
            r.saved[i] = GPR_U64(ctx, kSavedRegisters[i]);
    while (!r.idle())
    {
        const Call &call = r.calls[r.step];
        if (call.when && !call.when())
        {
            ++r.step;
            continue;
        }
        if (budgetMs > 0.0 && std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() > budgetMs)
            break;
        PS2Runtime::RecompiledFunction fn = call.overlay ? btl(call.address) : g_main[call.address];
        const Args a = call.args();
        for (int i = 0; i < 6; ++i)
            SET_GPR_U32(ctx, 4 + i, a[i]);
        if (call.floats)
            ctx->f[12] = call.f12, ctx->f[13] = call.f13, ctx->f[14] = call.f14;
        SET_GPR_U32(ctx, 31, home);
        ctx->pc = call.address;
        r.entered = true;
        fn(rdram, ctx, runtime);
        if (ctx->pc != home)
            return false;
        r.entered = false;
        if (call.after)
            call.after(getRegU32(ctx, 2));
        ++r.step;
    }
    for (int i = 0; i < 6; ++i)
        SET_GPR_U64(ctx, kSavedRegisters[i], r.saved[i]);
    ctx->pc = home;
    return true;
}

// ---- Setting a reserve up, in the order of the battle's own set-up (0x68B330 and 0x6A14B0 load, 0x64E1C0 sets up).
struct Files
{
    std::vector<uint8_t> character, weapon, second;
    uint32_t block = 0u; // the guest's copy of one entry at a time
};
std::array<Files, kReserves> g_files;

uint32_t entryOf(const std::vector<uint8_t> &d, uint32_t i)
{
    uint32_t v = 0u;
    if (4u * i + 4u <= d.size())
        std::memcpy(&v, &d[4u * i], 4u);
    return v;
}

bool weaponPiece(uint32_t B, uint32_t weapon, std::vector<uint8_t> &out)
{
    const uint32_t common = r32(B + 0x6Cu), table = common + r32(common + 4u + 4u * kWeaponTable);
    if (weapon < kWeaponBase || weapon - kWeaponBase >= 0x200u)
        return false;
    const uint32_t from = r32(table + 4u * (weapon - kWeaponBase)), to = r32(table + 4u * (weapon - kWeaponBase) + 4u);
    std::vector<uint8_t> packed;
    return to > from && to - from < 0x100000u && battle_files::read("BTL_WEP.BIN", packed, from, to - from) && battle_files::unpack(packed, out) &&
           out.size() >= 8u;
}

bool buildReserve(uint32_t B, uint32_t place, uint32_t id, std::string &why)
{
    Files &f = g_files[place];
    f = {};
    const bool twin = r32(B + kTwin) == place + 1u;
    const uint32_t rec = twin ? B + kTwinRecord : record(id), costume = r8(rec + 0x11u) & 0x7Fu;
    std::string file;
    for (uint32_t a = r32(kNameTable + ((id - 1u) * 11u + std::min(costume, 10u)) * 4u); a != 0u && r8(a) != 0u && file.size() < 64u; ++a)
        file += static_cast<char>(std::toupper(r8(a)));
    file = file.substr(file.find_last_of('/') + 1u);
    std::vector<uint8_t> packed;
    if (file.empty() || !battle_files::read(file, packed) || !battle_files::unpack(packed, f.character))
        return why = "cannot read " + (file.empty() ? std::string("the file's name") : file), false;
    const uint32_t size = static_cast<uint32_t>(f.character.size()), count = entryOf(f.character, 0u);
    if (count < 2u || count - 2u > (kAnimCount - kAnims) / kAnimSize || 4u * (count + 1u) > size)
        return why = file + ": bad archive", false;
    auto entry = [place](uint32_t i) { return entryOf(g_files[place].character, i); };
    auto end = [=](uint32_t i) { // of entry i: the next one present, else the file's end
        for (uint32_t j = i + 1u; j <= count; ++j)
            if (entry(j) != 0u)
                return entry(j);
        return size;
    };
    uint32_t piece = 0x100u;
    for (uint32_t i = 1u; i < count; ++i)
        if (const uint32_t at = entry(i); at != 0u)
        {
            if (at + 0x18u > size || end(i) > size || end(i) < at || (i >= 2u && entryOf(f.character, at / 4u + 5u) == 0u))
                return why = file + ": entry " + std::to_string(i) + " is broken", false;
            piece = std::max(piece, end(i) - at);
        }
    weaponPiece(B, r16(rec + 0x88u), f.weapon);
    if (id == kAnise)
        weaponPiece(B, r16(rec + 0x8Eu), f.second);
    piece = std::max({piece, static_cast<uint32_t>(f.weapon.size()), static_cast<uint32_t>(f.second.size())});
    const uint32_t argument = (piece + 15u) & ~15u; // {pointer, size}, then three floats

    const uint32_t index = kFirstActor + place, actor = actorAt(B, index), model = B + kModelSlots + (kFirstModel + place) * kModelSlotSize;
    const uint32_t sets = B + kSets + place * kSetsStep, W = B + kWeapons;
    auto put = [=](const std::vector<uint8_t> &from, uint32_t start, uint32_t stop) {
        const uint32_t block = g_files[place].block;
        std::memcpy(g_rdram + (block & PS2_RAM_MASK), &from[start], stop - start);
        w32(block + argument, block);
        w32(block + argument + 4u, stop - start);
        return block + argument;
    };
    auto parked = [=](uint32_t) { park(B, index); };
    Runner &c = g_build;
    c.add({kMalloc, false, [=] { return Args{argument + 32u}; }, [=](uint32_t block) {
               g_files[place].block = block;
               w32(B + kStarted, r32(B + kStarted) | (1u << place));
               w8(B + kReserveIds + place, id);
           }});
    // The model (Anise's doll from the file, the others from the game's registry) and the animations.
    if (id == kAnise)
        c.add({kClumpLoad, false, [=] { return Args{model + 4u, put(g_files[place].character, entry(1), end(1))}; }, [=](uint32_t) { w32(model, model + 4u); }});
    else
    {
        c.add({kRegistry, true, [=] { return Args{id}; }, [=](uint32_t object) { w32(model, object); }});
        c.add({kVectorAt, true, [=] { return Args{r32(model) + 4u, 0u}; }, [=](uint32_t element) { w32(model, r32(element + 4u)); }});
    }
    for (uint32_t i = 0; i + 2u < count; ++i)
        if (entry(i + 2u) != 0u)
            c.add({kAnimLoad, false, [=] { return Args{model + kAnims + i * kAnimSize, put(g_files[place].character, entry(i + 2u), end(i + 2u))}; },
                   [=](uint32_t) { w32(model + kAnimCount, i + 1u); }});
    for (uint32_t i = 0; i < 2u; ++i)
        c.add({kWeaponLoad, true,
               [=] {
                   const std::vector<uint8_t> &from = i == 0u ? g_files[place].weapon : g_files[place].second;
                   put(from, 0u, static_cast<uint32_t>(from.size()));
                   return Args{g_files[place].block, sets + i * 0x80u, sets + 0x100u + i * 0x80u};
               },
               nullptr, [=] { return !(i == 0u ? g_files[place].weapon : g_files[place].second).empty(); }});
    // The fighter.
    c.add({kUnitSelf, true, [=] { return Args{actor}; }, parked});
    c.add({kActorReset, true, [=] { return w8(actor + 0x24Cu, id), Args{actor, 0u, 0u}; }});
    c.add({kBind, true, [=] { return Args{actor, kFirstModel + place, id}; }});
    c.add({kActorBones, true, [=] { return Args{actor}; }, [=](uint32_t) {
               w32(actor + 0x2B90u, 0u);
               w8(actor + 0x2BA5u, 1u);
               std::memcpy(g_rdram + ((actor + 0x2800u) & PS2_RAM_MASK), g_rdram + ((actorAt(B, r8(B + kOrder)) + 0x2800u) & PS2_RAM_MASK), 12u);
           }});
    const float reach = id == kAnise || id == kGuy ? 85.0f : 75.0f;
    for (uint32_t i = 0; i < 16u; ++i)
        c.add({kBody, true, [=] { return Args{actor, actor + 0x2800u, r16(actor + 0x264u + 2u * i), 0u, r32(kSetupWord)}; },
               [=](uint32_t unit) { w32(actor + 0x254u + 4u * i, unit), park(B, index); }, [=] { return i < r16(actor + 0x26Cu); }, true, reach, 75.0f});
    c.add({kMotion, true, [=] { return Args{actor, 0u, 1u, 0u}; }, nullptr, nullptr, true, 1.0f, 0.0f});
    c.add({kActorHome, true, [=] { return Args{g_files[place].block + argument + 16u, actor}; }, [=](uint32_t) {
               for (uint32_t k = 0; k < 3u; ++k)
                   w32(actor + 0x2824u + 4u * k, r32(g_files[place].block + argument + 16u + 4u * k));
           }});
    for (uint32_t i = 0; i < 2u; ++i)
    {
        // Guy's second weapon (the sheath) is the battle's own set 5, loaded for every battle.
        const bool shared = i == 1u && id == kGuy;
        const uint32_t set = shared ? W + 0x1F8u + 5u * kWeaponSetSize : sets + (i == 1u && id == kAnise ? 0x80u : 0u);
        const uint32_t parameters = shared ? W + 0x18u + 5u * 0x50u : sets + 0x100u + (i == 1u && id == kAnise ? 0x80u : 0u);
        const uint32_t weapon = actor + kActorWeapon + i * kActorWeaponSize;
        auto wanted = [=] { return i < r16(r32(actor + 0x30u) + 0x118u) && r32(set + 0x60u) > 0u; };
        c.add({kWeaponCreate, true, [=] { return Args{weapon, set, parameters}; }, nullptr, wanted});
        c.add({kWeaponAttach, true, [=] { return Args{actor, weapon, i, r8(actor + 0x2504u + i), 1u}; },
               [=](uint32_t) { w8(actor + i * kActorWeaponSize + 0x710u, 1u), park(B, index); }, wanted});
    }
    c.add({kAiSetup, true, [=] { return Args{actor}; }});
    c.add({kFaceSet, true, [=] { return Args{actor, 0u, 0u}; }});
    c.add({kArteSetup, true, [=] {
               w32(actor + 0x40u, actorAt(B, r8(B + kOrder + 8u) + 4u)); // the first enemy
               w32(actor + 0x3Cu, actor);
               w32(actor + 0x28u, rec);
               return Args{actor};
           }});
    struct Part
    {
        uint32_t id, at, part;
    };
    static constexpr Part kParts[] = {{1u, 0x270u, 0x10C5u}, {6u, 0x270u, 0x1043u}, {7u, 0x270u, 0x1156u},
                                      {kGuy, 0x270u, 0x1317u}, {kGuy, 0x270u, 0x1318u}, {kGuy, 0x764u, 0x136Eu}};
    for (const Part &p : kParts)
        if (p.id == id)
            c.add({kPart, true, [=] { return Args{actor + p.at, p.part, 0u}; }});
    c.add({kRefresh, true, [=] { return Args{actor}; }});
    c.add({kFree, false, [=] { return Args{g_files[place].block}; }, [=](uint32_t) {
               g_files[place] = {};
               park(B, index);
               w32(B + kReady, r32(B + kReady) | (1u << place));
               if (g_log)
                   std::fprintf(stderr, "[roster] %s is ready (HP %u, TP %u)\n", name(id), r32(vitals(actor) + 4u), r32(vitals(actor) + 8u));
           }});
    return true;
}

void logRecords()
{
    for (uint32_t c = 1; c <= 7u; ++c)
        std::fprintf(stderr, "[roster] record %s level %u experience %u HP %u TP %u\n", name(c), r8(record(c) + 0x10u), r32(record(c) + 0x18u),
                     r32(record(c) + kRecordHp), r32(record(c) + 0x20u));
}

bool inLineUp(uint32_t id)
{
    for (uint32_t i = 0; i < 8u; ++i)
        if (r8(game() + kLineUp + i) == id)
            return true;
    return false;
}

// Learned in the side quest "The other half of the note" (mirror_quest.cpp).
bool resonanceLearned()
{
    return g_resonance && (g_resonanceLearned || ((r8(game() + 0x58u + mirror_quest::kLearned / 8u) >> (mirror_quest::kLearned % 8u)) & 1u) != 0u);
}

// Luke's resonance needs Asch. Outside the line-up he gets a place of his own, which the choice never offers, and a record of his own:
// his name, artes and sword with Luke's level and strength. The game's record of him, and so the save, is never written.
uint32_t addTwin(uint32_t B, uint32_t place)
{
    if (!resonanceLearned() || r8(B + kCount) != 4u || place >= kReserves || !inLineUp(kLuke) || inLineUp(kAsch))
        return 0u;
    const uint32_t own = B + kTwinRecord, luke = record(kLuke);
    std::memcpy(g_rdram + (own & PS2_RAM_MASK), g_rdram + (record(kAsch) & PS2_RAM_MASK), kRecordSize);
    w8(own + 0x10u, r8(luke + 0x10u)); // the level; then experience, HP, TP and strength with what Luke wears
    std::memcpy(g_rdram + ((own + 0x18u) & PS2_RAM_MASK), g_rdram + ((luke + 0x18u) & PS2_RAM_MASK), 0x70u);
    w32(B + kTwin, place + 1u);
    std::string why;
    if (!buildReserve(B, place, kAsch, why))
    {
        w32(B + kTwin, 0u);
        std::fprintf(stderr, "[resonance] not in this battle: %s\n", why.c_str());
        return 0u;
    }
    w8(B + kPlaces + place, kFirstActor + place);
    return 1u;
}

// The battle opens: the reserves of the line-up, when the party is the usual four (an event's smaller party swaps with no one).
void begin(uint32_t B)
{
    const uint32_t G = game();
    uint32_t found = 0u;
    const uint32_t members = r8(B + kCount);
    if (members == 4u)
        for (uint32_t i = 4u; i < 8u && found < kReserves; ++i)
        {
            const uint32_t id = r8(G + kLineUp + i);
            bool here = id < 1u || id > 7u;
            for (uint32_t s = 0; s < 4u; ++s)
                here = here || r8(G + kLineUp + s) == id;
            std::string why;
            if (here || (!g_choice && !(id == kAsch && resonanceLearned()))) // without the choice: only who the resonance needs
                continue;
            if (!buildReserve(B, found, id, why))
            {
                std::fprintf(stderr, "[roster] %s stays out of this battle: %s\n", name(id), why.c_str());
                continue;
            }
            w8(B + kPlaces + found, kFirstActor + found);
            ++found;
        }
    found += addTwin(B, found);
    w32(B + kPhase, found ? Building : Off);
    if (g_log)
    {
        std::fprintf(stderr, "[roster] a battle with %u members, %u reserve(s)\n", members, found);
        logRecords();
    }
}

// ---- The swap.
// Who points at a fighter because of their place in the party follows the newcomer: the camera, the leader, the slot's entry in the
// battle's table, whoever targets them. Effects and artes in flight keep the one who made them.
void follow(uint32_t B, uint32_t slot, uint32_t from, uint32_t to)
{
    auto move = [&](uint32_t at) {
        if (r32(at) == from)
            w32(at, to);
    };
    move(B + kCameraActor);
    move(B + kLeader);
    move(B + kSlotTable + slot * kSlotTableStep);
    for (uint32_t side = 0; side < 2u; ++side)
        for (uint32_t i = 0; i < r8(B + kCount + side) && i < 8u; ++i)
        {
            const uint32_t actor = actorAt(B, r8(B + kOrder + side * 8u + i) + side * 4u);
            if (actor == from || actor == to)
                continue;
            move(actor + 0x3Cu);
            move(actor + 0x40u);
        }
}

void look(uint32_t actor, uint32_t solid, uint32_t colour)
{
    w16(actor + kSolid, solid);
    for (uint32_t i = 0; i < 3u; ++i)
        w16(actor + kColour + 2u * i, colour);
    w16(actor + kTintFrames, 0u);
}

void exchange(uint32_t B, uint32_t slot, uint32_t incoming)
{
    const uint32_t outgoing = r8(B + kOrder + slot), from = actorAt(B, outgoing), to = actorAt(B, incoming);
    park(B, outgoing);
    w8(B + kOrder + slot, incoming);
    // The newcomer stands where the other stood, with their control mode, pad and target.
    std::memcpy(g_rdram + ((to + 0x2800u) & PS2_RAM_MASK), g_rdram + ((from + 0x2800u) & PS2_RAM_MASK), 12u);
    std::memcpy(g_rdram + ((to + 0x2824u) & PS2_RAM_MASK), g_rdram + ((from + 0x2824u) & PS2_RAM_MASK), 12u);
    w8(to + 0x249u, r8(from + 0x249u));
    w32(to + 0x2B90u, r32(from + 0x2B90u));
    const uint32_t target = r32(from + 0x40u);
    if (target >= actorAt(B, 4u) && target < actorAt(B, 12u))
        w32(to + 0x40u, target);
    look(from, 255u, 0x80u);
    follow(B, slot, from, to);
    unpark(B, incoming);
}

bool fallen(uint32_t actor) { return r32(vitals(actor) + 4u) == 0u || r8(actor + 0x24Bu) < 3u; }

// On their feet with nothing going on: standing, walking or running (states 1 to 4).
bool atEase(uint32_t actor)
{
    const uint32_t state = r32(actor + 4u);
    return state >= 1u && state <= 4u;
}

// The battle plays a scene (the last boss's talk): the whole party is held in state 22.
bool scene(uint32_t B)
{
    for (uint32_t s = 0; s < r8(B + kCount) && s < 4u; ++s)
        if ((r32(actorAt(B, r8(B + kOrder + s)) + 4u) & 0xFFu) != 22u)
            return false;
    return true;
}

// In an arte or attack (state 7) or a cast (8) of their own, on the ground: what a swap may cut short. Not while hit, down or in the air.
bool interruptible(uint32_t actor)
{
    const uint32_t state = r32(actor + 4u) & 0xFFu;
    float height;
    const uint32_t bits = r32(actor + 0x2804u);
    std::memcpy(&height, &bits, 4u);
    return (state == 7u || state == 8u) && height <= 0.1f;
}

// A reserve the choice may offer: not the resonance's Asch, nor Luke while he is away.
bool offered(uint32_t B, uint32_t place)
{
    return place < kReserves && ((r32(B + kReady) >> place) & 1u) && r32(B + kTwin) != place + 1u && r32(B + kLoan) != place + 1u;
}

bool needed(uint32_t B, uint32_t slot) { return (r32(B + kLoan) != 0u && r32(B + kLoanSlot) == slot) || (r32(B + kNeeded) >> (r8(actorAt(B, r8(B + kOrder + slot)) + 0x24Cu) & 31u)) & 1u; }

// The next place in the party, from `slot` on, whose member may leave.
uint32_t leaver(uint32_t B, uint32_t slot)
{
    const uint32_t members = std::clamp<uint32_t>(r8(B + kCount), 1u, 4u);
    for (uint32_t i = 0; i < members; ++i)
        if (!needed(B, (slot + i) % members))
            return (slot + i) % members;
    return slot % members;
}

void neutral(uint32_t actor)
{
    g_build.add({kNeutral, true, [=] { return Args{actor, 0u, 1u, 1u}; }, [=](uint32_t) { w32(actor + 4u, 1u); },
                 [=] { return !fallen(actor) && !atEase(actor); }, true, 8.0f, 0.0f});
}

bool swap(uint32_t B, uint32_t slot, uint32_t place)
{
    const uint32_t outgoing = r8(B + kOrder + slot), incoming = r8(B + kPlaces + place), G = game();
    const uint32_t from = actorAt(B, outgoing), to = actorAt(B, incoming), idOut = r8(from + 0x24Cu), idIn = r8(to + 0x24Cu);
    exchange(B, slot, incoming);
    w8(B + kPlaces + place, outgoing);
    // The line-up: what the menus, the HUD and the results read.
    for (uint32_t i = 0; i < 8u; ++i)
        if (const uint32_t id = r8(G + kLineUp + i); id == idOut || id == idIn)
            w8(G + kLineUp + i, id == idOut ? idIn : idOut);
    w32(B + kNextSwap, r32(B + kClock) + g_interval);
    w32(B + kSwaps, r32(B + kSwaps) + 1u);
    // The one who leaves is written to their record now: the battle's end does it for the active four only.
    g_build.add({kStore, true, [=] { return Args{from}; }});
    neutral(from); // else they would go on with it when they come back
    g_build.add({kTurnTo, true, [=] { return Args{to, r32(to + 0x40u), 1u, 0u, 0u}; }});
    if (g_log)
        std::fprintf(stderr, "[roster] swap %u: slot %u, %s (HP %u, TP %u, state %u) out, %s (HP %u, TP %u) in\n", r32(B + kSwaps), slot, name(idOut),
                     r32(vitals(from) + 4u), r32(vitals(from) + 8u), r32(from + 4u), name(idIn), r32(vitals(to) + 4u), r32(vitals(to) + 8u));
    return true;
}

void sound(uint32_t id)
{
    g_build.add({kSound, true, [=] { return Args{id}; }});
}
void effect(uint32_t actor, uint32_t where, uint32_t bank, uint32_t id, float size)
{
    g_build.add({kEffect, true, [=] { return Args{actor, where, 0u, bank, id, 0u}; }, nullptr, nullptr, true, size, 0.0f});
}

// A swap asked for: it waits for the member to be done, then one dissolves into light and the other comes out of it.
constexpr uint32_t kPatience = 240u; // frames a swap waits for a member who is hit, down or in the air
constexpr uint32_t kCourtesy = 20u;  // frames it waits for an arte to end by itself (an AI chains them) before cutting it short
constexpr uint32_t kLeave = 12u, kEnter = 18u;
struct Request
{
    int32_t slot = -1, place = -1;
    uint32_t frames = 0u; // how long it still waits
    uint32_t leaving = 0u, entering = 0u; // frames to go of each half
    uint32_t actor = 0u;                  // who leaves, then who enters
    bool busy() const { return frames > 0u || leaving > 0u || entering > 0u; }
} g_request;
struct Controls
{
    bool open = false, swallow = false, kept = false;
    uint32_t last = 0u, slot = 0u, held = 0u;
    uint32_t refused = 0u;
    int32_t refusedPlace = -1;
} g_controls;

void refuse(int32_t place, const char *why)
{
    g_controls.refused = 40u;
    g_controls.refusedPlace = place;
    if (g_log)
        std::fprintf(stderr, "[roster] no swap: %s\n", why);
}

void transition(uint32_t B)
{
    Request &r = g_request;
    if (const uint32_t performer = r32(B + kMystic)) // it waits for a mystic arte's end: cut short, the party would stay hidden
    {
        if (performer == r.actor && r.leaving > 0u) // begun by the one who leaves: they stay after all
        {
            look(r.actor, 255u, 0x80u);
            r.leaving = 0u;
            r.frames = kPatience;
        }
        if (performer != r.actor || r.entering == 0u)
            return;
    }
    if (r.frames > 0u)
    {
        const uint32_t actor = actorAt(B, r8(B + kOrder + static_cast<uint32_t>(r.slot)));
        if (needed(B, static_cast<uint32_t>(r.slot)))
        {
            r.frames = 0u;
            return refuse(r.place, "the story needs that member here");
        }
        const bool cut = r.frames <= kPatience - kCourtesy && interruptible(actor);
        if (cut)
            neutral(actor);
        if (cut || atEase(actor) || fallen(actor))
        {
            if (g_log)
                std::fprintf(stderr, "[roster] %s leaves after %u frame(s)%s\n", name(r8(actor + 0x24Cu)), kPatience - r.frames, cut ? ", cut short" : "");
            r.frames = 0u;
            r.leaving = kLeave;
            r.actor = actor;
            effect(actor, actor + 0x2800u, 0u, kShafts, 1.0f);
        }
        else if (--r.frames == 0u)
        {
            refuse(r.place, "the fighter is busy");
            sound(kSoundNo);
        }
        return;
    }
    if (r.leaving > 0u && needed(B, static_cast<uint32_t>(r.slot))) // the script asked for them this moment
    {
        look(r.actor, 255u, 0x80u);
        r.leaving = 0u;
        return refuse(r.place, "the story needs that member here");
    }
    if (r.leaving > 0u)
    {
        --r.leaving;
        const uint32_t t = kLeave - r.leaving; // brighter first, then gone
        look(r.actor, 255u * r.leaving / kLeave, std::min(0xFFu, 0x80u + 0x7Fu * 2u * t / kLeave));
        if (r.leaving == 0u)
        {
            const uint32_t leaver = r.actor;
            swap(B, static_cast<uint32_t>(r.slot), static_cast<uint32_t>(r.place));
            r.actor = actorAt(B, r8(B + kOrder + static_cast<uint32_t>(r.slot)));
            r.entering = kEnter;
            look(r.actor, 0u, 0xFFu);
            effect(r.actor, leaver + kMiddle, 0u, kRing, 1.0f);
        }
        return;
    }
    if (r.entering > 0u)
    {
        --r.entering;
        const uint32_t t = kEnter - r.entering;
        look(r.actor, std::min(255u, 255u * 3u * t / (2u * kEnter)), 0x80u + 0x7Fu * r.entering / kEnter);
        if (r.entering == 0u)
            r = {};
    }
}

// ---- Luke's arte "Mirror Resonance": Asch comes out of him and fights in his place for a while.
// The battle stands still under the game's own still (as in an overlimit) while two waves of light come into tune
// (battle_roster_ui.cpp draws them); at the moment they are one the fighters change places. The line-up does not change: for the
// game's records, the results and the save it was Luke all along. An Asch made for this shares Luke's HP and TP.
constexpr uint32_t kGather = 66u, kEmerge = 44u, kFade = 14u;
struct Echo
{
    enum Phase : uint8_t { None, Wait, Gather, Emerge, WaitBack, Fade, Back } phase = None;
    uint32_t frames = 0u, last = 0u;
    uint32_t place = 0u, slot = 0u;
    bool asked = false, strayed = false;
    bool busy() const { return phase != None; }
} g_echo;

void soundAt(uint32_t actor, uint32_t id)
{
    g_build.add({kSoundAt, true, [=] { return Args{id, actor + 0x2878u}; }});
}
void lightAt(uint32_t actor, uint32_t where, uint32_t id, float size) // one of the common effects, which lives on in the still
{
    g_build.add({kEffect, true, [=] { return Args{actor, where, 0u, 0u, id, 1u}; }, nullptr, nullptr, true, size, 0.0f});
}

bool sharesLife(uint32_t B) { return r32(B + kTwin) != 0u; }
void passLife(uint32_t from, uint32_t to)
{
    for (uint32_t i = 0; i < 2u; ++i) // HP, TP
        w32(vitals(to) + 4u + 4u * i, std::min(r32(vitals(from) + 4u + 4u * i), r32(vitals(to) + 0xCu + 4u * i)));
    w16(to + 0x23Eu, r16(from + 0x23Eu)); // the overlimit gauge
}

// The one in `place` and the one in `slot` change places, with nothing else: no line-up, no record.
void crossOver(uint32_t B, uint32_t slot, uint32_t place)
{
    const uint32_t outgoing = r8(B + kOrder + slot), incoming = r8(B + kPlaces + place), from = actorAt(B, outgoing), to = actorAt(B, incoming);
    if (sharesLife(B))
        passLife(from, to);
    exchange(B, slot, incoming);
    std::memcpy(g_rdram + ((to + kMiddle) & PS2_RAM_MASK), g_rdram + ((from + kMiddle) & PS2_RAM_MASK), 12u); // the light goes there this very frame
    w8(B + kPlaces + place, outgoing);
    if (r32(B + kCameraOn) == from)
        w32(B + kCameraOn, to);
}

void lukeReturns(uint32_t B)
{
    const uint32_t slot = r32(B + kLoanSlot), place = r32(B + kLoan) - 1u;
    const bool fell = fallen(actorAt(B, r8(B + kOrder + slot)));
    crossOver(B, slot, place);
    const uint32_t luke = actorAt(B, r8(B + kOrder + slot));
    if (g_log && fell)
        std::fprintf(stderr, "[resonance] Asch fell\n");
    if (fell && sharesLife(B)) // what felled Asch broke the resonance, not Luke
        w32(vitals(luke) + 4u, std::max(1u, r32(vitals(luke) + 0xCu) / 4u));
    w32(B + kLoan, 0u);
    if (g_log)
        std::fprintf(stderr, "[resonance] Luke is back, HP %u, TP %u\n", r32(vitals(luke) + 4u), r32(vitals(luke) + 8u));
}

// The fight is over, or the battle goes away: at once and without calls.
void lukeBackNow(uint32_t B)
{
    if (g_echo.phase == Echo::Gather || g_echo.phase == Echo::Emerge || g_echo.phase == Echo::Fade || g_echo.phase == Echo::Back)
        look(actorAt(B, r8(B + kOrder + g_echo.slot)), 255u, 0x80u);
    const uint32_t last = g_echo.last;
    g_echo = {};
    g_echo.last = last;
    if (r32(B + kLoan) != 0u)
        lukeReturns(B);
}

void refuseResonance(const char *why)
{
    const uint32_t last = g_echo.last; // the button is still down: one press, one answer
    g_echo = {};
    g_echo.last = last;
    sound(kSoundNo);
    if (g_log)
        std::fprintf(stderr, "[resonance] no: %s\n", why);
}

void askResonance(uint32_t B)
{
    Echo &e = g_echo;
    if (r32(B + kLoan) != 0u) // again: Luke comes back before the time
    {
        e.phase = Echo::WaitBack;
        e.frames = 0u;
        if (g_log)
            std::fprintf(stderr, "[resonance] Luke is called back\n");
        return;
    }
    uint32_t slot = 4u, place = kReserves;
    for (uint32_t s = 0; s < r8(B + kCount) && s < 4u; ++s)
        if (r8(actorAt(B, r8(B + kOrder + s)) + 0x24Cu) == kLuke)
            slot = s;
    for (uint32_t p = 0; p < kReserves; ++p)
        if (((r32(B + kReady) >> p) & 1u) && r8(actorAt(B, r8(B + kPlaces + p)) + 0x24Cu) == kAsch)
            place = p;
    if (slot == 4u || place == kReserves)
        return refuseResonance(slot == 4u ? "Luke is not in the field" : "Asch cannot be reached");
    const uint32_t luke = actorAt(B, r8(B + kOrder + slot));
    if (needed(B, slot) || fallen(luke) || fallen(actorAt(B, r8(B + kPlaces + place))))
        return refuseResonance(needed(B, slot) ? "the story needs Luke here" : "one of the two has fallen");
    if (r32(vitals(luke) + 8u) < g_resonanceCost)
        return refuseResonance("not enough TP");
    e.phase = Echo::Wait;
    e.frames = 0u;
    e.slot = slot;
    e.place = place;
}

void resonance(uint32_t B)
{
    Echo &e = g_echo;
    const uint32_t pads = r32(kPadsPtr), held = pads != 0u ? r32(pads + kPadHeld) : 0u, pressed = held & ~e.last;
    e.last = held;
    if (!resonanceLearned()) // the button is the game's
        return;
    if (pads != 0u) // the game sees nothing of the button
        for (uint32_t i = 0; i < kPadWords; ++i)
            w32(pads + kPadHeld + 4u * i, r32(pads + kPadHeld + 4u * i) & ~g_resonanceButton);
    const bool asked = e.asked || (pressed & g_resonanceButton);
    e.asked = false;
    const bool still = e.phase == Echo::Gather || e.phase == Echo::Emerge;
    if ((r32(B + kPaused) & ~(still ? 8u : 0u)) != 0u || g_controls.open || (r32(B + kMystic) != 0u && !still))
    {
        e.asked = asked && (r32(B + kPaused) & 7u) == 0u && !g_controls.open; // pressed in another arte's still: taken up after it
        return;
    }
    if (e.phase == Echo::None)
    {
        if (r32(B + kLoan) != 0u)
        {
            const uint32_t asch = actorAt(B, r8(B + kOrder + r32(B + kLoanSlot)));
            e.slot = r32(B + kLoanSlot);
            if (fallen(asch) || static_cast<int32_t>(r32(B + kClock) - r32(B + kLoanEnd)) >= 0)
                e.phase = Echo::WaitBack, e.frames = 0u;
        }
        if (e.phase == Echo::None && asked && !g_request.busy() && !scene(B))
            askResonance(B);
        if (e.phase == Echo::None)
            return;
    }
    const uint32_t actor = actorAt(B, r8(B + kOrder + e.slot));
    ++e.frames;
    switch (e.phase)
    {
    case Echo::Wait:
    case Echo::WaitBack:
    {
        const bool back = e.phase == Echo::WaitBack, cut = e.frames > (back ? kCourtesy : 4u) && interruptible(actor);
        if (!back && (fallen(actor) || needed(B, e.slot)))
            return refuseResonance("Luke cannot now");
        if (cut)
            neutral(actor);
        if (!cut && !atEase(actor) && !(back && fallen(actor)))
        {
            if (!back && e.frames > kPatience)
                refuseResonance("Luke is busy");
            return;
        }
        e.frames = 0u;
        if (back)
        {
            e.phase = Echo::Fade;
            lightAt(actor, actor + 0x2800u, kShafts, 1.0f);
            return;
        }
        w32(vitals(actor) + 8u, r32(vitals(actor) + 8u) - g_resonanceCost);
        e.phase = Echo::Gather;
        w8(actor + kAsksFor, 0u); // what was asked for before
        g_build.add({kMotion, true, [=] { return Args{actor, 0x18u, 8u, 1u}; }, nullptr, nullptr, true, 1.0f, 4.0f}); // the overlimit's pose
        g_build.add({kStill, true, [=] { return Args{B, actor, 8u, kGather + kEmerge, 0xFFFFFFFFu}; }});
        g_build.add({kCameraTo, true, [=] { return Args{B + 0xA8u, 0u, actor, 4u}; }, nullptr, nullptr, true, 1000.0f, 0.0f, 0.1f});
        g_build.add({kDim, true, [=] { return Args{B, 0u, kGather + kEmerge, 0x80u}; }, nullptr, nullptr, true, 0.5f, 0.0f});
        soundAt(actor, 0x18Fu);
        lightAt(actor, actor + 0x2800u, kShafts, 1.0f);
        if (g_log)
            std::fprintf(stderr, "[resonance] begins, HP %u, TP %u\n", r32(vitals(actor) + 4u), r32(vitals(actor) + 8u));
        return;
    }
    case Echo::Gather:
        if (g_log && !atEase(actor) && !e.strayed)
            e.strayed = true, std::fprintf(stderr, "[resonance] acts in the still: state %u at frame %u\n", r32(actor + 4u) & 0xFFu, e.frames);
        look(actor, 255u, 0x80u + 0x7Fu * e.frames / kGather);
        if (e.frames == kGather / 2u)
            lightAt(actor, actor + kMiddle, kRing, 1.0f);
        if (e.frames < kGather)
            return;
        {
            crossOver(B, e.slot, e.place);
            const uint32_t asch = actorAt(B, r8(B + kOrder + e.slot));
            w32(B + kLoan, e.place + 1u);
            w32(B + kLoanSlot, e.slot);
            w32(B + kLoanEnd, r32(B + kClock) + g_resonanceFrames);
            if (r32(B + kStillOwner) == actor)
                w32(B + kStillOwner, asch);
            look(asch, 0u, 0xFFu);
            neutral(actor);
            g_build.add({kTurnTo, true, [=] { return Args{asch, r32(asch + 0x40u), 1u, 0u, 0u}; }});
            g_build.add({kMotion, true, [=] { return Args{asch, 0x18u, 8u, 1u}; }, nullptr, nullptr, true, 1.0f, 0.0f});
            soundAt(asch, 0x18Bu);
            lightAt(asch, asch + kMiddle, kRing, 1.6f);
            e.phase = Echo::Emerge;
            e.frames = 0u;
            if (g_log)
                std::fprintf(stderr, "[resonance] Asch, HP %u, TP %u\n", r32(vitals(asch) + 4u), r32(vitals(asch) + 8u));
        }
        return;
    case Echo::Emerge:
    {
        const uint32_t t = std::min(e.frames, kEmerge);
        if (g_log && e.frames < kEmerge && !atEase(actor) && !e.strayed)
            e.strayed = true, std::fprintf(stderr, "[resonance] acts in the still: Asch, state %u at frame %u\n", r32(actor + 4u) & 0xFFu, e.frames);
        look(actor, std::min(255u, 255u * 2u * t / kEmerge), 0xFFu - 0x7Fu * t / kEmerge);
        if (e.frames >= kEmerge && !(r32(B + kPaused) & 8u))
        {
            look(actor, 255u, 0x80u);
            g_build.add({kNeutral, true, [=] { return Args{actor, 0u, 1u, 1u}; }, [=](uint32_t) { w32(actor + 4u, 1u); }, [=] { return !fallen(actor); }, true, 8.0f, 0.0f});
            e.phase = Echo::None;
        }
        return;
    }
    case Echo::Fade:
        look(actor, 255u * (kFade - std::min(e.frames, kFade)) / kFade, std::min(0xFFu, 0x80u + 0x7Fu * 2u * e.frames / kFade));
        if (e.frames < kFade)
            return;
        {
            const bool fell = fallen(actor);
            look(actor, 255u, 0x80u);
            lukeReturns(B);
            const uint32_t luke = actorAt(B, r8(B + kOrder + e.slot));
            if (!fell)
                neutral(actor);
            look(luke, 0u, 0xFFu);
            g_build.add({kTurnTo, true, [=] { return Args{luke, r32(luke + 0x40u), 1u, 0u, 0u}; }});
            lightAt(luke, luke + kMiddle, kRing, 1.0f);
            e.phase = Echo::Back;
            e.frames = 0u;
        }
        return;
    case Echo::Back:
        look(actor, std::min(255u, 255u * 3u * e.frames / (2u * kEnter)), 0xFFu - 0x7Fu * std::min(e.frames, kEnter) / kEnter);
        if (e.frames >= kEnter)
        {
            look(actor, 255u, 0x80u);
            e.phase = Echo::None;
        }
        return;
    case Echo::None:
        return;
    }
}

void showResonance(uint32_t B, Resonance &r)
{
    const Echo &e = g_echo;
    if (r32(B + kLoan) != 0u)
    {
        const int32_t left = static_cast<int32_t>(r32(B + kLoanEnd) - r32(B + kClock));
        r.slot = static_cast<int32_t>(r32(B + kLoanSlot));
        r.left = std::clamp(static_cast<float>(left) / static_cast<float>(g_resonanceFrames), 0.0f, 1.0f);
    }
    if (e.phase != Echo::Gather && e.phase != Echo::Emerge)
        return;
    r.gather = e.phase == Echo::Gather ? static_cast<float>(e.frames) / kGather : 1.0f;
    r.emerge = e.phase == Echo::Emerge ? std::min(1.0f, static_cast<float>(e.frames) / kEmerge) : 0.0f;
    auto real = [](uint32_t a) {
        const uint32_t bits = r32(a);
        float v;
        std::memcpy(&v, &bits, 4u);
        return v;
    };
    const uint32_t middle = actorAt(B, r8(B + kOrder + e.slot)) + kMiddle, sys = r32(kSysPtr), camera = sys != 0u ? r32(sys + 0x74u) : 0u;
    if (camera == 0u)
        return;
    r.shown = true;
    for (uint32_t i = 0; i < 3u; ++i)
        r.at[i] = real(middle + 4u * i);
    for (uint32_t i = 0; i < 16u; ++i)
        r.camera[i] = real(camera + 0x20u + 4u * i);
}

void closeChoice(uint32_t B)
{
    g_controls.open = false;
    g_controls.swallow = true;
    w32(B + kPaused, r32(B + kPaused) & ~kMenuPause);
    w32(B + kOurPause, 0u);
    if (g_log)
        std::fprintf(stderr, "[roster] choice closed, clock %u\n", r32(B + kClock));
}

// Pad 1. The button opens the choice and the battle stands still as under its own menu: held, it closes when let go; tapped, it
// stays until someone is chosen or the button, circle, triangle or Start is pressed. Left, down and right take the reserve in
// that place, up picks the member who leaves.
void controls(uint32_t B)
{
    constexpr uint32_t kTap = 15u; // frames
    Controls &c = g_controls;
    const uint32_t pads = r32(kPadsPtr);
    if (pads == 0u)
        return;
    if (r32(B + kOurPause) != 0u && !c.open) // a state saved with the choice open
        closeChoice(B);
    const uint32_t held = r32(pads + kPadHeld), pressed = held & ~c.last;
    c.last = held;
    if (!c.open)
    {
        if ((pressed & g_button) && r32(B + kPaused) == 0u && !g_request.busy() && !g_echo.busy() && !scene(B) && r32(B + kMystic) == 0u &&
            (offered(B, 0u) || offered(B, 1u) || offered(B, 2u)))
        {
            c.open = true;
            c.kept = false;
            c.slot = leaver(B, 0u);
            c.held = 0u;
            w32(B + kPaused, r32(B + kPaused) | kMenuPause);
            w32(B + kOurPause, 1u);
            if (g_log)
                std::fprintf(stderr, "[roster] choice open, clock %u\n", r32(B + kClock));
            sound(kSoundMove);
        }
    }
    else
    {
        ++c.held;
        const int32_t place = (pressed & kLeft) ? 0 : (pressed & kRight) ? 1 : (pressed & kDown) ? 2 : -1;
        if (place >= 0)
        {
            const int32_t wait = static_cast<int32_t>(r32(B + kNextSwap) - r32(B + kClock));
            const char *why = !offered(B, static_cast<uint32_t>(place))           ? "no one in that place"
                              : needed(B, c.slot)                                 ? "the story needs that member here"
                              : fallen(actorAt(B, r8(B + kPlaces + place)))       ? "the reserve has fallen"
                              : r32(B + kSwaps) != 0u && wait > 0                 ? "too soon"
                                                                                  : nullptr;
            if (why)
                refuse(place, why), sound(kSoundNo);
            else
            {
                g_request = {};
                g_request.slot = static_cast<int32_t>(c.slot);
                g_request.place = place;
                g_request.frames = kPatience;
                sound(kSoundChosen);
                closeChoice(B);
            }
        }
        else if (pressed & kUp)
        {
            c.slot = leaver(B, c.slot + 1u);
            sound(kSoundMove);
        }
        else if ((held & g_button) == 0u && c.held <= kTap)
            c.kept = true; // a tap: it stays open
        else if ((!c.kept && (held & g_button) == 0u) || (pressed & (kCircle | kTriangle | kStart)) || (c.kept && (pressed & g_button)))
        {
            sound(kSoundBack);
            closeChoice(B);
        }
    }
    // The game sees nothing of pad 1 meanwhile, nor what is still held when the choice closes, and never the button.
    c.swallow = c.open || (c.swallow && held != 0u);
    for (uint32_t i = 0; i < kPadWords; ++i)
        w32(pads + kPadHeld + 4u * i, c.swallow ? 0u : r32(pads + kPadHeld + 4u * i) & ~g_button);
    if (c.open)
        w32(pads + kStick, 0u), w32(pads + kStick + 4u, 0u);
}

void commands(uint32_t B) // pad FIFO, for tests: "!cmd swap SLOT ID" (at once, no rules), "!cmd roster"
{
    std::string line;
    while (ps2x::savestate::takeHostCommand(line))
    {
        std::istringstream in(line);
        std::string verb;
        uint32_t slot = 9u, id = 0u;
        in >> verb >> slot >> id;
        const bool ready = B != 0u && r32(B + kPhase) == Ready && r32(B + 0x68u) == kFight;
        if (verb == "swap" && ready && slot < 4u && r32(B + kMystic) == 0u)
        {
            bool done = false;
            for (uint32_t p = 0; p < kReserves && !done; ++p)
                if (offered(B, p) && !g_echo.busy() && r8(actorAt(B, r8(B + kPlaces + p)) + 0x24Cu) == id)
                    done = swap(B, slot, p);
            if (!done)
                std::fprintf(stderr, "[roster] '%s': not in reserve\n", line.c_str());
        }
        else if (verb == "swap")
            std::fprintf(stderr, "[roster] '%s': no fight, a mystic arte, or the reserves are not ready\n", line.c_str());
        else if (verb == "call" && ready && slot < 4u && needed(B, slot))
            std::fprintf(stderr, "[roster] '%s': the story needs that member here\n", line.c_str());
        else if (verb == "call" && ready && slot < 4u) // as the pad does it, without the wait between swaps
        {
            for (uint32_t p = 0; p < kReserves; ++p)
                if (!g_request.busy() && !g_echo.busy() && offered(B, p) && r8(actorAt(B, r8(B + kPlaces + p)) + 0x24Cu) == id)
                {
                    g_request.slot = static_cast<int32_t>(slot);
                    g_request.place = static_cast<int32_t>(p);
                    g_request.frames = kPatience;
                }
        }
        else if (verb == "effect" && ready) // "!cmd effect ID BANK" on the leader
            effect(actorAt(B, r8(B + kOrder)), actorAt(B, r8(B + kOrder)) + kMiddle, id, slot, 1.0f);
        else if (verb == "resonance" && ready) // "!cmd resonance": as the button does it
            g_echo.asked = true;
        else if (verb == "frail" && ready && r32(B + kLoan) != 0u) // "!cmd frail": the next blow fells Asch
            w32(vitals(actorAt(B, r8(B + kOrder + r32(B + kLoanSlot)))) + 4u, 1u);
        else if (verb == "weaken" && B != 0u && r32(B + 0x68u) == kFight) // "!cmd weaken": the enemies have 1 HP (to end a test's battle)
        {
            for (uint32_t i = 0; i < r8(B + kCount + 1u) && i < 8u; ++i)
                if (const uint32_t enemy = actorAt(B, r8(B + kOrder + 8u + i) + 4u); r32(vitals(enemy) + 4u) > 1u)
                    w32(vitals(enemy) + 4u, 1u);
        }
        else if (verb == "records") // "!cmd records": level, experience, HP and TP of everyone
            logRecords();
        else if (verb == "experience") // "!cmd experience N": N more for everyone (the results then raise levels)
            for (uint32_t c = 1; c <= 7u; ++c)
                w32(record(c) + 0x18u, r32(record(c) + 0x18u) + slot);
        else if (verb == "stage" && ready) // "!cmd stage": all still but the leader's effects, as in a mystic arte (to look at effects)
        {
            w32(B + 0x2264u, actorAt(B, r8(B + kOrder)));
            w32(B + 0x2268u, 1000000u);
            w32(B + 0x226Cu, 0xFFFFFFFFu);
            w32(B + kPaused, r32(B + kPaused) | 8u);
        }
        else if (verb == "roster" && B != 0u)
            for (uint32_t i = 0; i < 4u + kReserves; ++i)
            {
                const uint32_t index = i < 4u ? r8(B + kOrder + i) : r8(B + kPlaces + i - 4u), a = actorAt(B, index);
                if (r32(a) != 0u && (i < 4u || (r32(B + kReady) & (1u << (i - 4u)))))
                    std::fprintf(stderr, "[roster] %s %u: actor %u %s, HP %u, TP %u, state %u, control %02x\n", i < 4u ? "slot" : "reserve", i % 4u, index,
                                 name(r8(a + 0x24Cu)), r32(vitals(a) + 4u), r32(vitals(a) + 8u), r32(a + 4u), r8(a + 0x249u));
            }
    }
}

void publish(uint32_t B)
{
    View v;
    if (B != 0u && r32(B + kPhase) == Ready && r32(B + 0x68u) == kFight)
    {
        auto member = [&](uint32_t index, bool ready) {
            Member m;
            const uint32_t a = actorAt(B, index);
            if (r32(a) == 0u)
                return m;
            const uint32_t h = vitals(a);
            m = {r8(a + 0x24Cu), ready, fallen(a), r32(h + 4u), r32(h + 0xCu), r32(h + 8u), r32(h + 0x10u)};
            return m;
        };
        v.fight = true;
        v.members = std::min<uint32_t>(4u, r8(B + kCount));
        for (uint32_t s = 0; s < v.members; ++s)
            v.active[s] = member(r8(B + kOrder + s), true);
        for (uint32_t p = 0; p < kReserves; ++p)
            if (offered(B, p))
                v.reserve[p] = member(r8(B + kPlaces + p), true);
        v.open = g_controls.open;
        v.slot = g_controls.slot;
        const int32_t wait = static_cast<int32_t>(r32(B + kNextSwap) - r32(B + kClock));
        v.wait = r32(B + kSwaps) != 0u && wait > 0 ? static_cast<uint32_t>(wait) : 0u;
        v.waitFull = g_interval;
        v.refused = g_controls.refused;
        v.refusedPlace = g_controls.refusedPlace;
        v.waitingPlace = g_request.frames > 0u || g_request.leaving > 0u ? g_request.place : -1;
    }
    if (v.fight)
        showResonance(B, v.resonance);
    const std::lock_guard<std::mutex> lock(g_viewMutex);
    g_view = v;
}

// ---- Hooks.
void frame(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    g_rdram = rdram;
    if (ctx->pc != kFrame)
        return g_frame(rdram, ctx, runtime);
    const uint32_t B = battle();
    if (!g_build.entered)
    {
        if (g_newBlock && B != 0u)
        {
            g_newBlock = false;
            std::memset(rdram + ((B + kRetailBlock) & PS2_RAM_MASK), 0, kBlock - kRetailBlock);
            g_build = {};
            g_request = {};
            g_controls = {};
            g_echo = {};
            w32(B + kPhase, Fresh);
            ram_guard::arm(rdram, ctx);
        }
        const uint32_t phase = B != 0u ? r32(B + kPhase) : 0u, state = B != 0u ? r32(B + 0x68u) : 0u;
        if (static uint32_t last = 0u; g_log && state != last)
            std::fprintf(stderr, "[roster] battle state %u\n", last = state);
        // A battle that follows another without an opening (the last boss's second) starts right in the fight. A block without the
        // added part (an older build's state) never shows Fresh.
        if (phase == Fresh && (state == kOpening || state == kFight))
            begin(B);
        else if (phase == Building && g_build.idle())
            w32(B + kPhase, r32(B + kReady) ? Ready : Off);
        if (phase == Ready && state == kFight)
        {
            resonance(B);
            if (g_choice)
                controls(B);
            if (g_controls.refused > 0u)
                --g_controls.refused;
            if (r32(B + kPaused) == 0u)
                transition(B);
        }
        else if (g_controls.open && B != 0u)
            closeChoice(B);
        if (phase == Ready && state != kFight)
            lukeBackNow(B); // won, lost or fled: the results are Luke's
        commands(B);
        publish(B);
    }
    if (!g_build.idle() && !run(g_build, kFrame, 4.0, rdram, ctx, runtime))
        return;
    g_frame(rdram, ctx, runtime);
}

// The battle's end frees what its four slots hold. The first four go back to their places, the reserves are freed here.
void teardown(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    g_rdram = rdram;
    if (ctx->pc != kTeardown)
        return g_teardown(rdram, ctx, runtime);
    const uint32_t B = battle(), phase = B != 0u ? r32(B + kPhase) : 0u;
    if (g_end.idle() && (phase == Building || phase == Ready))
    {
        while (!g_build.idle()) // ended while the reserves were being set up: the rest of it first
            g_end.add(std::move(g_build.calls[g_build.step++]));
        g_build = {};
        lukeBackNow(B);
        for (uint32_t p = 0; p < kReserves; ++p) // who fell and was taken out gets up with 1 HP, as the active ones do
            if (const uint32_t a = actorAt(B, r8(B + kPlaces + p)); offered(B, p) && r32(vitals(a) + 4u) == 0u)
            {
                const uint32_t rec = record(r8(a + 0x24Cu));
                g_end.add({kRecordStatus, false, [=] { return w32(rec + kRecordHp, 1u), Args{rec, 1u, 0u}; }});
            }
        for (uint32_t s = 0; s < 4u; ++s)
            if (const uint32_t now = r8(B + kOrder + s); now != s)
            {
                for (uint32_t p = 0; p < kReserves; ++p)
                    if ((r32(B + kReady) & (1u << p)) && r8(B + kPlaces + p) == s)
                        w8(B + kPlaces + p, now);
                exchange(B, s, s);
            }
        for (uint32_t p = 0; p < kReserves; ++p)
        {
            const uint32_t actor = actorAt(B, kFirstActor + p), model = B + kModelSlots + (kFirstModel + p) * kModelSlotSize;
            const uint32_t sets = B + kSets + p * kSetsStep;
            auto built = [=] { return (r32(B + kReady) & (1u << p)) != 0u; };
            auto started = [=] { return (r32(B + kStarted) & (1u << p)) != 0u; };
            g_end.add({kFaceSet, true, [=] { return Args{actor, 0u, 0u}; }, nullptr, built});
            g_end.add({kFaceReset, false, [=] { return Args{actor + 0x2C8u}; }, nullptr, built});
            g_end.add({kActorClean, true, [=] { return Args{actor}; }, nullptr, built});
            for (uint32_t i = 0; i < 80u; ++i)
                g_end.add({kAnimDestroy, false, [=] { return Args{model + kAnims + i * kAnimSize}; }, nullptr,
                           [=] { return started() && i < r32(model + kAnimCount); }});
            g_end.add({kClumpDestroy, false, [=] { return Args{model + 4u}; }, nullptr, started});
            for (uint32_t i = 0; i < 2u; ++i)
                g_end.add({kWeaponFree, true, [=] { return Args{sets + i * 0x80u}; }, nullptr, [=] { return started() && r32(sets + i * 0x80u + 0x60u) > 0u; }});
        }
        w32(B + kPhase, Off);
        if (g_log)
        {
            std::fprintf(stderr, "[roster] the battle ends after %u swap(s)\n", r32(B + kSwaps));
            logRecords();
        }
    }
    if (!g_end.idle() && !run(g_end, kTeardown, 0.0, rdram, ctx, runtime))
        return;
    publish(0u);
    g_teardown(rdram, ctx, runtime);
}

void allocate(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    if (ctx->pc == kMalloc && getRegU32(ctx, 31) == kBlockReturn && getRegU32(ctx, 4) == kRetailBlock)
    {
        SET_GPR_U32(ctx, 4, kBlock);
        g_newBlock = true;
    }
    g_malloc(rdram, ctx, runtime);
}

// The battle's start (0x117800) drops from the resource registry every character outside the party: the reserves stay.
void unload(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    g_rdram = rdram;
    if (ctx->pc == kUnload && getRegU32(ctx, 31) == kUnloadReturn)
    {
        const uint32_t G = game(), id = getRegU32(ctx, 19); // s3
        for (uint32_t i = 4u; G != 0u && i < 8u; ++i)
            if (id != 0u && ((g_choice && r8(G + kLineUp + i) == id) || (resonanceLearned() && id == kAsch && inLineUp(kLuke))))
            {
                setReturnU32(ctx, 0u);
                ctx->pc = kUnloadReturn;
                return;
            }
    }
    g_unload(rdram, ctx, runtime);
}

void find(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    const uint32_t ra = getRegU32(ctx, 31), id = getRegU32(ctx, 4);
    const bool script = ctx->pc == kFind && ra >= kLastBossScript && ra < kLastBossScriptEnd && (id == 1u || id == 2u);
    g_find(rdram, ctx, runtime);
    if (!script || ctx->pc != ra || getRegU32(ctx, 2) == 0u)
        return;
    g_rdram = rdram;
    if (const uint32_t B = battle(); r32(B + kPhase) == Building || r32(B + kPhase) == Ready)
    {
        if (g_log && !((r32(B + kNeeded) >> id) & 1u))
            std::fprintf(stderr, "[roster] the script needs %s: they stay\n", name(id));
        w32(B + kNeeded, r32(B + kNeeded) | (1u << id));
    }
}

// Under the choice the pause is ours: the menu's own pieces stay away.
void withoutOurPause(uint32_t entry, PS2Runtime::RecompiledFunction original, uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    g_rdram = rdram;
    const uint32_t B = battle();
    if (ctx->pc != entry || B == 0u || r32(B + kPhase) != Ready || r32(B + kOurPause) == 0u)
        return original(rdram, ctx, runtime);
    const ps2x::EeHold hold; // to the call's end: the pause is put back after it
    const uint32_t paused = r32(B + kPaused);
    w32(B + kPaused, paused & ~kMenuPause);
    original(rdram, ctx, runtime);
    w32(B + kPaused, paused);
}
void pauseList(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime) { withoutOurPause(kPauseList, g_pauseList, rdram, ctx, runtime); }
void pauseSign(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime) { withoutOurPause(kPauseSign, g_pauseSign, rdram, ctx, runtime); }

// (actor), once a frame: who plays the fighter, the pad or the AI, asks here for the next action (+0x6A, 0: none). The one the
// resonance holds asks for nothing, as the game does when no one may decide; else an attack began in the middle of the light.
void decide(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    if (ctx->pc == kDecide && (g_echo.phase == Echo::Gather || g_echo.phase == Echo::Emerge))
    {
        g_rdram = rdram;
        const uint32_t B = battle(), actor = getRegU32(ctx, 4);
        if (B != 0u && actor == actorAt(B, r8(B + kOrder + g_echo.slot)))
        {
            w8(actor + kAsksFor, 0u);
            ctx->pc = getRegU32(ctx, 31);
            return;
        }
    }
    g_decide(rdram, ctx, runtime);
}

bool bind(uint32_t address, PS2Runtime::RecompiledFunction fn, PS2Runtime::RecompiledFunction &orig)
{
    const uint32_t base = g_ps2RecompiledFunctionTableBase_btl, end = g_ps2RecompiledFunctionTableEnd_btl;
    if (address < base || address >= end || !g_ps2RecompiledFunctionTable_btl[(address - base) >> 2])
        return false;
    orig = g_ps2RecompiledFunctionTable_btl[(address - base) >> 2];
    g_ps2RecompiledFunctionTable_btl[(address - base) >> 2] = fn;
    return true;
}
bool g_on = false;
} // namespace

bool ready() { return g_on; }
void parkFighter(uint8_t *rdram, uint32_t index) { g_rdram = rdram, park(battle(), index); }
void unparkFighter(uint8_t *rdram, uint32_t index) { g_rdram = rdram, unpark(battle(), index); }
void followFighter(uint8_t *rdram, uint32_t slot, uint32_t from, uint32_t to) { g_rdram = rdram, follow(battle(), slot, from, to); }

void install(PS2Runtime &runtime)
{
    const char *on = std::getenv("TOA_ROSTER"), *log = std::getenv("TOA_ROSTER_LOG"), *seconds = std::getenv("TOA_SWAP_INTERVAL");
    const char *button = std::getenv("TOA_SWAP_BUTTON");
    g_log = log && *log == '1';
    if ((on && *on == '0') || !extended_ram::active())
    {
        std::fprintf(stderr, "[roster] off%s\n", extended_ram::active() ? "" : ": it needs the extended RAM");
        return;
    }
    if (seconds && *seconds)
        g_interval = static_cast<uint32_t>(std::clamp(std::atof(seconds), 0.0, 120.0) * 60.0);
    if (button && *button)
    {
        static const std::unordered_map<std::string, uint32_t> names = {{"l2", 1u}, {"r2", 2u}, {"l1", 4u}, {"r1", 8u}, {"select", 0x100u}, {"l3", 0x200u}, {"r3", 0x400u}};
        if (const auto it = names.find(button); it != names.end())
            g_button = it->second;
    }
    if (const char *v = std::getenv("TOA_PARTY"); v && *v == '0')
        g_choice = false;
    if (const char *v = std::getenv("TOA_RESONANCE"); v && *v)
        g_resonance = *v != '0', g_resonanceLearned = *v == '1';
    if (const char *v = std::getenv("TOA_RESONANCE_SECONDS"); v && *v)
        g_resonanceFrames = static_cast<uint32_t>(std::clamp(std::atof(v), 3.0, 600.0) * 60.0);
    if (g_resonanceButton == g_button) // the choice was put on R3: the resonance goes to L3
        g_resonanceButton = 0x0200u;
    for (uint32_t a : {kFree, kAnimDestroy, kAnimLoad, kClumpDestroy, kClumpLoad, kFaceReset, kRecordStatus})
        g_main[a] = runtime.lookupFunction(a);
    g_malloc = g_main[kMalloc] = runtime.lookupFunction(kMalloc);
    g_unload = runtime.lookupFunction(kUnload);
    bool ok = g_unload != nullptr;
    for (const auto &[a, fn] : g_main)
        ok = ok && fn;
    for (uint32_t a : {kRegistry, kVectorAt, kUnitSelf, kActorReset, kBind, kActorBones, kBody, kMotion, kActorHome, kWeaponLoad, kWeaponCreate, kWeaponAttach,
                       kWeaponFree, kAiSetup, kFaceSet, kArteSetup, kPart, kRefresh, kStore, kTurnTo, kNeutral, kActorClean, kEffect, kSound,
                       kStill, kCameraTo, kDim, kSoundAt})
        ok = ok && btl(a);
    ok = ok && runtime.replaceFunction(kMalloc, &allocate) && runtime.replaceFunction(kUnload, &unload);
    ok = ok && bind(kFrame, &frame, g_frame) && bind(kTeardown, &teardown, g_teardown) && bind(kFind, &find, g_find) && bind(kPauseList, &pauseList, g_pauseList) && bind(kPauseSign, &pauseSign, g_pauseSign) && bind(kDecide, &decide, g_decide);
    g_on = ok;
    if (ok && !g_choice)
        std::fprintf(stderr, "[roster] on for the resonance and the side stories only: no swaps\n");
    else
        std::fprintf(stderr, ok ? "[roster] on: the whole party in every battle; a swap every %.1f s\n" : "[roster] functions missing: off\n", g_interval / 60.0);
}
#else
} // namespace toa::battle_roster
namespace toa::battle_roster
{
bool ready() { return false; }
void parkFighter(uint8_t *, uint32_t) {}
void unparkFighter(uint8_t *, uint32_t) {}
void followFighter(uint8_t *, uint32_t, uint32_t, uint32_t) {}
void install(PS2Runtime &) {}
#endif
} // namespace toa::battle_roster
