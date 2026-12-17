#include "reserve_swap.h"

#include <array>
#include <cctype>
#include <cstdint>
#include <cstdio>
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
constexpr uint32_t kNameTable = TOA_A(0x6C2030u); // [7 characters][11 costumes] of "btl/btl_xxxnn.slz"
// Main executable.
constexpr uint32_t kInstanceDestroy = TOA_A(0x20B5F0u); // (instance): a model instance (zeroes its 0x110 bytes)
constexpr uint32_t kAnimDestroy = TOA_A(0x20F330u);     // (animation)
constexpr uint32_t kClumpDestroy = TOA_A(0x20C9C0u);    // (model): a model read from a stream (Anise's doll)
constexpr uint32_t kClumpLoad = TOA_A(0x20CB00u);       // (model, {pointer, size})
constexpr uint32_t kAnimLoad = TOA_A(0x20F420u);        // (animation, {pointer, size})
constexpr uint32_t kMalloc = TOA_A(0x32AAB0u);
constexpr uint32_t kFree = TOA_A(0x32AA70u);
// Data.
constexpr uint32_t kGamePtr = TOA_A(0x5D7808u);   // G, the game data
constexpr uint32_t kBattlePtr = TOA_A(0x5D86E0u); // B, the battle state block
constexpr uint32_t kHeapTable = TOA_A(0x5D8010u); // 12 bytes a heap: +4 free list (block: +4 next, +8 size)
constexpr uint32_t kHeapIndex = TOA_A(0x5D68ACu); // the heap malloc uses

constexpr uint32_t kFightState = 6u;
constexpr uint32_t kActors = 0x99070u, kActorSize = 0x2D10u, kModelSlots = 0xBB4A0u, kModelSlotSize = 0xA38u;
constexpr uint32_t kAnimCount = 0xA34u, kAnims = 0x34u, kAnimSize = 0x20u;
constexpr uint32_t kLineUp = 0x661u, kRecords = 0x690u, kRecordSize = 0x350u;
constexpr uint32_t kAnise = 4u;

uint8_t *g_rdram = nullptr;
PS2Runtime::RecompiledFunction g_frame = nullptr;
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
bool cvmFile(const std::string &name, std::vector<uint8_t> &out)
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
    if (it == files.end())
        return false;
    out.resize(it->second.second);
    return image.read(it->second.first, out.data(), out.size());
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
    std::array<uint8_t, 4096> ring{};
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
struct Call
{
    uint32_t address;
    bool overlay;
    std::function<std::array<uint32_t, 4>()> args;
    std::function<bool(uint32_t)> after; // false stops the swap
};

struct Swap
{
    bool active = false;
    size_t step = 0u;
    std::vector<Call> calls;
    std::array<uint32_t, 5> saved{}; // a0..a3, ra of the frame call
    uint32_t buffer = 0u;
    uint32_t object = 0u; // the registry's object for the newcomer
    std::vector<uint8_t> data;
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
        if (i != slot && r8(G + kLineUp + i) == id)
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
    if (count < 2u || count > 80u || 4u * (count + 1u) > d.size())
        return why = name + ": bad archive", false;
    const uint32_t size = static_cast<uint32_t>(d.size());
    const uint32_t need = size + 0x40u + size / 3u * 4u; // the unpacked file, then its objects (about 1.3 times it)
    if (largestFreeBlock() < need)
        return why = "not enough heap (" + std::to_string(largestFreeBlock() / 1024u) + " KB free, " + std::to_string(need / 1024u) + " KB needed)", false;

