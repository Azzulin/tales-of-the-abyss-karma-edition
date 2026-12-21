#include "music_deck.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <mutex>
#include <thread>
#include <vector>

#include "music_source.h"

namespace toa::music_deck
{
namespace
{
constexpr uint32_t kRate = 48000u, kAhead = kRate * 3u / 2u, kCut = 2400u, kIn = 14400u; // decoded ahead; the fade of a cut, of coming in
constexpr uint32_t kMost = 12288u; // frames one go can make: 4,096 and the last piece, 1,024 of a file at 8 kHz or more
constexpr uint32_t kOut = kRate * 5u; // the fade at the end of one that goes round

struct Deck
{
    // The decoder's thread alone.
    std::unique_ptr<music_source::Source> source;
    bool idle = false;
    Next now;
    uint32_t fade = 0u; // frames left of the fade at a track's end
    // Under g_mutex.
    std::vector<int16_t> ring = std::vector<int16_t>(kAhead * 2u);
    uint32_t read = 0u, held = 0u;
    uint32_t cut = 0u;       // frames of the old sound left, fading
    bool dirty = true;       // to be asked anew
    float gain = 0.0f;
    int volume = 100;
    struct Begin { uint32_t in; uint32_t tag; }; // a track that begins in so many frames
    std::vector<Begin> begins;
};
std::array<Deck, kDecks> g_decks;
std::mutex g_mutex;
std::condition_variable g_wake;
Ask g_ask = nullptr;
int g_heard = -1;
uint32_t g_begun = 0u, g_tag = 0u;

// Some more of a deck; false: nothing to do.
bool work(uint32_t index)
{
    Deck &d = g_decks[index];
    bool fresh = false;
    {
        const std::lock_guard<std::mutex> lock(g_mutex);
        if (d.dirty)
        {
            d.dirty = false, fresh = true;
            d.held = std::min(d.held, kCut), d.cut = d.held;
            d.begins.clear();
        }
        else if (d.idle || d.held + kMost > kAhead)
            return false;
    }
    auto begin = [&](bool again) {
        d.now = g_ask(index, again);
        d.fade = 0u;
        d.source.reset();
        for (int tries = 0; tries < 8 && !d.source && d.now.open; ++tries) // one that cannot be played is passed over
            if (d.source = d.now.open(); !d.source)
                std::fprintf(stderr, "[music] cannot play %s\n", d.now.name.c_str()), d.now = g_ask(index, true);
        d.idle = !d.source;
        if (d.source)
        {
            const std::lock_guard<std::mutex> lock(g_mutex);
            if (!d.dirty)
                d.begins.push_back({d.held, d.now.tag});
        }
        return d.source != nullptr;
    };
    if (fresh && !begin(false))
        return true;
    std::vector<int16_t> pcm;
    pcm.reserve(8192u);
    while (pcm.size() < 8192u - 64u)
    {
        const size_t before = pcm.size();
        if (d.now.rounds != 0u && d.fade == 0u && d.source->rounds() >= d.now.rounds)
        {
            d.fade = d.now.fades ? kOut : 1u;
            if (!d.now.fades)
                break;
        }
        if (!d.source->decode(pcm))
        {
            d.idle = true;
            std::fprintf(stderr, "[music] %s stopped: it could not be read\n", d.now.name.c_str());
            break;
        }
        if (d.fade != 0u)
        {
            for (size_t i = before; i < pcm.size(); i += 2u)
            {
                const float g = static_cast<float>(d.fade) / kOut;
                pcm[i] = static_cast<int16_t>(pcm[i] * g * g), pcm[i + 1u] = static_cast<int16_t>(pcm[i + 1u] * g * g);
                if (d.fade > 1u)
                    --d.fade;
            }
            if (d.fade == 1u)
                break; // the next one, once this is stored
        }
    }
    {
        const std::lock_guard<std::mutex> lock(g_mutex);
        if (d.dirty)
            return true;
        const uint32_t frames = static_cast<uint32_t>(pcm.size() / 2u);
        for (uint32_t i = 0; i < frames; ++i)
        {
            const uint32_t at = (d.read + d.held + i) % kAhead * 2u;
            d.ring[at] = pcm[i * 2u], d.ring[at + 1u] = pcm[i * 2u + 1u];
        }
        d.held += frames;
    }
    if (d.fade == 1u)
        begin(true);
    return true;
}

void run()
{
    while (true)
    {
        bool any = false;
        for (uint32_t i = 0; i < kDecks; ++i)
            any = work(i) || any;
        if (!any)
        {
            std::unique_lock<std::mutex> lock(g_mutex);
            g_wake.wait_for(lock, std::chrono::milliseconds(200));
        }
    }
}

// With g_mutex held. What is not decoded yet stays silent.
void give(Deck &d, int16_t *stereo, uint32_t frames)
{
    const uint32_t n = std::min(frames, d.held);
    const float volume = static_cast<float>(d.volume) / 100.0f;
    for (uint32_t i = 0; i < n; ++i)
    {
        const uint32_t at = (d.read + i) % kAhead * 2u;
        d.gain = std::min(1.0f, d.gain + 1.0f / kIn);
        float g = d.gain * volume;
        if (d.cut != 0u)
        {
            g *= static_cast<float>(d.cut) / kCut;
            if (--d.cut == 0u)
                d.gain = 0.6f; // the new track begins almost at once
        }
        for (uint32_t c = 0; c < 2u; ++c)
            stereo[i * 2u + c] = static_cast<int16_t>(std::clamp(static_cast<float>(d.ring[at + c]) * g, -32768.0f, 32767.0f));
    }
    std::fill(stereo + n * 2u, stereo + frames * 2u, int16_t{0});
    d.read = (d.read + n) % kAhead, d.held -= n;
    for (Deck::Begin &b : d.begins)
        b.in = b.in > n ? b.in - n : 0u;
    while (!d.begins.empty() && d.begins.front().in == 0u && n != 0u)
    {
        if (&d != &g_decks[kDecks - 1u])
            g_tag = d.begins.front().tag, ++g_begun;
        d.begins.erase(d.begins.begin());
    }
    if (d.held < kAhead / 2u)
        g_wake.notify_one();
}
} // namespace

void start(Ask ask)
{
    g_ask = ask;
    std::thread(run).detach();
}
void restart(uint32_t deck)
{
    const std::lock_guard<std::mutex> lock(g_mutex);
    g_decks[deck].dirty = true;
    g_wake.notify_one();
}
void hear(int deck)
{
    const std::lock_guard<std::mutex> lock(g_mutex);
    if (deck == g_heard)
        return;
    g_heard = deck;
    if (deck >= 0)
        g_decks[deck].gain = 0.0f;
}
void volume(uint32_t deck, int percent)
{
    const std::lock_guard<std::mutex> lock(g_mutex);
    g_decks[deck].volume = percent;
}
bool take(int16_t *stereo, uint32_t frames)
{
    const std::lock_guard<std::mutex> lock(g_mutex);
    if (g_heard < 0)
        return false;
    give(g_decks[g_heard], stereo, frames);
    return true;
}
bool takeFrom(uint32_t deck, int16_t *stereo, uint32_t frames)
{
    const std::lock_guard<std::mutex> lock(g_mutex);
    give(g_decks[deck], stereo, frames);
    return true;
}
uint32_t begun(uint32_t &tag)
{
    const std::lock_guard<std::mutex> lock(g_mutex);
    tag = g_tag;
    return g_begun;
}
} // namespace toa::music_deck
