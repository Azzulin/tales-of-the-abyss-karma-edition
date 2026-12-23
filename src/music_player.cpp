#include "music_player.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <mutex>
#include <random>
#include <sstream>

#include "music_deck.h"
#include "music_source.h"
#include "ps2_runtime.h"
#include "ps2x/iop/audio_volume.h"
#include "ps2_runtime_macros.h"
#include "runtime/ps2_audio_sink.h"

namespace toa::music_player
{
namespace
{
constexpr uint32_t kPreview = music_deck::kDecks - 1u;
constexpr const char *kKeys[kMoments] = {"explore", "world", "battle"};
constexpr float kBattleLouder = 1.41f; // the disc's battle tracks stand 3 dB above its others

std::mutex g_mutex; // the lists and the tracks, read by the decoder's thread
Tracks g_tracks;
std::array<List, kMoments> g_lists;
std::array<std::vector<std::string>, kMoments> g_away; // files of a list that are not in the folder now: kept for when they are back
std::array<std::atomic<bool>, kMoments> g_has{};
uint16_t g_previewed = 0u;
std::filesystem::path g_file, g_folder, g_measured; // the last: music-loudness.txt, what g_gains holds; may be deleted
bool g_folderNamed = false; // by the player, in music.ini
bool g_log = false;
std::map<std::string, uint16_t> g_numbers; // the files' numbers in this run
std::map<std::string, float> g_gains;      // what brings a file to the disc's loudness, by name and size; the decoder's thread writes it (g_mutex)

std::string utf8(const std::filesystem::path &p)
{
    const std::u8string s = p.generic_u8string();
    return std::string(s.begin(), s.end());
}
std::filesystem::path fromUtf8(const std::string &s) { return std::filesystem::path(std::u8string(s.begin(), s.end())); }

const Track *find(const Tracks &all, uint32_t id)
{
    if (all)
        for (const Track &t : *all)
            if (t.id == id)
                return &t;
    return nullptr;
}

// The disc's, after what is in the folder now.
Tracks gather()
{
    static const std::vector<Track> disc = {
#include "music_tracks.inc"
    };
    auto all = std::make_shared<std::vector<Track>>();
    std::error_code error;
    for (std::filesystem::recursive_directory_iterator i(g_folder, std::filesystem::directory_options::skip_permission_denied, error), end; !error && i != end && all->size() < 2000u; i.increment(error))
    {
        std::error_code ignored;
        if (!i->is_regular_file(ignored) || !music_source::playable(i->path()))
            continue;
        Track t;
        t.file = utf8(i->path().lexically_relative(g_folder));
        t.name = utf8(i->path().stem());
        const std::string below = utf8(i->path().parent_path().lexically_relative(g_folder));
        t.group = below.empty() || below == "." ? "Your music" : "Your music: " + below;
        const auto [at, made] = g_numbers.try_emplace(t.file, static_cast<uint16_t>(kOwn + g_numbers.size()));
        t.id = at->second;
        all->push_back(std::move(t));
    }
    std::sort(all->begin(), all->end(), [](const Track &a, const Track &b) {
        auto lower = [](std::string s) { for (char &c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c))); return s; };
        return std::pair(lower(a.group), lower(a.name)) < std::pair(lower(b.group), lower(b.name));
    });
    all->insert(all->end(), disc.begin(), disc.end());
    return all;
}