    const uint32_t oldId = r8(actor + 0x24Cu);
    g_swap.what = "slot " + std::to_string(slot) + " " + std::to_string(oldId) + " -> " + std::to_string(id) + " (" + name + ")";
    std::vector<Call> &c = g_swap.calls;
    c.clear();
    auto none = [](uint32_t) { return true; };
    // Destroy what the slot holds.
    c.push_back({kInstanceDestroy, false, [=] { return std::array<uint32_t, 4>{actor + 0x270u, 0, 0, 0}; }, none});
    const uint32_t oldAnims = r32(blk + kAnimCount);
    for (uint32_t i = 0; i < oldAnims && i < 80u; ++i)
        c.push_back({kAnimDestroy, false, [=] { return std::array<uint32_t, 4>{blk + kAnims + i * kAnimSize, 0, 0, 0}; }, none});
    c.push_back({kClumpDestroy, false, [=] { return std::array<uint32_t, 4>{blk + 4u, 0, 0, 0}; },
                 [=](uint32_t) {
                     std::memset(g_rdram + ((blk + kAnims) & PS2_RAM_MASK), 0, kAnimCount - kAnims);
                     w32(blk + kAnimCount, 0u);
                     w32(blk, 0u);
                     return true;
                 }});
    // The file into one heap block; its last 16 bytes hold the {pointer, size} argument.
    const uint32_t argOffset = (size + 15u) & ~15u;
    c.push_back({kMalloc, false, [=] { return std::array<uint32_t, 4>{argOffset + 16u, 0, 0, 0}; },
                 [=](uint32_t block) {
                     if (block == 0u)
                         return false;
                     g_swap.buffer = block;
                     std::memcpy(g_rdram + (block & PS2_RAM_MASK), g_swap.data.data(), size);
                     return true;
                 }});
    auto arg = [=](uint32_t start, uint32_t end) {
        w32(g_swap.buffer + argOffset, g_swap.buffer + start);
        w32(g_swap.buffer + argOffset + 4u, end - start);
        return g_swap.buffer + argOffset;
    };
    auto next = [=](uint32_t i) { // the end of entry i: the next nonzero offset, else the file's end
        for (uint32_t j = i + 1u; j <= count; ++j)
            if (entry(j) != 0u)
                return entry(j);
        return size;
    };
    // The model: Anise's doll from the file, the others from the resource registry.
    if (id == kAnise)
        c.push_back({kClumpLoad, false, [=] { return std::array<uint32_t, 4>{blk + 4u, arg(entry(1), next(1)), 0, 0}; },
                     [=](uint32_t) { return w32(blk, blk + 4u), true; }});
    else
    {
        c.push_back({kRegistry, true, [=] { return std::array<uint32_t, 4>{id, 0, 0, 0}; },
                     [](uint32_t object) { return (g_swap.object = object) != 0u; }});
        c.push_back({kVectorAt, true, [] { return std::array<uint32_t, 4>{g_swap.object + 4u, 0, 0, 0}; },
                     [=](uint32_t element) { return element != 0u && (w32(blk, r32(element + 4u)), r32(blk) != 0u); }});
    }
    // The animations: entries 2.. of the archive.
    for (uint32_t i = 0; i + 2u <= count; ++i)
    {
        const uint32_t start = entry(i + 2u);
        if (start == 0u || start >= size)
            continue;
        c.push_back({kAnimLoad, false, [=] { return std::array<uint32_t, 4>{blk + kAnims + i * kAnimSize, arg(start, next(i + 2u)), 0, 0}; },
                     none});
    }
    c.push_back({kFree, false, [] { return std::array<uint32_t, 4>{g_swap.buffer, 0, 0, 0}; },
                 [=](uint32_t) {
                     g_swap.buffer = 0u;
                     w32(blk + kAnimCount, count - 2u);
                     // The line-up: the newcomer takes the slot; the one leaving takes the newcomer's reserve place.
                     for (uint32_t r = 4u; r < 8u; ++r)
                         if (r8(G + kLineUp + r) == id)
                             w8(G + kLineUp + r, static_cast<uint8_t>(oldId));
                     w8(G + kLineUp + slot, static_cast<uint8_t>(id));
                     w8(actor + 0x24Cu, static_cast<uint8_t>(id));
                     w32(actor + 0x28u, record);
                     return true;
                 }});
    c.push_back({kBind, true, [=] { return std::array<uint32_t, 4>{actor, modelSlot, id, 0}; }, none});
    c.push_back({kRefresh, true, [=] { return std::array<uint32_t, 4>{actor, 0, 0, 0}; }, none});
    return true;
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
    if (!s.active)
    {
        std::string command;
        while (ps2x::savestate::takeHostCommand(command))
        {
            std::istringstream in(command);
            std::string verb;
            unsigned slot = 9u, id = 0u;
            in >> verb >> slot >> id;
            if (verb != "swap")
                continue;
            std::string why;
            if (plan(slot, id, why))
            {
                s.active = true;
                s.step = 0u;
                for (int r = 0; r < 4; ++r)
                    s.saved[r] = getRegU32(ctx, 4 + r);
                s.saved[4] = getRegU32(ctx, 31);
                std::fprintf(stderr, "[swap] %s: %zu calls, largest free block %u KB\n", s.what.c_str(), s.calls.size(),
                             largestFreeBlock() / 1024u);
                break;
            }
            std::fprintf(stderr, "[swap] '%s' refused: %s\n", command.c_str(), why.c_str());
        }
    }
    else if (s.step < s.calls.size())
    {
        // Back from an interrupted call: its result is in v0.
        if (!s.calls[s.step].after(getRegU32(ctx, 2)))
            s.step = s.calls.size() + 1u;
        else
            ++s.step;
    }
    while (s.active && s.step < s.calls.size())
    {
        const Call &call = s.calls[s.step];
        PS2Runtime::RecompiledFunction fn = call.overlay ? btl(call.address) : g_main[call.address];
        if (!fn)
        {
            std::fprintf(stderr, "[swap] no function at 0x%x\n", call.address);
            s.step = s.calls.size() + 1u;
            break;
        }
        const std::array<uint32_t, 4> a = call.args();
        for (int r = 0; r < 4; ++r)
            SET_GPR_U32(ctx, 4 + r, a[r]);
        SET_GPR_U32(ctx, 31, kFrame);
        ctx->pc = call.address;
        fn(rdram, ctx, runtime);
        if (ctx->pc != kFrame)
            return; // interrupted: it comes back here through kFrame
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
        for (int r = 0; r < 4; ++r)
            SET_GPR_U32(ctx, 4 + r, s.saved[r]);
        SET_GPR_U32(ctx, 31, s.saved[4]);
        ctx->pc = kFrame;
    }
    g_frame(rdram, ctx, runtime);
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
    for (uint32_t a : {kInstanceDestroy, kAnimDestroy, kClumpDestroy, kClumpLoad, kAnimLoad, kMalloc, kFree})
        g_main[a] = runtime.lookupFunction(a);
    for (const auto &[a, fn] : g_main)
        if (!fn)
        {
            std::fprintf(stderr, "[swap] function 0x%x missing: reserve swap off\n", a);
            return;
        }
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
