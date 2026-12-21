#include "music_deck.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <thread>
#include <vector>

#include "battle_files.h"
#include "fmv/adx.h"

namespace toa::music_deck
{
namespace
{
constexpr uint32_t kRate = 48000u, kAhead = kRate * 3u / 2u, kCut = 2400u, kIn = 14400u; // decoded ahead; the fade of a cut, of coming in
constexpr uint32_t kRounds = 2u, kOut = kRate * 5u;                                      // rounds of a track in a list, then a fade
constexpr uint32_t kBlock = 0x10000u;

// CRI's ADX (type 3: 18 bytes of 32 samples, channel by channel), with the loop its header names. All of the disc's are 48 kHz.
class Reader
{
public:
    bool open(const std::string &file)
    {
        m_file = file;
        std::vector<uint8_t> head;
        if (file.empty() || !battle_files::readFrom("TO7BGM.CVM", file, head, 0u, 0x40u) || head.size() < 0x40u)
            return false;
        auto be32 = [&](size_t at) { return uint32_t(head[at]) << 24 | uint32_t(head[at + 1u]) << 16 | uint32_t(head[at + 2u]) << 8 | head[at + 3u]; };
        m_channels = head[7];
        if (head[0] != 0x80u || head[4] != 3u || head[5] != 18u || head[6] != 4u || m_channels < 1u || m_channels > 2u || be32(8u) != kRate)
            return false;
        m_data = (uint32_t(head[2]) << 8 | head[3]) + 4u;
        m_total = be32(12u);
        fmv::AdxDecoder::coefficients(uint32_t(head[16]) << 8 | head[17], kRate, fmv::AdxDecoder::Formula::Cri, m_c1, m_c2);
        m_loops = head[18] == 4u && m_data >= 0x38u && be32(0x24u) == 1u && be32(0x30u) > be32(0x28u);
        m_loopStart = m_loops ? be32(0x28u) : 0u;
        m_loopByte = m_loops ? be32(0x2Cu) : m_data;
        m_end = m_loops ? be32(0x30u) : m_total;
        m_at = m_data, m_sample = 0u, m_rounds = 0u;
        m_block.clear();
        std::memset(m_history, 0, sizeof m_history);
        return m_end != 0u;
    }
    uint32_t rounds() const { return m_rounds; }

    // Appends some frames; goes round at the end. false: the file cannot be read.
    bool decode(std::vector<int16_t> &out)
    {
        const uint32_t unit = 18u * m_channels;
        if (m_from + unit > m_block.size() || m_block.empty())
        {
            if (!battle_files::readFrom("TO7BGM.CVM", m_file, m_block, m_at, kBlock / unit * unit) || m_block.size() < unit)
                return false;
            m_from = 0u;
        }
        int16_t pcm[2][32];
        for (uint32_t c = 0; c < m_channels; ++c)
        {
            const uint8_t *f = &m_block[m_from + 18u * c];
            const int scale = (f[0] << 8 | f[1]) + 1;
            for (uint32_t i = 0; i < 32u; ++i)
            {
                int d = i & 1u ? f[2u + i / 2u] & 15 : f[2u + i / 2u] >> 4;
                d = d >= 8 ? d - 16 : d;
                const int v = std::clamp(d * scale + ((m_c1 * m_history[c][0] + m_c2 * m_history[c][1]) >> 12), -32768, 32767);
                m_history[c][1] = m_history[c][0], m_history[c][0] = v;
                pcm[c][i] = static_cast<int16_t>(v);
            }
        }
        const uint32_t n = std::min(32u, m_end - m_sample);
        for (uint32_t i = 0; i < n; ++i)
            out.push_back(pcm[0][i]), out.push_back(pcm[m_channels - 1u][i]);
        m_sample += n;
        m_from += unit, m_at += unit;
        if (m_sample >= m_end)
        {
            ++m_rounds;
            m_sample = m_loopStart, m_at = m_loopByte;
            m_block.clear();
        }
        return true;
    }

private:
    std::string m_file;
    std::vector<uint8_t> m_block;
    size_t m_from = 0u;
    uint32_t m_channels = 2u, m_data = 0u, m_at = 0u, m_total = 0u, m_sample = 0u, m_end = 0u, m_loopStart = 0u, m_loopByte = 0u, m_rounds = 0u;
    bool m_loops = false;
    int m_c1 = 0, m_c2 = 0, m_history[2][2]{};
};

struct Deck
{
    // The decoder's thread alone.
    Reader reader;
    bool open = false, idle = false;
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
        else if (d.idle || d.held + 4096u > kAhead)
            return false;
    }
    auto begin = [&](bool again) {
        d.now = g_ask(index, again);
        d.fade = 0u;
        d.open = d.reader.open(d.now.file);
        d.idle = !d.open;
        if (!d.open && !d.now.file.empty())
            std::fprintf(stderr, "[music] cannot play %s\n", d.now.file.c_str());
        if (d.open)
        {
            const std::lock_guard<std::mutex> lock(g_mutex);
            if (!d.dirty)
                d.begins.push_back({d.held, d.now.tag});
        }
        return d.open;
    };
    if (fresh && !begin(false))
        return true;
    std::vector<int16_t> pcm;
    pcm.reserve(8192u);
    while (pcm.size() < 8192u - 64u)
    {
        const size_t before = pcm.size();
        const bool ended = d.now.once && (d.fade != 0u ? false : d.reader.rounds() >= kRounds);
        if (ended)
            d.fade = kOut;
        if (!d.reader.decode(pcm))
        {
            d.idle = true;
            std::fprintf(stderr, "[music] %s stopped: the disc could not be read\n", d.now.file.c_str());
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