music_deck::Next nextOf(const Track &t, bool more, bool battle)
{
    music_deck::Next n;
    n.name = t.name, n.tag = t.id;
    if (t.id < kOwn)
    {
        n.open = [file = t.file] { return music_source::ofDisc(file); };
        n.rounds = more ? 2u : 0u, n.fades = true;
        return n;
    }
    n.rounds = more ? 1u : 0u;
    n.open = [path = g_folder / fromUtf8(t.file), name = t.file, battle]() -> std::unique_ptr<music_source::Source> {
        std::error_code error;
        const std::string key = name + "|" + std::to_string(std::filesystem::file_size(path, error));
        float gain = 0.0f;
        {
            const std::lock_guard<std::mutex> lock(g_mutex);
            if (const auto it = g_gains.find(key); it != g_gains.end())
                gain = it->second;
        }
        const bool known = gain > 0.0f;
        const auto begin = std::chrono::steady_clock::now();
        auto source = music_source::ofFile(path, gain);
        if (!source)
            return nullptr;
        if (!known)
        {
            if (g_log)
                std::fprintf(stderr, "[music] measured %s: %.1f dB in %.0f ms\n", name.c_str(), 20.0f * std::log10(gain),
                             std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count());
            const std::lock_guard<std::mutex> lock(g_mutex);
            g_gains[key] = gain;
            std::ofstream(g_measured, std::ios::binary | std::ios::app) << gain << "\t" << key << "\n";
        }
        source->louder(battle ? std::clamp(0.98f / gain, 1.0f, kBattleLouder) : 1.0f);
        return source;
    };
    return n;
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
        const Track *t = find(g_tracks, g_previewed);
        return t ? nextOf(*t, false, false) : music_deck::Next{};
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
    const Track *t = find(g_tracks, id);
    return t ? nextOf(*t, l.tracks.size() > 1u, deck == Battle) : music_deck::Next{};
}

void save()
{
    std::ofstream f(g_file, std::ios::binary);
    f << "; The player's music, chosen in the journal. A list: its order, its volume, the game's numbers of the disc's tracks; below it, with +, files of the folder.\n"
         "; No track: the game's own music. folder= names another folder for the files than \"music\" next to the program.\n";
    if (g_folderNamed)
        f << "folder=" << utf8(g_folder) << "\n";
    for (uint32_t m = 0; m < kMoments; ++m)
    {
        f << kKeys[m] << "=" << (g_lists[m].shuffle ? "shuffle" : "order") << " " << g_lists[m].volume;
        for (uint16_t t : g_lists[m].tracks)
            if (t < kOwn)
                f << " " << t;
        f << "\n";
        for (uint16_t t : g_lists[m].tracks)
            if (const Track *own = t >= kOwn ? find(g_tracks, t) : nullptr)
                f << "+" << own->file << "\n";
        for (const std::string &away : g_away[m])
            f << "+" << away << "\n";
    }
}

