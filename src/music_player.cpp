#include "music_player.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <mutex>
#include <random>
#include <sstream>

#include "music_deck.h"
#include "ps2_runtime.h"
#include "ps2_runtime_macros.h"
#include "runtime/ps2_audio_sink.h"

namespace toa::music_player
{
const std::vector<Track> &tracks()
{
    static const std::vector<Track> rows = {
#include "music_tracks.inc"
    };
    return rows;
}

namespace
{
constexpr uint32_t kPreview = music_deck::kDecks - 1u;
constexpr const char *kKeys[kMoments] = {"explore", "world", "battle"};

std::mutex g_mutex; // the lists, read by the decoder's thread
std::array<List, kMoments> g_lists;
std::array<std::atomic<bool>, kMoments> g_has{};
uint16_t g_previewed = 0u;
std::filesystem::path g_file;
bool g_log = false;

const Track *find(uint32_t id)
{
    for (const Track &t : tracks())
        if (t.id == id)
            return &t;
    return nullptr;
}

// The decoder's thread: what comes next in a list.
music_deck::Next next(uint32_t deck, bool again)
{
    static std::array<uint16_t, kMoments> last{};
    static std::array<std::vector<uint16_t>, kMoments> bag; // a shuffled round: each once
    static std::mt19937 dice{std::random_device{}()};
    const std::lock_guard<std::mutex> lock(g_mutex);
    if (deck == kPreview)
    {
        const Track *t = find(g_previewed);
        return t ? music_deck::Next{t->file, t->id, false} : music_deck::Next{};
    }
    const List &l = g_lists[deck];
    if (l.tracks.empty())
        return last[deck] = 0u, music_deck::Next{};
    uint16_t id = l.tracks.front();
    if (l.shuffle && l.tracks.size() > 1u)
    {
        std::vector<uint16_t> &b = bag[deck];
        std::erase_if(b, [&](uint16_t t) { return std::find(l.tracks.begin(), l.tracks.end(), t) == l.tracks.end(); });
        if (b.empty() || !again)
        {
            b = l.tracks;
            std::shuffle(b.begin(), b.end(), dice);
            if (b.back() == last[deck])
                std::swap(b.front(), b.back());
        }
        id = b.back(), b.pop_back();
    }
    else if (const auto at = std::find(l.tracks.begin(), l.tracks.end(), last[deck]); at != l.tracks.end())
        id = again && at + 1 != l.tracks.end() ? *(at + 1) : again ? l.tracks.front() : *at; // a list that grew goes on with its track
    last[deck] = id;
    const Track *t = find(id);
    return t ? music_deck::Next{t->file, id, l.tracks.size() > 1u} : music_deck::Next{};
}

void save()
{
    std::ofstream f(g_file);
    f << "; The player's music, chosen in the journal: the game's numbers of the tracks; none: the game's own music.\n";
    for (uint32_t m = 0; m < kMoments; ++m)
    {
        f << kKeys[m] << "=" << (g_lists[m].shuffle ? "shuffle" : "order") << " " << g_lists[m].volume;
        for (uint16_t t : g_lists[m].tracks)
            f << " " << t;
        f << "\n";
    }
}
void load()
{
    std::ifstream f(g_file);
    for (std::string line; std::getline(f, line);)
        for (uint32_t m = 0; m < kMoments; ++m)
            if (line.rfind(std::string(kKeys[m]) + "=", 0) == 0)
            {
                std::istringstream in(line.substr(std::strlen(kKeys[m]) + 1u));
                std::string order;
                List &l = g_lists[m];
                in >> order >> l.volume;
                l.shuffle = order == "shuffle", l.volume = std::clamp(l.volume, 20, 150);
                for (uint32_t t; in >> t;)
                    if (find(t))
                        l.tracks.push_back(static_cast<uint16_t>(t));
            }
}
void changed(Moment moment, bool sound)
{
    g_has[moment].store(!g_lists[moment].tracks.empty(), std::memory_order_release);
    music_deck::volume(moment, g_lists[moment].volume);
    if (sound)
        music_deck::restart(moment);
    save();
}
} // namespace

const List &list(Moment moment) { return g_lists[moment]; } // only the main thread writes them
void toggle(Moment moment, uint16_t track)
{
    bool heard;
    {
        const std::lock_guard<std::mutex> lock(g_mutex);
        std::vector<uint16_t> &t = g_lists[moment].tracks;
        const size_t before = t.size();
        std::erase(t, track);
        if (heard = t.size() != before; !heard)
        {
            t.push_back(track);
            std::sort(t.begin(), t.end(), [](uint16_t a, uint16_t b) { return find(a) < find(b); }); // as they stand on the page
        }
    }
    changed(moment, true);
}
void clear(Moment moment)
{
    {
        const std::lock_guard<std::mutex> lock(g_mutex);
        g_lists[moment].tracks.clear();
    }
    changed(moment, true);
}
void setShuffle(Moment moment, bool on)
{
    {
        const std::lock_guard<std::mutex> lock(g_mutex);
        g_lists[moment].shuffle = on;
    }
    changed(moment, false);
}
void setVolume(Moment moment, int percent)
{
    {
        const std::lock_guard<std::mutex> lock(g_mutex);
        g_lists[moment].volume = percent;
    }
    changed(moment, false);
}
void preview(uint16_t track)
{
    {
        const std::lock_guard<std::mutex> lock(g_mutex);
        if (g_previewed == track)
            return;
        g_previewed = track;
    }
    music_deck::restart(kPreview);
}
Playing playing()
{
    uint32_t tag = 0u;
    const uint32_t count = music_deck::begun(tag);
    return {static_cast<uint16_t>(tag), count};
}
bool fill(int16_t *stereo, uint32_t frames) { return music_deck::take(stereo, frames); }

#if !(defined(TOA_REGION_JP) && TOA_REGION_JP)
namespace
{
constexpr uint32_t kPlay = TOA_A(0x3374A0u);  // (track, channel, volume, fade): all the game's music goes through here; -1 stops
constexpr uint32_t kFrame = TOA_A(0x32E140u); // once a game frame
constexpr uint32_t kNow = TOA_A(0x5D68E0u);   // s16 a channel: the track it plays, -1 none. 0: places and scenes; 1: battles
constexpr uint32_t kGamePtr = TOA_A(0x5D7808u), kVariables = TOA_A(0x5F4FC0u), kRequestPtr = TOA_A(0x5D780Cu); // the battle asked for: +0x14 a track of its own
constexpr uint32_t kPlaceTrack = 0x219u, kWorldTrack = 0x152u, kBattleTrack = 0x94u; // script variables: the map's track, the world map's three, ordinary battles'
constexpr int kFirstBattle = 0x57;             // what such a battle plays while the variable is 0
constexpr uint32_t kField = 6u, kBattle = 8u, kWorld = 9u;

// The world map's tracks are sequences on the sound chip, not streams: there is no voice to carry another sound. In their place the
// game is given a stream, one of the disc's twenty placeholders, a different one for each, so that the running game (and a
// state) still says which it asked for.
constexpr std::array<std::pair<int16_t, int16_t>, 8> kCarriers = {{{2, 14}, {3, 19}, {4, 27}, {5, 28}, {6, 31}, {7, 39}, {8, 42}, {51, 47}}};
int carrier(int id)
{
    for (const auto &[sequence, stream] : kCarriers)
        if (sequence == id)
            return stream;
    return 0;
}
int asked(int id) // what the game wanted, of what it plays
{
    for (const auto &[sequence, stream] : kCarriers)
        if (stream == id)
            return sequence;
    return id;
}

// Tracks the scripts give a whole town for a stretch of the story (mourning, danger): the story's, not the place's.
bool mood(int id) { return (id >= 66 && id <= 98) || id == 106; }

PS2Runtime::RecompiledFunction g_play = nullptr, g_frame = nullptr;
int g_shown = -2;

uint32_t r32(const uint8_t *rdram, uint32_t a)
{
    uint32_t v;
    std::memcpy(&v, rdram + (a & PS2_RAM_MASK), 4u);
    return v;
}
int s16(const uint8_t *rdram, uint32_t a)
{
    int16_t v;
    std::memcpy(&v, rdram + (a & PS2_RAM_MASK), 2u);
    return v;
}
bool pointer(uint32_t a) { return a >= 0x100000u && a < PS2_RAM_SIZE - 0x10000u; }
int variable(const uint8_t *rdram, uint32_t number)
{
    const uint32_t v = r32(rdram, kVariables);
    return pointer(v) ? static_cast<int>(r32(rdram, v + 8u * number + 4u)) : 0;
}
uint32_t mode(const uint8_t *rdram)
{
    const uint32_t G = r32(rdram, kGamePtr);
    return pointer(G) ? r32(rdram, G + 0x3ACu) & 0xFFu : 0u;
}

// Which list a track the game asks for stands for; kMoments: none, it is heard as it is.
Moment momentOf(const uint8_t *rdram, int id, uint32_t channel)
{
    if (id <= 0)
        return kMoments;
    const uint32_t m = mode(rdram);
    if (channel == 1u)
    {
        const uint32_t request = r32(rdram, kRequestPtr);
        const int usual = variable(rdram, kBattleTrack);
        return m == kBattle && pointer(request) && r32(rdram, request + 0x14u) == 0u && id == (usual != 0 ? usual : kFirstBattle) ? Battle : kMoments;
    }
    id = asked(id);
    if (m == kWorld || (m == kBattle && carrier(id) != 0))
        for (uint32_t i = 0; i < 3u; ++i)
            if (id == variable(rdram, kWorldTrack + i) || id == 2 || id == 7 || id == 8)
                return World;
    if (m != kWorld && id == variable(rdram, kPlaceTrack) && !mood(id))
        return Explore;
    return kMoments;
}
bool wanted(Moment m) { return m < kMoments && g_has[m].load(std::memory_order_acquire); }

void follow(const uint8_t *rdram)
{
    const int battle = s16(rdram, kNow + 2u);
    const Moment m = battle != -1 ? momentOf(rdram, battle, 1u) : momentOf(rdram, s16(rdram, kNow), 0u);
    const int deck = wanted(m) ? static_cast<int>(m) : -1;
    music_deck::hear(deck);
    if (g_log && deck != g_shown)
        std::fprintf(stderr, "[music] %s (track %d, battle %d, mode %u)\n", deck < 0 ? "the game's own" : kKeys[deck], s16(rdram, kNow), battle, mode(rdram));
    g_shown = deck;
}

void play(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    if (ctx->pc == kPlay)
    {
        const int id = static_cast<int16_t>(getRegU32(ctx, 4));
        const uint32_t channel = getRegU32(ctx, 5) & 0xFFFFu;
        if (g_log)
            std::fprintf(stderr, "[music] asked: %d on %u, from 0x%x, mode %u\n", id, channel, getRegU32(ctx, 31), mode(rdram));
        const Moment m = momentOf(rdram, id, channel);
        if (!wanted(m))
            music_deck::hear(-1); // before the new track's first sound
        else if (channel == 0u && carrier(id) != 0)
            SET_GPR_U32(ctx, 4, static_cast<uint32_t>(carrier(id)));
    }
    g_play(rdram, ctx, runtime);
}

// A list made or emptied while a sequence should play or should not: the game is asked for the same track again. The call may stop half
// way (a file is opened): the hook is entered again when it ends.
struct Again
{
    bool entered = false;
    std::array<uint64_t, 6> saved{};
} g_again;
constexpr int kSaved[6] = {4, 5, 6, 7, 2, 31};

void frame(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
{
    if (ctx->pc != kFrame)
        return g_frame(rdram, ctx, runtime);
    if (!g_again.entered)
    {
        const int now = s16(rdram, kNow), id = asked(now);
        const bool sequence = carrier(id) != 0;
        if (sequence && s16(rdram, kNow + 2u) == -1 && (mode(rdram) == kWorld || mode(rdram) == kField) && wanted(momentOf(rdram, id, 0u)) != (now != id))
        {
            for (int i = 0; i < 6; ++i)
                g_again.saved[i] = GPR_U64(ctx, kSaved[i]);
            SET_GPR_U32(ctx, 4, static_cast<uint32_t>(id));
            SET_GPR_U32(ctx, 5, 0u);
            SET_GPR_U32(ctx, 6, 0x7Fu);
            SET_GPR_U32(ctx, 7, 0u);
            SET_GPR_U32(ctx, 31, kFrame);
            ctx->pc = kPlay;
            g_again.entered = true;
            play(rdram, ctx, runtime);
            if (ctx->pc != kFrame)
                return;
        }
    }
    if (g_again.entered)
    {
        g_again.entered = false;
        for (int i = 0; i < 6; ++i)
            SET_GPR_U64(ctx, kSaved[i], g_again.saved[i]);
        ctx->pc = kFrame;
    }
    static bool started = false;
    if (const uint32_t m = mode(rdram); !started && (m == kField || m == kBattle || m == kWorld)) // the disc is open by then
        started = true, music_deck::start(&next);
    follow(rdram);
    g_frame(rdram, ctx, runtime);
}

// While the journal holds the game: the preview, at the device's own rate.
void whileHeld(void *, float *out, uint32_t frames)
{
    static double at = 0.0;
    static int16_t from[2]{}, to[2]{};
    const uint32_t rate = ps2_audio_sink::sampleRate();
    const double step = rate != 0u ? 48000.0 / rate : 1.0;
    for (uint32_t i = 0; i < frames; ++i)
    {
        for (at += step; at >= 1.0; at -= 1.0)
        {
            from[0] = to[0], from[1] = to[1];
            music_deck::takeFrom(kPreview, to, 1u);
        }
        for (uint32_t c = 0; c < 2u; ++c)
            out[i * 2u + c] = static_cast<float>(from[c] + (to[c] - from[c]) * at) / 32768.0f;
    }
}
} // namespace

void install(PS2Runtime &runtime, std::filesystem::path dataDir)
{
    const char *on = std::getenv("TOA_MUSIC"), *log = std::getenv("TOA_MUSIC_LOG");
    if (on && *on == '0')
        return;
    g_log = log && *log == '1';
    const char *file = std::getenv("TOA_MUSIC_FILE"); // tests: not the player's
    g_file = file && *file ? std::filesystem::path(file) : dataDir / "music.ini";
    load();
    g_play = runtime.lookupFunction(kPlay);
    g_frame = runtime.lookupFunction(kFrame);
    if (!g_play || !g_frame || !runtime.replaceFunction(kPlay, &play) || !runtime.replaceFunction(kFrame, &frame))
    {
        std::fprintf(stderr, "[music] functions missing: off\n");
        return;
    }
    for (uint32_t m = 0; m < kMoments; ++m)
    {
        g_has[m].store(!g_lists[m].tracks.empty(), std::memory_order_release);
        music_deck::volume(m, g_lists[m].volume);
    }
    ps2_audio_sink::setHeldSource(&whileHeld, nullptr);
    std::fprintf(stderr, "[music] on: %zu tracks for exploring, %zu for the world map, %zu for battles\n", g_lists[Explore].tracks.size(), g_lists[World].tracks.size(),
                 g_lists[Battle].tracks.size());
}
#else
void install(PS2Runtime &, std::filesystem::path) {}
#endif
} // namespace toa::music_player
