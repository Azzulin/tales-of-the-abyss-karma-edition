#include "dialogue_flow.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "cutscene_skip.h"
#include "feature_switch.h"
#include "ps2_runtime.h"
#include "ps2_runtime_macros.h"
#include "runtime/ps2_fast_forward.h"

namespace toa::dialogue_flow
{
namespace
{
std::atomic<Show> g_show{Show::None};
std::atomic<bool> g_auto{false};
std::atomic<unsigned> g_toggles{0u};
} // namespace

View view() noexcept
{
    return {g_show.load(std::memory_order_relaxed), g_auto.load(std::memory_order_relaxed), g_toggles.load(std::memory_order_relaxed)};
}

#if !(defined(TOA_REGION_JP) && TOA_REGION_JP)
namespace
{
using Clock = std::chrono::steady_clock;

constexpr uint32_t kGameFrame = 0x11A270u;   // once per game frame, in every mode
constexpr uint32_t kWindowStep = 0x2A37D0u;  // a window's own step (a0): what its state waits for
constexpr uint32_t kPageWait = 0x5D7C10u;    // fields a finished page stays; 0: until the button (all the game ever has)
constexpr uint32_t kPads = 0x5D8078u, kSys = 0x5D802Cu;
constexpr uint32_t kHeld = 0x38u, kPressed = 0x40u; // of the pad's words (port 0)
constexpr uint32_t kR2 = 0x2u, kCross = 0x40u, kSelect = 0x100u, kStart = 0x800u;
// The window: its state (1 opens, 2 writes, 3 the page is written, 4 closes, 5 closed), fields in it, the text, whether pages follow, whether it has a voice.
constexpr uint32_t kState = 0x3A0u, kTime = 0x3A4u, kText = 0x468u, kMore = 0x534u, kVoiced = 0x5E0u;
constexpr uint32_t kVoice = 0x11Cu; // g_Sys: the player of the lines' voices (an ADXT handle)

constexpr float kFastPage = 30.0f;      // R2: fields a page stays (a sixth of a second at three times the speed)
constexpr float kAfterVoice = 24.0f;    // after the last word
constexpr float kLeast = 45.0f;         // the shortest a page stays
constexpr float kPerLetter = 1.7f;      // about 35 letters a second, over the time the game took to write them
constexpr uint32_t kHold = 0x3FFFFFFFu; // not yet
constexpr auto kTap = std::chrono::milliseconds(500); // SELECT held longer is something else (with START: the quick menu)

PS2Runtime::RecompiledFunction g_frame = nullptr, g_step = nullptr;
bool g_log = false;

// EE thread
struct Line
{
    uint32_t window = 0u, text = 0u;
    uint8_t state = 0u;
    uint32_t page = 0u;
    bool spoke = false;    // its voice was heard
    float silent = 0.0f;   // fields in state 3 when it was last heard
    bool told = false;     // in the log
};
std::array<Line, 4> g_lines{};
size_t g_next = 0u;
bool g_talk = false, g_fast = false;
bool g_select = false;
Clock::time_point g_selectSince{};

uint32_t rd32(const uint8_t *rdram, uint32_t address)
{
    uint32_t v = 0u;
    address &= PS2_RAM_MASK;
    if (address <= PS2_RAM_SIZE - 4u)
        std::memcpy(&v, rdram + address, 4u);
    return v;
}
void wr32(uint8_t *rdram, uint32_t address, uint32_t v)
{
    address &= PS2_RAM_MASK;
    if (address <= PS2_RAM_SIZE - 4u)
        std::memcpy(rdram + address, &v, 4u);
}
uint8_t rd8(const uint8_t *rdram, uint32_t address) { return rdram[address & PS2_RAM_MASK]; }
float rdF(const uint8_t *rdram, uint32_t address)
{
    const uint32_t v = rd32(rdram, address);
    float f = 0.0f;
    std::memcpy(&f, &v, 4u);
    return f;
}

// What ADXT_GetStat (0x1EDBF0) answers, read without a call. The byte is 0 stopped, 1 and 2 getting ready, 3 playing, 4 playing what is decoded,
// 5 at its end (it stays there until the next line), 6 an error.
bool speaking(const uint8_t *rdram)
{
    const uint32_t sys = rd32(rdram, kSys), voice = sys ? rd32(rdram, sys + kVoice) : 0u;
    if (!voice || rd32(rdram, voice + 0x50u) == 0u)
        return false;
    const uint32_t object = rd32(rdram, voice + 8u), player = object ? rd32(rdram, object + 4u) : 0u;
    const uint8_t state = player ? rd8(rdram, player + 1u) : 0u;
    return state >= 1u && state <= 4u;
}

// Letters of one page: 0xC begins the next; the other codes under 0x20 carry bytes that are no letters (0x33DDC0 steps over them the same way).
uint32_t letters(const uint8_t *rdram, uint32_t text, uint32_t page)
{
    uint32_t n = 0u, at = 0u;
    for (uint32_t i = 0u; i < 2048u; ++i)
    {
        const uint8_t c = rd8(rdram, text + i);
        if (c == 0u)
            break;
        if (c == 0xCu)
        {
            if (at++ == page)
                break;
        }
        else if (c < 0x20u)
            i += c == 9u ? 4u : c == 1u ? 8u : c == 2u || c == 3u || c == 4u ? 1u : 0u;
        else if (at == page)
            ++n;
    }
    return n;
}

Line &lineOf(uint32_t window)
{
    for (Line &l : g_lines)
        if (l.window == window)
            return l;
    Line &l = g_lines[g_next++ % g_lines.size()];
    l = {};
    l.window = window;
    return l;
}

// How many fields this page may stay, 0 for as long as the player likes.
uint32_t pageWait(const uint8_t *rdram, uint32_t window)
{
    Line &l = lineOf(window);
    const uint8_t state = rd8(rdram, window + kState);
    const uint32_t text = rd32(rdram, window + kText);
    if (state < 2u || state > 3u || text != l.text)
        l = {window, text};
    if (l.state == 3u && state == 2u)
        ++l.page, l.silent = 0.0f;
    const bool arrived = state == 3u && l.state != 3u;
    l.state = state;
    const float t = rdF(rdram, window + kTime);
    const bool voiced = rd8(rdram, window + kVoiced) != 0u, now = voiced && speaking(rdram);
    if (now)
        l.spoke = true, l.silent = state == 3u ? t : 0.0f;
    if (state != 3u)
        return 0u;
    const bool more = rd32(rdram, window + kMore) != 0u;
    const float read = std::max(kLeast, 30.0f + kPerLetter * static_cast<float>(letters(rdram, text, l.page)));
    if (g_log && arrived)
        std::fprintf(stderr, "[dialogue] window %x page %u%s: %.0f fields to read, %s\n", window, l.page, more ? " (more)" : "", read,
                     now ? "speaking" : l.spoke ? "spoken" : voiced ? "a voice not heard" : "no voice");
    if (g_fast)
        return static_cast<uint32_t>(kFastPage);
    if (!g_auto.load(std::memory_order_relaxed))
        return 0u;
    if (l.spoke && !more)
    {
        const uint32_t until = now ? kHold : static_cast<uint32_t>(std::max(kLeast, l.silent + kAfterVoice));
        if (g_log && !now && !l.told)
            l.told = true, std::fprintf(stderr, "[dialogue] window %x: the voice ended %.0f fields after the text, the page goes at %u\n", window, l.silent, until);
        return until;
    }
    return static_cast<uint32_t>(read);
}

void step(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    if (ctx->pc != kWindowStep)
        return g_step(rdram, ctx, runtime);
    const uint32_t window = GPR_U32(ctx, 4), back = GPR_U32(ctx, 31);
    wr32(rdram, kPageWait, g_talk ? pageWait(rdram, window) : 0u);
    // Fast: a page is written at once, as with the button. The word is put back: nothing else sees a press.
    const uint32_t pad = rd32(rdram, kPads) & PS2_RAM_MASK, pressed = pad ? rd32(rdram, pad + kPressed) : 0u;
    const bool hurry = pad && g_talk && g_fast && rd8(rdram, window + kState) == 2u;
    if (hurry)
        wr32(rdram, pad + kPressed, pressed | kCross);
    g_step(rdram, ctx, runtime);
    if (hurry)
        wr32(rdram, pad + kPressed, pressed);
    if (ctx->pc == back) // else it goes on later, and reads the number then
        wr32(rdram, kPageWait, 0u);
}

void buttons(const uint8_t *rdram, bool scene)
{
    const uint32_t pad = rd32(rdram, kPads) & PS2_RAM_MASK;
    const uint32_t held = pad ? rd32(rdram, pad + kHeld) : 0u, pressed = pad ? rd32(rdram, pad + kPressed) : 0u;
    if (pressed & kSelect)
        g_select = scene, g_selectSince = Clock::now();
    if (held & kStart)
        g_select = false;
    if (g_select && !(held & kSelect))
    {
        g_select = false;
        if (scene && Clock::now() - g_selectSince < kTap)
        {
            const bool on = !g_auto.load(std::memory_order_relaxed);
            g_auto.store(on, std::memory_order_relaxed);
            g_toggles.fetch_add(1u, std::memory_order_relaxed);
            std::fprintf(stderr, "[dialogue] automatic lines %s\n", on ? "on" : "off");
        }
    }
    const bool fast = scene && (held & kR2) != 0u;
    if (fast != g_fast)
    {
        g_fast = fast;
        ps2x::ff::setScene(fast);
    }
}

void frame(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    if (ctx->pc == kGameFrame)
    {
        const cutscene_skip::Talk talk = cutscene_skip::talk(rdram);
        const bool scene = talk.scene && !cutscene_skip::skipping();
        g_talk = scene && talk.message;
        buttons(rdram, scene);
        g_show.store(!scene ? Show::None : g_fast ? Show::Fast : g_auto.load(std::memory_order_relaxed) ? Show::Auto : Show::None, std::memory_order_relaxed);
    }
    g_frame(rdram, ctx, runtime);
}
} // namespace

void install(PS2Runtime &runtime)
{
    if (!switchedOn("TOA_DIALOGUE"))
        return;
    const char *log = std::getenv("TOA_DIALOGUE_LOG"), *on = std::getenv("TOA_DIALOGUE_AUTO");
    g_log = log && *log == '1';
    g_auto.store(on && *on == '1', std::memory_order_relaxed);
    g_frame = runtime.lookupFunction(kGameFrame);
    g_step = runtime.lookupFunction(kWindowStep);
    if (!g_frame || !g_step || !runtime.replaceFunction(kWindowStep, &step))
    {
        std::fprintf(stderr, "[dialogue] hooks missing: lines wait for the button\n");
        return;
    }
    if (!runtime.replaceFunction(kGameFrame, &frame))
    {
        runtime.replaceFunction(kWindowStep, g_step);
        std::fprintf(stderr, "[dialogue] hooks missing: lines wait for the button\n");
        return;
    }
    std::fprintf(stderr, "[dialogue] SELECT in a scene: automatic lines (%s now); R2 held: faster\n", g_auto.load() ? "on" : "off");
}
#else
void install(PS2Runtime &) {}
#endif
} // namespace toa::dialogue_flow