void order(std::vector<uint16_t> &t) // as they stand on the page
{
    std::map<uint16_t, size_t> place;
    for (size_t i = 0; i < g_tracks->size(); ++i)
        place[(*g_tracks)[i].id] = i;
    std::sort(t.begin(), t.end(), [&](uint16_t a, uint16_t b) { return place[a] < place[b]; });
}
void add(uint32_t m, const std::string &file) // a file by its name, if it is there
{
    for (const Track &t : *g_tracks)
        if (t.id >= kOwn && t.file == file)
        {
            if (std::find(g_lists[m].tracks.begin(), g_lists[m].tracks.end(), t.id) == g_lists[m].tracks.end())
                g_lists[m].tracks.push_back(t.id);
            return;
        }
    g_away[m].push_back(file);
}
void load(const std::filesystem::path &dataDir)
{
    g_folder = dataDir / "music";
    g_measured = g_file.parent_path() / "music-loudness.txt";
    {
        std::ifstream f(g_measured, std::ios::binary);
        for (std::string line; std::getline(f, line);)
            if (const size_t tab = line.find('\t'); tab != std::string::npos)
                if (const float gain = std::strtof(line.c_str(), nullptr); gain > 0.01f && gain < 10.0f)
                    g_gains[line.substr(tab + 1u)] = gain;
    }
    std::vector<std::string> lines;
    {
        std::ifstream f(g_file, std::ios::binary);
        for (std::string line; std::getline(f, line);)
        {
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            if (lines.empty() && line.rfind("\xEF\xBB\xBF", 0) == 0) // Notepad's mark
                line.erase(0, 3);
            lines.push_back(line);
        }
    }
    for (const std::string &line : lines)
        if (line.rfind("folder=", 0) == 0 && line.size() > 7u)
            g_folder = fromUtf8(line.substr(7)), g_folderNamed = true;
    std::error_code error;
    if (!g_folderNamed)
        std::filesystem::create_directories(g_folder, error); // to be found
    g_tracks = gather();
    int into = -1;
    for (const std::string &line : lines)
    {
        if (!line.empty() && line[0] == '+' && into >= 0)
        {
            add(static_cast<uint32_t>(into), line.substr(1));
            continue;
        }
        for (uint32_t m = 0; m < kMoments; ++m)
            if (line.rfind(std::string(kKeys[m]) + "=", 0) == 0)
            {
                into = static_cast<int>(m);
                std::istringstream in(line.substr(std::strlen(kKeys[m]) + 1u));
                std::string way;
                List &l = g_lists[m];
                in >> way >> l.volume;
                l.shuffle = way == "shuffle", l.volume = std::clamp(l.volume, 20, 150);
                for (uint32_t t; in >> t;)
                    if (t < kOwn && find(g_tracks, t))
                        l.tracks.push_back(static_cast<uint16_t>(t));
            }
    }
    for (List &l : g_lists)
        order(l.tracks);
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

Tracks tracks()
{
    const std::lock_guard<std::mutex> lock(g_mutex);
    return g_tracks;
}
std::filesystem::path folder() { return g_folder; }
void look()
{
    Tracks now = gather();
    std::array<bool, kMoments> other{};
    {
        const std::lock_guard<std::mutex> lock(g_mutex);
        g_tracks = std::move(now);
        for (uint32_t m = 0; m < kMoments; ++m)
        {
            const std::vector<uint16_t> before = g_lists[m].tracks;
            const std::vector<std::string> away = std::move(g_away[m]);
            g_away[m].clear();
            std::erase_if(g_lists[m].tracks, [&](uint16_t t) {
                if (find(g_tracks, t))
                    return false;
                for (const auto &[file, number] : g_numbers)
                    if (number == t)
                        g_away[m].push_back(file);
                return true;
            });
            for (const std::string &file : away)
                add(m, file);
            order(g_lists[m].tracks);
            other[m] = before != g_lists[m].tracks;
        }
    }
    for (uint32_t m = 0; m < kMoments; ++m)
        if (other[m])
            changed(static_cast<Moment>(m), true);
}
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
            order(t);
        }
    }
    changed(moment, true);
}
void clear(Moment moment)
{
    {
        const std::lock_guard<std::mutex> lock(g_mutex);
        g_lists[moment].tracks.clear();
        g_away[moment].clear();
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
    const float loud = static_cast<float>(ps2x::audio_volume::gain(ps2x::audio_volume::Music)) / ps2x::audio_volume::kUnity; // the Music slider
    for (uint32_t i = 0; i < frames; ++i)
    {
        for (at += step; at >= 1.0; at -= 1.0)
        {
            from[0] = to[0], from[1] = to[1];
            music_deck::takeFrom(kPreview, to, 1u);
        }
        for (uint32_t c = 0; c < 2u; ++c)
            out[i * 2u + c] = static_cast<float>(from[c] + (to[c] - from[c]) * at) / 32768.0f * loud;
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
    load(dataDir);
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
    std::fprintf(stderr, "[music] %zu tracks to choose from, %zu of them the player's files\n", g_tracks->size(),
                 static_cast<size_t>(std::count_if(g_tracks->begin(), g_tracks->end(), [](const Track &t) { return t.id >= kOwn; })));
    std::fprintf(stderr, "[music] on: %zu tracks for exploring, %zu for the world map, %zu for battles\n", g_lists[Explore].tracks.size(), g_lists[World].tracks.size(),
                 g_lists[Battle].tracks.size());
}
#else
void install(PS2Runtime &, std::filesystem::path) {}
#endif
} // namespace toa::music_player
