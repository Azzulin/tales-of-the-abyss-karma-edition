#include "script_events.h"

#include <cstdio>
#include <cstring>

#include "ps2_runtime.h"
#include "ps2_runtime_macros.h"
#include "runtime/ee_hold.h"

namespace toa::script_events
{
namespace
{
std::vector<Events> g_events;

void append(std::vector<Instruction> &code, std::vector<Text> &texts, const Value &v)
{
    for (const Text &t : v.texts)
        texts.push_back({code.size() + t.at, t.text});
    code.insert(code.end(), v.code.begin(), v.code.end());
}
Value joined(std::initializer_list<Value> parts, Instruction last)
{
    Value out;
    for (const Value &v : parts)
        append(out.code, out.texts, v);
    out.code.push_back(last);
    return out;
}
} // namespace

Value::Value(double v)
{
    const float f = static_cast<float>(v);
    uint32_t bits;
    std::memcpy(&bits, &f, 4u);
    code = {{2u, 1u, bits, 3u}};
}
Value::Value(const char *text) : code{{2u, 2u, 0u, 0u}}, texts{{0u, text}} {}

Value variable(uint32_t number)
{
    Value v;
    v.code = {{0u, number, 1u, 0x22u}};
    return v;
}
Value command(uint32_t op, std::initializer_list<Value> arguments) { return joined(arguments, {op, static_cast<uint32_t>(arguments.size()), 0u, 0u}); }
Value library(uint32_t function, std::initializer_list<Value> arguments) { return joined(arguments, {0x10u, 0u, 0u, function * 40u}); }
Value same(const Value &a, const Value &b) { return joined({a, b}, {0xBu, 0x24u, 0u, 0u}); }
Value less(const Value &a, const Value &b) { return joined({a, b}, {0xBu, 0x26u, 0u, 0u}); }

void Function::run(const Value &v)
{
    append(code, texts, v);
    code.push_back({3u, 0u, 0u, 0u});
}
void Function::set(uint32_t variable, const Value &v)
{
    code.push_back({1u, variable, 1u, 0x22u});
    append(code, texts, v);
    code.push_back({4u, 0u, 0u, 0u});
    code.push_back({3u, 0u, 0u, 0u});
}
void Function::when(const Value &condition, const std::function<void()> &then)
{
    append(code, texts, condition);
    const size_t jump = code.size();
    code.push_back({0xEu, 0u, 0u, 0u}); // when false, to the end (an offset from the function's start)
    then();
    code[jump].c = static_cast<uint32_t>(code.size() * 16u);
}

void Function::include(const Function &other)
{
    const size_t base = code.size();
    for (const Text &t : other.texts)
        texts.push_back({base + t.at, t.text});
    for (Instruction i : other.code)
    {
        if (i.op == 0xDu || i.op == 0xEu || i.op == 0xFu) // jumps: an offset from the function's start
            i.c += static_cast<uint32_t>(base * sizeof(Instruction));
        code.push_back(i);
    }
}

void add(Events events) { g_events.push_back(std::move(events)); }

#if !(defined(TOA_REGION_JP) && TOA_REGION_JP)
namespace
{
constexpr uint32_t kTakeIn = TOA_A(0x22B510u); // (manager, scene, script): a map's script begins
constexpr uint32_t kLetGo = TOA_A(0x22AE90u);  // (manager): its functions in progress end, as the map goes away
constexpr uint32_t kMalloc = TOA_A(0x32AAB0u), kFree = TOA_A(0x32AA70u);
constexpr uint32_t kScriptOf = 0x6654u; // in the manager
// The script's header, offsets from its start: functions and their table (40 bytes each: +4 slots, +0xC arguments, +0x10 offset in the
// code, +0x14 instructions, +0x20 trigger, +0x24 id); code; texts. +0x18 is empty: our mark goes there.
constexpr uint32_t kMark = 0x18u, kCount = 0x28u, kTable = 0x30u, kCodeSize = 0x44u, kCode = 0x48u, kTextSize = 0x4Cu, kTexts = 0x50u;
constexpr uint32_t kFunctionSize = 40u, kMagic = 0x58414F54u; // "TOAX"

PS2Runtime::RecompiledFunction g_takeIn = nullptr, g_letGo = nullptr, g_malloc = nullptr, g_free = nullptr;
bool g_log = false;

uint32_t r32(const uint8_t *rdram, uint32_t a)
{
    uint32_t v;
    std::memcpy(&v, rdram + (a & PS2_RAM_MASK), 4u);
    return v;
}
bool pointer(uint32_t a) { return a >= 0x100000u && a < PS2_RAM_SIZE - 0x1000u; }

// A guest function that ends without waiting for anything, called from a hook; the registers it may change are put back.
bool call(PS2Runtime::RecompiledFunction fn, uint32_t address, uint32_t argument, uint32_t home, uint32_t &result, uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    const ps2x::EeHold hold;
    const R5900Context before = *ctx;
    SET_GPR_U32(ctx, 4, argument);
    SET_GPR_U32(ctx, 31, home);
    ctx->pc = address;
    fn(rdram, ctx, runtime);
    const bool done = ctx->pc == home;
    result = getRegU32(ctx, 2);
    for (int i = 1; i < 32; ++i)
        ctx->r[i] = before.r[i];
    ctx->hi = before.hi, ctx->lo = before.lo, ctx->hi1 = before.hi1, ctx->lo1 = before.lo1;
    ctx->pc = before.pc;
    return done;
}

// The script with the events behind it. Everything in it is an offset from its start, from the code's or from the texts', so
// what is added can lie after the end of all three; only the table of functions has to be in one piece, and moves.
std::vector<uint8_t> extended(const uint8_t *script, const Events &e)
{
    auto u32 = [&](uint32_t at) { return r32(script, at); }; // (small offsets: the mask does nothing)
    std::vector<uint8_t> out(script, script + u32(kTexts) + u32(kTextSize));
    auto align = [&] { out.resize((out.size() + 15u) & ~size_t{15u}); };
    auto put32 = [&](size_t at, uint32_t v) { std::memcpy(&out[at], &v, 4u); };
    align();
    struct Entry
    {
        uint32_t code, count;
    };
    auto write = [&](const Function &f) {
        std::vector<Instruction> code = f.code;
        for (const Text &t : f.texts)
        {
            code[t.at].b = static_cast<uint32_t>(out.size()) - u32(kTexts);
            out.insert(out.end(), t.text.begin(), t.text.end());
            out.push_back(0u);
        }
        code.push_back({2u, 1u, 0u, 2u});
        code.push_back({0xCu, 0u, 0u, 0u}); // return 0
        align();
        const Entry entry{static_cast<uint32_t>(out.size()) - u32(kCode), static_cast<uint32_t>(code.size())};
        const uint8_t *bytes = reinterpret_cast<const uint8_t *>(code.data());
        out.insert(out.end(), bytes, bytes + code.size() * sizeof(Instruction));
        return entry;
    };
    const Entry onEnter = write(e.onEnter);
    const Entry onLoop = e.looped != 0u ? write(e.onLoop) : Entry{};
    std::vector<Entry> entries;
    for (const Events::Triggered &t : e.triggered)
        entries.push_back(write(t.function));
    const uint32_t table = static_cast<uint32_t>(out.size()), count = u32(kCount);
    out.resize(table + (count + entries.size()) * kFunctionSize);
    std::memcpy(&out[table], script + u32(kTable), count * kFunctionSize);
    put32(table + e.entered * kFunctionSize + 0x10u, onEnter.code);
    put32(table + e.entered * kFunctionSize + 0x14u, onEnter.count);
    if (e.looped != 0u)
    {
        put32(table + e.looped * kFunctionSize + 0x10u, onLoop.code);
        put32(table + e.looped * kFunctionSize + 0x14u, onLoop.count);
    }
    for (size_t i = 0; i < entries.size(); ++i)
    {
        const size_t f = table + (count + i) * kFunctionSize;
        put32(f + 0x10u, entries[i].code);
        put32(f + 0x14u, entries[i].count);
        put32(f + 0x20u, e.triggered[i].trigger);
        put32(f + 0x24u, e.triggered[i].id);
    }
    put32(kTable, table);
    put32(kCount, count + static_cast<uint32_t>(entries.size()));
    put32(kMark, kMagic);
    align();
    return out;
}

const Events *eventsFor(const uint8_t *script)
{
    if (std::memcmp(script, "SB7 ", 4u) != 0)
        return nullptr;
    for (const Events &e : g_events)
        if (r32(script, kCount) == e.functions && r32(script, kCodeSize) == e.codeSize && r32(script, kTextSize) == e.textSize && e.entered < e.functions)
        {
            const uint8_t *f = script + r32(script, kTable) + e.entered * kFunctionSize;
            const uint8_t *loop = script + r32(script, kTable) + e.looped * kFunctionSize;
            if (r32(f, 0x14u) == 2u && (e.looped == 0u || (e.looped < e.functions && r32(loop, 0x14u) == 2u))) // "return 0"
                return &e;
            std::fprintf(stderr, "[events] %s: function %u is in use, nothing added\n", e.name.c_str(), e.entered);
        }
    return nullptr;
}

void takeIn(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    if (ctx->pc == kTakeIn)
        if (const uint32_t script = getRegU32(ctx, 6); pointer(script))
            if (const Events *e = eventsFor(rdram + (script & PS2_RAM_MASK)))
            {
                const std::vector<uint8_t> bytes = extended(rdram + (script & PS2_RAM_MASK), *e);
                uint32_t block = 0u;
                if (call(g_malloc, kMalloc, static_cast<uint32_t>(bytes.size()), kTakeIn, block, rdram, ctx, runtime) && pointer(block))
                {
                    std::memcpy(rdram + (block & PS2_RAM_MASK), bytes.data(), bytes.size());
                    SET_GPR_U32(ctx, 6, block);
                    std::fprintf(stderr, "[events] %s: %zu events added (script at 0x%x, %zu KB)\n", e->name.c_str(), e->triggered.size(), block, bytes.size() / 1024u);
                }
                else
                    std::fprintf(stderr, "[events] %s: no memory\n", e->name.c_str());
            }
    g_takeIn(rdram, ctx, runtime);
}

void letGo(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    if (ctx->pc == kLetGo)
    {
        // The original only ends what is in progress (it frees each function's own stack), so our copy can go right before it: a free
        // block keeps its contents until the next allocation, and none comes in between.
        const uint32_t manager = getRegU32(ctx, 4), script = pointer(manager) ? r32(rdram, manager + kScriptOf) : 0u;
        if (pointer(script) && std::memcmp(rdram + (script & PS2_RAM_MASK), "SB7 ", 4u) == 0 && r32(rdram, script + kMark) == kMagic)
        {
            uint32_t nothing = 0u;
            const uint32_t zero = 0u;
            std::memcpy(rdram + ((script + kMark) & PS2_RAM_MASK), &zero, 4u);
            call(g_free, kFree, script, kLetGo, nothing, rdram, ctx, runtime);
            if (g_log)
                std::fprintf(stderr, "[events] the copy at 0x%x is freed\n", script);
        }
    }
    g_letGo(rdram, ctx, runtime);
}
} // namespace

void install(PS2Runtime &runtime)
{
    if (g_events.empty())
        return;
    const char *log = std::getenv("TOA_EVENTS_LOG");
    g_log = log && *log == '1';
    g_takeIn = runtime.lookupFunction(kTakeIn);
    g_letGo = runtime.lookupFunction(kLetGo);
    g_malloc = runtime.lookupFunction(kMalloc);
    g_free = runtime.lookupFunction(kFree);
    const bool ok = g_takeIn && g_letGo && g_malloc && g_free && runtime.replaceFunction(kTakeIn, &takeIn) && runtime.replaceFunction(kLetGo, &letGo);
    std::fprintf(stderr, ok ? "[events] on: %zu maps have new events\n" : "[events] functions missing: off (%zu maps)\n", g_events.size());
}
#else
void install(PS2Runtime &) {}
#endif
} // namespace toa::script_events
