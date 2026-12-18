#include "reserve_swap.h"
#include "ram_guard.h"

#include <array>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

#include "ps2_runtime.h"
#include "ps2_runtime_macros.h"
#include "runtime/ps2_cd_image.h"
#include "runtime/ps2_save_state.h"

extern const uint32_t g_ps2RecompiledFunctionTableBase_btl;
extern const uint32_t g_ps2RecompiledFunctionTableEnd_btl;
extern PS2Runtime::RecompiledFunction g_ps2RecompiledFunctionTable_btl[];

namespace toa::reserve_swap
{
#if !(defined(TOA_REGION_JP) && TOA_REGION_JP)
namespace
{
// Battle overlay (BTL).
constexpr uint32_t kFrame = TOA_A(0x64FBB0u);    // the battle's frame dispatcher, on B+0x68 (table 0x6C0E00)
constexpr uint32_t kRegistry = TOA_A(0x69D9E0u); // (id): the character's object in the resource registry, loaded if pending
constexpr uint32_t kVectorAt = TOA_A(0x668950u); // (vector, index): the element (8 bytes; +4 the model)
constexpr uint32_t kBind = TOA_A(0x667DB0u);     // (actor, model slot, id): model instance, motions, the character's tables
constexpr uint32_t kRefresh = TOA_A(0x668010u);  // (actor): control mode, HP and the rest from the character record
constexpr uint32_t kAiSetup = TOA_A(0x666360u);  // (actor): per-actor set-up after the weapons (0x64E1C0)
constexpr uint32_t kMotionSet = TOA_A(0x6601F0u); // (actor, 0, 0): as the set-up calls it
constexpr uint32_t kArteSetup = TOA_A(0x662F60u); // (actor): after the record is set (0x64E1C0)
constexpr uint32_t kWeaponFree = TOA_A(0x6A1A90u);   // (set): frees a weapon set's models
constexpr uint32_t kWeaponLoad = TOA_A(0x6A1310u);   // (archive, set, parameters): a weapon piece into a set
constexpr uint32_t kWeaponCreate = TOA_A(0x6A11C0u); // (actor weapon, set, parameters): its model instances
constexpr uint32_t kWeaponAttach = TOA_A(0x6A1070u); // (actor, actor weapon, index, A+0x2504+index, 1)
constexpr uint32_t kActorReset = TOA_A(0x667C10u);  // (actor, 0, party slot): state, flags, parameter blocks (0x64E1C0)
constexpr uint32_t kActorClean = TOA_A(0x668830u);  // (actor): the battle end's clean-up of one actor
constexpr uint32_t kActorBones = TOA_A(0x6678F0u);  // (actor): after the binding (0x64E1C0)
constexpr uint32_t kMotionObject = TOA_A(0x68A950u); // (actor, actor+0x2800, A.h[0x264+2i], 0, t0 = *0x5D6AB8; f12, f13)
constexpr uint32_t kFirstMotion = TOA_A(0x660420u); // (actor, motion, flags, 0; f12 speed, f13 blend): starts a motion
constexpr uint32_t kActorHome = TOA_A(0x665B20u);   // (out, actor): three floats for actor+0x2824
constexpr uint32_t kPart = TOA_A(0x68EC80u);        // (model instance, part, 0)
constexpr uint32_t kSetupWord = TOA_A(0x5D6AB8u);   // gp-0x6A38: the four bytes 0x64E1C0 passes as t0
constexpr uint32_t kNameTable = TOA_A(0x6C2030u); // [7 characters][11 costumes] of "btl/btl_xxxnn.slz"
// Main executable.
constexpr uint32_t kInstanceDestroy = TOA_A(0x20B5F0u); // (instance): a model instance (zeroes its 0x110 bytes)
constexpr uint32_t kAnimDestroy = TOA_A(0x20F330u);     // (animation)
constexpr uint32_t kClumpDestroy = TOA_A(0x20C9C0u);    // (model): a model read from a stream (Anise's doll)
constexpr uint32_t kFaceReset = TOA_A(0x208730u);    // (actor + 0x2C8): applies the picture animations to the materials
constexpr uint32_t kClumpLoad = TOA_A(0x20CB00u);       // (model, {pointer, size})
constexpr uint32_t kAnimLoad = TOA_A(0x20F420u);        // (animation, {pointer, size})
constexpr uint32_t kUnload = TOA_A(0x296600u);         // (registry object): marks it pending and drops what it holds
constexpr uint32_t kUnloadReturn = TOA_A(0x1178C4u);   // its call in 0x117800, the battle's start, per character (s3 = id)
constexpr uint32_t kMalloc = TOA_A(0x32AAB0u);
constexpr uint32_t kFree = TOA_A(0x32AA70u);
// Data.
constexpr uint32_t kGamePtr = TOA_A(0x5D7808u);   // G, the game data
constexpr uint32_t kBattlePtr = TOA_A(0x5D86E0u); // B, the battle state block
constexpr uint32_t kHeapTable = TOA_A(0x5D8010u); // 12 bytes a heap: +4 free list (block: +4 next, +8 size)
constexpr uint32_t kHeapIndex = TOA_A(0x5D68ACu); // the heap malloc uses

constexpr uint32_t kHeapMargin = 256u * 1024u; // left free for the battle's own effects
constexpr uint32_t kFightState = 6u;
constexpr uint32_t kActors = 0x99070u, kActorSize = 0x2D10u, kModelSlots = 0xBB4A0u, kModelSlotSize = 0xA38u;
constexpr uint32_t kAnimCount = 0xA34u, kAnims = 0x34u, kAnimSize = 0x20u;
constexpr uint32_t kLineUp = 0x661u, kRecords = 0x690u, kRecordSize = 0x350u;
constexpr uint32_t kAnise = 4u, kGuy = 5u;
constexpr uint32_t kWeapons = 0xC3BC0u;       // W: +0x18 + set*0x50 parameters, +0x1F8 + set*0x64 sets (+0x60 count)
constexpr uint32_t kActorWeapon = 0x4E0u, kActorWeaponSize = 0x278u; // +0xC + j*0x110 instances, +0x22C count
constexpr uint32_t kWeaponBase = 0xBEu;       // weapon id of piece 0 of btl_wep.bin
constexpr uint32_t kWeaponTable = 12u;        // sub-file of the battle's common archive (*(B+0x6C)): btl_wep.bin's offsets

uint8_t *g_rdram = nullptr;

// TOA_SWAP_CHECK=1 (diagnosis): the main executable's read-only data (0x570000..0x580000, switch tables) copied when a swap starts and compared
// after each of its calls; the first changed words are named with the call.
constexpr uint32_t kCheckFrom = 0x570000u, kCheckTo = 0x580000u;
std::vector<uint8_t> g_check;
uint32_t g_checkFrames = 0u; // frames still compared after a swap
bool checking()
{
    static const bool on = [] { const char *v = std::getenv("TOA_SWAP_CHECK"); return v && *v == '1'; }();
    return on;
}
void checkAfter(size_t step, uint32_t address)
{
    if (g_check.empty())
        return;
    int shown = 0;
    for (uint32_t a = kCheckFrom; a < kCheckTo; a += 4u)
    {
        uint32_t was = 0u, now = 0u;
        std::memcpy(&was, &g_check[a - kCheckFrom], 4u);
        std::memcpy(&now, g_rdram + a, 4u);
        static std::unordered_map<uint32_t, int> seen; // an address reported once (game variables change often)
        if (was != now && shown < 6 && seen[a]++ == 0 && ++shown)
            std::fprintf(stderr, "[swap-check] call %zu (0x%x) changed 0x%x: %08x -> %08x\n", step, address, a, was, now);
    }
    std::memcpy(g_check.data(), g_rdram + kCheckFrom, g_check.size());
}
PS2Runtime::RecompiledFunction g_frame = nullptr, g_unload = nullptr;
std::unordered_map<uint32_t, PS2Runtime::RecompiledFunction> g_main;

uint32_t r32(uint32_t a)
{
    uint32_t v = 0u;
    a &= PS2_RAM_MASK;
    if (a <= PS2_RAM_SIZE - 4u)
        std::memcpy(&v, g_rdram + a, 4u);
    return v;
}
uint8_t r8(uint32_t a) { return g_rdram[a & PS2_RAM_MASK]; }
void w32(uint32_t a, uint32_t v)
{
    a &= PS2_RAM_MASK;
    if (a <= PS2_RAM_SIZE - 4u)
        std::memcpy(g_rdram + a, &v, 4u);
}
void w8(uint32_t a, uint8_t v) { g_rdram[a & PS2_RAM_MASK] = v; }

PS2Runtime::RecompiledFunction btl(uint32_t address)
{
    const uint32_t base = g_ps2RecompiledFunctionTableBase_btl, end = g_ps2RecompiledFunctionTableEnd_btl;
    if (address < base || address >= end || (address & 3u) != 0u)
        return nullptr;
    return g_ps2RecompiledFunctionTable_btl[(address - base) >> 2];
}

// ---- The disc: TO7BTL.CVM holds an ISO 9660 volume; the battle files are in its root.
bool cvmFile(const std::string &name, std::vector<uint8_t> &out, uint32_t offset = 0u, uint32_t length = 0u)
{
    static uint64_t volume = 0u; // byte offset of the inner volume in the image
    static std::unordered_map<std::string, std::pair<uint64_t, uint32_t>> files;
    PS2CdImage &image = PS2CdImage::instance();
    if (files.empty())
    {
        PS2CdImage::Entry cvm;
        if (!image.ensureOpenFromIoPaths() || !image.find("cdrom0:\\TO7BTL.CVM;1", cvm) || cvm.directory)
            return false;
        const uint64_t start = uint64_t{cvm.lba} * PS2CdImage::kSectorSize;
        std::vector<uint8_t> head(0x20000u);
        if (!image.read(start, head.data(), head.size()))
            return false;
        static const uint8_t kId[6] = {1, 'C', 'D', '0', '0', '1'};
        size_t at = 0u;
        for (; at + 6u <= head.size() && std::memcmp(&head[at], kId, 6u) != 0; ++at)
        {
        }
        if (at + 6u > head.size() || at < 16u * PS2CdImage::kSectorSize)
            return false;
        volume = start + at - 16u * PS2CdImage::kSectorSize;
        const uint8_t *pvd = &head[at];
        uint32_t rootLba = 0u, rootSize = 0u;
        std::memcpy(&rootLba, pvd + 156 + 2, 4u);
        std::memcpy(&rootSize, pvd + 156 + 10, 4u);
        std::vector<uint8_t> dir(rootSize);
        if (!image.read(volume + uint64_t{rootLba} * PS2CdImage::kSectorSize, dir.data(), dir.size()))
            return false;
        for (size_t o = 0u; o < dir.size();)
        {
            const uint8_t length = dir[o];
            if (length == 0u)
            {
                o = (o / PS2CdImage::kSectorSize + 1u) * PS2CdImage::kSectorSize;
                continue;
            }
            uint32_t lba = 0u, size = 0u;
            std::memcpy(&lba, &dir[o + 2], 4u);
            std::memcpy(&size, &dir[o + 10], 4u);
            std::string file(reinterpret_cast<const char *>(&dir[o + 33]), dir[o + 32]);
            file = file.substr(0, file.find(';'));
            if ((dir[o + 25] & 2u) == 0u)
                files[file] = {volume + uint64_t{lba} * PS2CdImage::kSectorSize, size};
            o += length;
        }
    }
    const auto it = files.find(name);
    if (it == files.end() || offset > it->second.second)
        return false;
    out.resize(length ? std::min<uint64_t>(length, it->second.second - offset) : it->second.second - offset);
    return image.read(it->second.first + offset, out.data(), out.size());
}

// The Tales SLZ container: u8 type (0 stored, 1 LZSS, 3 LZSS and runs), u32 packed size, u32 unpacked size.
bool unslz(const std::vector<uint8_t> &in, std::vector<uint8_t> &out)
{
    if (in.size() < 9u)
        return false;
    const uint8_t type = in[0];
    uint32_t packed = 0u, size = 0u;
    std::memcpy(&packed, &in[1], 4u);
    std::memcpy(&size, &in[5], 4u);
    size_t s = 9u;
    const size_t e = std::min<size_t>(in.size(), s + packed);
    out.clear();
    out.reserve(size);
    if (type == 0u)
    {
        if (in.size() < 9u + size)
            return false;
        out.assign(in.begin() + 9, in.begin() + 9 + size);
        return true;
    }
    if (type != 1u && type != 3u)
        return false;
    // The window the game's decoders start from (0x335560, 0x3351E0), not zeros: 256 runs of n,0,n,0,n,0,n,0, then 256 runs
    // of n,FF,n,FF,n,FF,n. With zeros a few bytes come out wrong: the frame count of Luke's first animation was 0.
    std::array<uint8_t, 4096> ring{};
    for (uint32_t n = 0, p = 0; n < 512u; ++n)
        for (uint32_t k = 0; k < (n < 256u ? 8u : 7u); ++k)
            ring[p++] = (k & 1u) == 0u ? static_cast<uint8_t>(n) : n < 256u ? 0u : 0xFFu;
    uint32_t w = type == 1u ? 0xFEEu : 0xFEFu, flags = 0u;
    auto put = [&](uint8_t v) {
        out.push_back(v);
        ring[w] = v;
        w = (w + 1u) & 4095u;
    };
    while (out.size() < size && s < e)
    {
        flags >>= 1;
        if (!(flags & 0x100u))
            flags = in[s++] | 0xFF00u;
        if (flags & 1u)
        {
            if (s >= e)
                break;
            put(in[s++]);
            continue;
        }
        if (s + 1u >= e)
            break;
        const uint8_t a = in[s], b = in[s + 1];
        s += 2u;
        const uint32_t p = a | ((b & 0xF0u) << 4);
        uint32_t n = (b & 15u) + 3u;
        if (type == 3u && (b & 15u) == 15u)
        {
            uint8_t v = a;
            if ((b >> 4) == 0u)
            {
                n = a + 19u;
                v = s < e ? in[s++] : 0u;
            }
            else
                n = (b >> 4) + 3u;
            for (uint32_t i = 0; i < n; ++i)
                put(v);
        }
        else
            for (uint32_t i = 0; i < n; ++i)
                put(ring[(p + i) & 4095u]);
    }
    out.resize(size);
    return true;
}

uint32_t largestFreeBlock(uint32_t *total = nullptr)
{
    const uint32_t heap = r32(kHeapTable) + 12u * r32(kHeapIndex);
    uint32_t best = 0u, sum = 0u, n = 0u;
    for (uint32_t p = r32(heap + 4u); p != 0u && n < 100000u; p = r32(p + 4u), ++n)
    {
        best = std::max(best, r32(p + 8u));
        sum += r32(p + 8u);
    }
    if (total)
        *total = sum;
    return best;
}

// ---- The swap: guest calls one after another; one may be interrupted, and then it comes back through kFrame.
using Args = std::array<uint32_t, 5>; // a0..a3, t0

struct Call
{
    uint32_t address;
    bool overlay;
    std::function<Args()> args;
    std::function<bool(uint32_t)> after; // false stops the swap
    std::function<bool()> when = nullptr; // false skips the call (decided when it comes)
    bool floats = false;                  // f12, f13 as below
    float f12 = 0.0f, f13 = 0.0f;
};

struct Swap
{
    bool active = false;
    size_t step = 0u;
    std::vector<Call> calls;
    std::array<uint32_t, 5> saved{}; // a0..a3, ra of the frame call
    uint32_t buffer = 0u;
    uint32_t object = 0u; // the registry's object for the newcomer
    std::vector<uint8_t> data; // the character's file, then (16-aligned) the weapon piece
    std::string what;
} g_swap;

bool plan(uint32_t slot, uint32_t id, std::string &why)
{
    const uint32_t B = r32(kBattlePtr), G = r32(kGamePtr);
    if (B == 0u || G == 0u || r32(B + 0x68u) != kFightState)
        return why = "not in a fight", false;
    const uint32_t members = r8(B + 0x2290u);
    if (slot >= members || id < 1u || id > 7u)
        return why = "bad slot or id", false;
    for (uint32_t i = 0; i < members; ++i)
        if (r8(G + kLineUp + i) == id)
            return why = "that character is already in the party", false;
    const uint32_t actor = B + kActors + r8(B + 0x2292u + slot) * kActorSize;
    const uint32_t modelSlot = (r8(actor + 0x249u) >> 3) & 7u;
    const uint32_t blk = B + kModelSlots + modelSlot * kModelSlotSize;
    const uint32_t record = G + kRecords + (id - 1u) * kRecordSize;
    const uint32_t costume = r8(record + 0x11u) & 0x7Fu;
    const uint32_t namePtr = r32(kNameTable + ((id - 1u) * 11u + costume) * 4u);
    std::string name;
    for (uint32_t a = namePtr; a != 0u && r8(a) != 0u && name.size() < 64u; ++a)
        name += static_cast<char>(std::toupper(r8(a)));
    name = name.substr(name.find_last_of('/') + 1u);
    std::vector<uint8_t> packed;
    if (name.empty() || !cvmFile(name, packed) || !unslz(packed, g_swap.data) || g_swap.data.size() < 16u)
        return why = "cannot read " + (name.empty() ? std::string("the file name") : name), false;
    const std::vector<uint8_t> &d = g_swap.data;
    auto entry = [&](uint32_t i) {
        uint32_t v = 0u;
        if (4u * i + 4u <= d.size())
            std::memcpy(&v, &d[4u * i], 4u);
        return v;
    };
    const uint32_t count = entry(0);
    if (count < 2u || count - 2u > (kAnimCount - kAnims) / kAnimSize || 4u * (count + 1u) > d.size())
        return why = name + ": bad archive", false;
    const uint32_t size = static_cast<uint32_t>(d.size());
    for (uint32_t i = 2u; i < count; ++i) // an animation without frames sends the game writing from address 0 up
    {
        const uint32_t at = entry(i);
        uint32_t frames = 0u;
        if (at != 0u && at + 0x18u <= size)
            std::memcpy(&frames, &d[at + 0x14u], 4u);
        if (at != 0u && frames == 0u)
            return why = name + ": animation " + std::to_string(i - 2u) + " has no frames", false;
    }
    // The weapon: the piece of btl_wep.bin for the record's equipped weapon (+0x88), as 0x6A1790 picks it (without its
    // costume cases), unpacked after the character's file.
    const uint32_t common = r32(B + 0x6Cu);
    const uint32_t table = common + r32(common + 4u + 4u * kWeaponTable);
    const uint32_t weaponId = r8(record + 0x88u) | (r8(record + 0x89u) << 8);
    uint32_t weaponOffset = 0u;
    if (weaponId >= kWeaponBase && weaponId - kWeaponBase < 0x200u)
    {
        const uint32_t piece = weaponId - kWeaponBase;
        const uint32_t from = r32(table + 4u * piece), to = r32(table + 4u * piece + 4u);
        std::vector<uint8_t> wpacked, wdata;
        if (to > from && to - from < 0x100000u && cvmFile("BTL_WEP.BIN", wpacked, from, to - from) && unslz(wpacked, wdata) && wdata.size() >= 8u)
        {
            weaponOffset = (size + 15u) & ~15u;
            g_swap.data.resize(weaponOffset);
            g_swap.data.insert(g_swap.data.end(), wdata.begin(), wdata.end());
        }
    }
    if (weaponOffset == 0u)
        std::fprintf(stderr, "[swap] weapon %u of character %u not read: the weapon stays as it is\n", weaponId, id);
    const uint32_t total = static_cast<uint32_t>(g_swap.data.size());
    auto next = [=](uint32_t i) { // the end of entry i: the next nonzero offset, else the file's end
        for (uint32_t j = i + 1u; j <= count; ++j)
            if (entry(j) != 0u)
                return entry(j);
        return size;
    };
    // The entries go through the guest's memory one at a time, in a block as large as the largest of them: a block for the
    // whole file (800 KB for Anise) was refused after some thirty swaps, the free heap being the same but in smaller pieces.
    uint32_t piece = total - weaponOffset; // the weapon (or, without one, the whole: never smaller than an entry)
    for (uint32_t i = 1u; i < count; ++i)
        if (entry(i) != 0u && entry(i) < size)
            piece = std::max(piece, next(i) - entry(i));
    uint32_t heapFree = 0u;
    const uint32_t largest = largestFreeBlock(&heapFree);
    const uint32_t need = piece + size / 3u * 4u + kHeapMargin; // the objects take about 1.3 times the file
    if (largest < piece + 0x40u || heapFree < need)
        return why = "not enough heap (" + std::to_string(heapFree / 1024u) + " KB free, " + std::to_string(need / 1024u) + " KB needed; largest block " +
                     std::to_string(largest / 1024u) + " KB, " + std::to_string(piece / 1024u) + " KB needed)", false;

    const uint32_t oldId = r8(actor + 0x24Cu);
    g_swap.what = "slot " + std::to_string(slot) + " " + std::to_string(oldId) + " -> " + std::to_string(id) + " (" + name + ")";
    std::vector<Call> &c = g_swap.calls;
    c.clear();
    auto none = [](uint32_t) { return true; };
    const uint32_t W = B + kWeapons;
    auto set = [=](uint32_t n) { return W + 0x1F8u + n * 0x64u; };
    auto parameters = [=](uint32_t n) { return W + 0x18u + n * 0x50u; };
    auto u16 = [](uint32_t a) { return static_cast<uint32_t>(r8(a) | (r8(a + 1u) << 8)); };

    // 1. Destroy, as the battle's end does (0x69D6E0): the face back to its first pictures (0x6601F0, 0x208730: the model's
    //    materials are shared), then the game's own clean-up of the actor (0x668830: its motion objects, 0x666150, the chain at +0x2D0, the
    //    model instance, its weapons, the block at +0x20), then the model slot's animations and model, and the slot's weapon set.
    c.push_back({kMotionSet, true, [=] { return Args{actor, 0, 0, 0, 0}; }, none});
    c.push_back({kFaceReset, false, [=] { return Args{actor + 0x2C8u, 0, 0, 0, 0}; }, none});
    c.push_back({kActorClean, true, [=] { return Args{actor, 0, 0, 0, 0}; }, none});
    const uint32_t oldAnims = r32(blk + kAnimCount);
    for (uint32_t i = 0; i < oldAnims && i < 80u; ++i)
        c.push_back({kAnimDestroy, false, [=] { return Args{blk + kAnims + i * kAnimSize, 0, 0, 0, 0}; }, none});
    c.push_back({kClumpDestroy, false, [=] { return Args{blk + 4u, 0, 0, 0, 0}; },
                 [=](uint32_t) {
                     std::memset(g_rdram + ((blk + kAnims) & PS2_RAM_MASK), 0, kAnimCount - kAnims);
                     w32(blk + kAnimCount, 0u);
                     w32(blk, 0u);
                     return true;
                 }});
    if (weaponOffset != 0u)
        c.push_back({kWeaponFree, true, [=] { return Args{set(slot), 0, 0, 0, 0}; }, none});

    // 2. Load, through one heap block (its last 32 bytes: the {pointer, size} argument, then 0x665B20's three floats).
    const uint32_t argOffset = (piece + 15u) & ~15u;
    c.push_back({kMalloc, false, [=] { return Args{argOffset + 32u, 0, 0, 0, 0}; },
                 [=](uint32_t block) {
                     if (block == 0u)
                         return false;
                     g_swap.buffer = block;
                     return true;
                 }});
    auto arg = [=](uint32_t start, uint32_t end) {
        std::memcpy(g_rdram + (g_swap.buffer & PS2_RAM_MASK), &g_swap.data[start], end - start);
        w32(g_swap.buffer + argOffset, g_swap.buffer);
        w32(g_swap.buffer + argOffset + 4u, end - start);
        return g_swap.buffer + argOffset;
    };
    // The model: Anise's doll from the file, the others from the resource registry (loaded there if the battle had dropped it).
    if (id == kAnise)
        c.push_back({kClumpLoad, false, [=] { return Args{blk + 4u, arg(entry(1), next(1)), 0, 0, 0}; },
                     [=](uint32_t) { return w32(blk, blk + 4u), true; }});
    else
    {
        c.push_back({kRegistry, true, [=] { return Args{id, 0, 0, 0, 0}; },
                     [](uint32_t object) { return (g_swap.object = object) != 0u; }});
        c.push_back({kVectorAt, true, [] { return Args{g_swap.object + 4u, 0, 0, 0, 0}; },
                     [=](uint32_t element) { return element != 0u && (w32(blk, r32(element + 4u)), r32(blk) != 0u); }});
    }
    // The animations: entries 2.. of the archive.
    for (uint32_t i = 0; i + 2u < count; ++i)
    {
        const uint32_t start = entry(i + 2u);
        if (start == 0u || start >= size)
            continue;
        c.push_back({kAnimLoad, false, [=] { return Args{blk + kAnims + i * kAnimSize, arg(start, next(i + 2u)), 0, 0, 0}; }, none});
    }
    if (weaponOffset != 0u)
        c.push_back({kWeaponLoad, true, [=] {
                         std::memcpy(g_rdram + (g_swap.buffer & PS2_RAM_MASK), &g_swap.data[weaponOffset], total - weaponOffset);
                         return Args{g_swap.buffer, set(slot), parameters(slot), 0, 0};
                     }, none});
    // The line-up: the newcomer takes the slot; the one leaving takes the newcomer's reserve place.
    // The actor's state (action, flags, parameter blocks) is reset as at the battle's start, so that nothing of the one
    // leaving (an action or sound number of its own) is read in the newcomer's tables.
    c.push_back({kActorReset, true, [=] { return Args{actor, 0, slot, 0, 0}; }, none});
    c.push_back({kBind, true,
                 [=] {
                     w32(blk + kAnimCount, count - 2u);
                     for (uint32_t r = 4u; r < 8u; ++r)
                         if (r8(G + kLineUp + r) == id)
                             w8(G + kLineUp + r, static_cast<uint8_t>(oldId));
                     w8(G + kLineUp + slot, static_cast<uint8_t>(id));
                     w8(actor + 0x24Cu, static_cast<uint8_t>(id));
                     return Args{actor, modelSlot, id, 0, 0};
                 },
                 none});

    // 3. Set up again, in 0x64E1C0's order for a party member (its position, state and target are kept).
    c.push_back({kActorBones, true, [=] { return Args{actor, 0, 0, 0, 0}; }, none});
    const float reach = (id == kAnise || id == kGuy) ? 85.0f : 75.0f;
    for (uint32_t i = 0; i < 16u; ++i)
        c.push_back({kMotionObject, true, [=] { return Args{actor, actor + 0x2800u, u16(actor + 0x264u + 2u * i), 0u, r32(kSetupWord)}; },
                     [=](uint32_t object) { return w32(actor + 0x254u + 4u * i, object), true; },
                     [=] { return i < u16(actor + 0x26Cu); }, true, reach, 75.0f});
    c.push_back({kFirstMotion, true, [=] { return Args{actor, 0, 1u, 0, 0}; }, none, nullptr, true, 1.0f, 0.0f});
    c.push_back({kActorHome, true, [=] { return Args{g_swap.buffer + argOffset + 16u, actor, 0, 0, 0}; },
                 [=](uint32_t) {
                     for (uint32_t k = 0; k < 3u; ++k)
                         w32(actor + 0x2824u + 4u * k, r32(g_swap.buffer + argOffset + 16u + 4u * k));
                     return true;
                 }});
    if (weaponOffset != 0u)
        for (uint32_t i = 0; i < 2u; ++i)
        {
            // One weapon per entry of the parameters' +0x118; a second one in set 4 (Anise) or 5 (Guy).
            const uint32_t n = i == 0u ? slot : id == kAnise ? 4u : id == kGuy ? 5u : slot;
            const uint32_t weapon = actor + kActorWeapon + i * kActorWeaponSize;
            auto wanted = [=] { return i < u16(r32(actor + 0x30u) + 0x118u) && r32(set(n) + 0x60u) > 0u; };
            c.push_back({kWeaponCreate, true, [=] { return Args{weapon, set(n), parameters(n), 0, 0}; }, none, wanted});
            c.push_back({kWeaponAttach, true, [=] { return Args{actor, weapon, i, r8(actor + 0x2504u + i), 1u}; },
                         [=](uint32_t) { return w8(actor + i * kActorWeaponSize + 0x710u, 1u), true; }, wanted});
        }
    c.push_back({kAiSetup, true, [=] { return Args{actor, 0, 0, 0, 0}; }, none});
    c.push_back({kMotionSet, true, [=] { return Args{actor, 0, 0, 0, 0}; }, none});
    c.push_back({kArteSetup, true,
                 [=] {
                     w32(actor + 0x3Cu, actor);
                     w32(actor + 0x28u, record);
                     return Args{actor, 0, 0, 0, 0};
                 },
                 none});
    // The parts each character shows or hides (0x68EC80 on the model instance).
    std::vector<std::pair<uint32_t, uint32_t>> parts;
    if (id == 1u)
        parts = {{0x270u, 0x10C5u}};
    else if (id == 6u)
        parts = {{0x270u, 0x1043u}};
    else if (id == 7u)
        parts = {{0x270u, 0x1156u}};
    else if (id == kGuy)
        parts = {{0x270u, 0x1317u}, {0x270u, 0x1318u}, {0x764u, 0x136Eu}};
    for (const auto &[at, part] : parts)
        c.push_back({kPart, true, [=] { return Args{actor + at, part, 0, 0, 0}; }, none});
    c.push_back({kRefresh, true, [=] { return Args{actor, 0, 0, 0, 0}; }, none});
    c.push_back({kFree, false, [] { return Args{g_swap.buffer, 0, 0, 0, 0}; }, [](uint32_t) { return g_swap.buffer = 0u, true; }});
    return true;
}

struct Pending
{
    uint32_t slot = 0u, id = 0u, frames = 0u, actor = 0u;
} g_pending;
constexpr uint32_t kHideFrames = 45u; // battle frames between hiding the member leaving and the swap

void write16(uint32_t a, uint16_t v)
{
    a &= PS2_RAM_MASK;
    if (a <= PS2_RAM_SIZE - 2u)
        std::memcpy(g_rdram + a, &v, 2u);
}

// As 0x6B6A90 shows a member again: +0x246 bits 0 and 1 cleared, timer +0x2578 = 1.
void show(uint32_t actor)
{
    if (actor == 0u)
        return;
    w8(actor + 0x246u, static_cast<uint8_t>(r8(actor + 0x246u) & ~3u));
    write16(actor + 0x2578u, 1u);
}

void frame(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    g_rdram = rdram;
    if (ctx->pc != kFrame)
    {
        g_frame(rdram, ctx, runtime);
        return;
    }
    Swap &s = g_swap;
    if (!s.active && g_checkFrames > 0u && --g_checkFrames > 0u)
        checkAfter(1200u - g_checkFrames, 0u); // after the swap: call number = frames since, address 0
    else if (!s.active && g_checkFrames == 0u)
        g_check.clear();
    if (!s.active)
    {
        // A swap is asked: the member leaving is hidden first, as 0x6B6A90 hides one (actor +0x246 bits 0 and 1, timer
        // +0x2578 = 0), so that its artes and effects end before its objects go; the swap runs kHideFrames later.
        std::string command;
        while (g_pending.frames == 0u && ps2x::savestate::takeHostCommand(command))
        {
            std::istringstream in(command);
            std::string verb;
            unsigned slot = 9u, id = 0u;
            in >> verb >> slot >> id;
            if (verb != "swap")
                continue;
            const uint32_t B = r32(kBattlePtr);
            if (B == 0u || r32(B + 0x68u) != kFightState || slot >= r8(B + 0x2290u))
            {
                std::fprintf(stderr, "[swap] '%s' refused: not in a fight or no such slot\n", command.c_str());
                continue;
            }
            const uint32_t actor = B + kActors + r8(B + 0x2292u + slot) * kActorSize;
            w8(actor + 0x246u, static_cast<uint8_t>(r8(actor + 0x246u) | 3u));
            write16(actor + 0x2578u, 0u);
            g_pending = {slot, id, kHideFrames, actor};
        }
        if (g_pending.frames > 0u && --g_pending.frames == 0u)
        {
            std::string why;
            const Pending p = g_pending;
            if (plan(p.slot, p.id, why))
            {
                s.active = true;
                ram_guard::arm(rdram, ctx);
                s.step = 0u;
                for (int r = 0; r < 4; ++r)
                    s.saved[r] = getRegU32(ctx, 4 + r);
                s.saved[4] = getRegU32(ctx, 31);
                if (checking())
                    g_check.assign(rdram + kCheckFrom, rdram + kCheckTo);
                std::fprintf(stderr, "[swap] %s: %zu calls, largest free block %u KB\n", s.what.c_str(), s.calls.size(),
                             largestFreeBlock() / 1024u);
            }
            else
            {
                std::fprintf(stderr, "[swap] 'swap %u %u' refused: %s\n", p.slot, p.id, why.c_str());
                show(p.actor);
            }
        }
    }
    else if (s.step < s.calls.size())
    {
        // Back from an interrupted call: its result is in v0.
        checkAfter(s.step, s.calls[s.step].address);
        if (!s.calls[s.step].after(getRegU32(ctx, 2)))
            s.step = s.calls.size() + 1u;
        else
            ++s.step;
    }
    while (s.active && s.step < s.calls.size())
    {
        const Call &call = s.calls[s.step];
        if (call.when && !call.when())
        {
            ++s.step;
            continue;
        }
        PS2Runtime::RecompiledFunction fn = call.overlay ? btl(call.address) : g_main[call.address];
        if (!fn)
        {
            std::fprintf(stderr, "[swap] no function at 0x%x\n", call.address);
            s.step = s.calls.size() + 1u;
            break;
        }
        const Args a = call.args();
        static const bool trace = [] { const char *v = std::getenv("TOA_SWAP_TRACE"); return v && *v == '1'; }();
        if (trace)
            std::fprintf(stderr, "[swap-trace] %zu: 0x%x(%x, %x, %x, %x, %x)\n", s.step, call.address, a[0], a[1], a[2], a[3], a[4]);
        for (int r = 0; r < 5; ++r)
            SET_GPR_U32(ctx, 4 + r, a[r]);
        if (call.floats)
        {
            ctx->f[12] = call.f12;
            ctx->f[13] = call.f13;
        }
        SET_GPR_U32(ctx, 31, kFrame);
        ctx->pc = call.address;
        fn(rdram, ctx, runtime);
        if (ctx->pc != kFrame)
            return; // interrupted: it comes back here through kFrame
        checkAfter(s.step, call.address);
        if (!call.after(getRegU32(ctx, 2)))
        {
            s.step = s.calls.size() + 1u;
            break;
        }
        ++s.step;
    }
    if (s.active)
    {
        uint32_t total = 0u;
        const uint32_t largest = largestFreeBlock(&total);
        std::fprintf(stderr, "[swap] %s: %s, heap free %u KB, largest block %u KB\n", s.what.c_str(),
                     s.step == s.calls.size() ? "done" : "STOPPED part way (the slot may be broken)", total / 1024u, largest / 1024u);
        s.active = false;
        s.calls.clear();
        show(g_pending.actor);
        g_checkFrames = g_check.empty() ? 0u : 1200u;
        for (int r = 0; r < 4; ++r)
            SET_GPR_U32(ctx, 4 + r, s.saved[r]);
        SET_GPR_U32(ctx, 31, s.saved[4]);
        ctx->pc = kFrame;
    }
    g_frame(rdram, ctx, runtime);
}

// The battle's start (0x117800) drops from the resource registry every character outside the party the map does not use.
// The reserves are kept, so that a swap finds their model loaded and never reads the disc in the middle of a fight.
void unload(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    g_rdram = rdram;
    if (ctx->pc == kUnload && getRegU32(ctx, 31) == kUnloadReturn)
    {
        const uint32_t G = r32(kGamePtr), id = getRegU32(ctx, 19); // s3
        for (uint32_t r = 4u; G != 0u && r < 8u; ++r)
            if (id != 0u && r8(G + kLineUp + r) == id)
            {
                setReturnU32(ctx, 0u);
                ctx->pc = kUnloadReturn;
                return;
            }
    }
    g_unload(rdram, ctx, runtime);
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

void install(PS2Runtime &runtime)
{
    for (uint32_t a : {kFaceReset, kInstanceDestroy, kAnimDestroy, kClumpDestroy, kClumpLoad, kAnimLoad, kMalloc, kFree})
        g_main[a] = runtime.lookupFunction(a);
    for (const auto &[a, fn] : g_main)
        if (!fn)
        {
            std::fprintf(stderr, "[swap] function 0x%x missing: reserve swap off\n", a);
            return;
        }
    g_unload = runtime.lookupFunction(kUnload);
    if (!g_unload || !runtime.replaceFunction(kUnload, &unload))
        std::fprintf(stderr, "[swap] could not keep the reserves loaded in battle (0x%x)\n", kUnload);
    if (!bind(kFrame, &frame, g_frame))
    {
        std::fprintf(stderr, "[swap] battle frame hook missing: reserve swap off\n");
        return;
    }
    std::fprintf(stderr, "[swap] on (pad FIFO \"!cmd swap SLOT ID\")\n");
}
#else
void install(PS2Runtime &) {}
#endif
} // namespace toa::reserve_swap
