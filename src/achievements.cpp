#include "achievements.h"

#include <cstdio>

#if defined(_WIN32) && !(defined(TOA_REGION_JP) && TOA_REGION_JP)
#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <fstream>
#include <iterator>
#include <mutex>
#include <thread>
#include <utility>

#include "../launcher/ra_account.h"
#include "feature_switch.h"
#include "mult_cheats.h"
#include "ps2_runtime.h"
#include "rc_client.h"
#include "rhash/md5.h"
#include "runtime/ps2_pnach.h"
#include "runtime/ps2_save_state.h"
#include "story_memory.h"

namespace toa::achievements
{
namespace
{
using Clock = std::chrono::steady_clock;
constexpr uint32_t kRam = PS2_RETAIL_RAM_SIZE, kScratch = 0x4000u; // as rcheevos sees a PS2: its RAM, then the scratchpad
constexpr size_t kMostProgress = 4u * 1024u * 1024u;

// ---- The site is asked on a thread of its own; what it answers is taken on the game's thread, or the main one while the game stands.
struct Call
{
    std::string url, body, type;
    rc_client_server_callback_t callback = nullptr;
    void *data = nullptr;
    ra::Answer answer;
};
std::mutex g_netMutex;
std::condition_variable g_netWake;
std::deque<Call> g_asked, g_answered;
size_t g_busy = 0u; // asked and not answered yet

void network()
{
    while (true)
    {
        Call call;
        {
            std::unique_lock<std::mutex> lock(g_netMutex);
            g_netWake.wait(lock, [] { return !g_asked.empty(); });
            call = std::move(g_asked.front());
            g_asked.pop_front();
        }
        call.answer = ra::request(call.url, call.body, call.type);
        const std::lock_guard<std::mutex> lock(g_netMutex);
        g_answered.push_back(std::move(call));
        --g_busy;
    }
}

// ---- The client. Every use of it holds g_mutex; its answers and events come inside such a use.
std::recursive_mutex g_mutex;
rc_client_t *g_client = nullptr;
PS2Runtime *g_runtime = nullptr;
ra::Account g_account;
std::filesystem::path g_file;
std::string g_hash, g_message;
Status g_status = Status::Off;
std::deque<Note> g_notes;
Clock::time_point g_again{}; // to sign in again after the site did not answer
bool g_told = false;         // that it could not be reached
std::vector<uint8_t> g_kept; // the progress when a memory began
bool g_aside = false, g_restored = false;
uint32_t g_loads = 0u;

void note(std::string title, std::string text, uint32_t points = 0u, bool unlock = false)
{
    if (g_notes.size() < 16u)
        g_notes.push_back({std::move(title), std::move(text), points, unlock});
}

uint32_t RC_CCONV readMemory(uint32_t address, uint8_t *buffer, uint32_t size, rc_client_t *)
{
    const uint8_t *from = nullptr;
    if (address < kRam && size <= kRam - address)
        from = g_runtime->memory().getRDRAM() + address;
    else if (address >= kRam && address - kRam < kScratch && size <= kScratch - (address - kRam))
        from = g_runtime->memory().getScratchpad() + (address - kRam); // the port's own RAM begins there: not for the site
    if (!from)
        return 0u;
    std::memcpy(buffer, from, size);
    return size;
}

void RC_CCONV serverCall(const rc_api_request_t *request, rc_client_server_callback_t callback, void *data, rc_client_t *)
{
    Call call;
    call.url = request->url ? request->url : "";
    call.body = request->post_data ? request->post_data : "";
    call.type = request->content_type ? request->content_type : "";
    call.callback = callback, call.data = data;
    const std::lock_guard<std::mutex> lock(g_netMutex);
    // The site's rules for ports: no leaderboards, nothing hardcore. The client is set so; this is the lock on the door.
    const auto has = [&](const char *what) { return call.body.find(what) != std::string::npos || call.url.find(what) != std::string::npos; };
    if (has("r=submitlbentry") || (has("r=awardachievement&") && !has("&h=0")))
    {
        std::fprintf(stderr, "[achievements] a request only a console or a checked emulator may make was held back\n");
        call.answer.status = 403;
        g_answered.push_back(std::move(call));
        return;
    }
    ++g_busy;
    g_asked.push_back(std::move(call));
    g_netWake.notify_one();
}

void answers()
{
    std::deque<Call> got;
    {
        const std::lock_guard<std::mutex> lock(g_netMutex);
        got.swap(g_answered);
    }
    for (const Call &call : got)
    {
        rc_api_server_response_t response{};
        response.body = call.answer.body.c_str(), response.body_length = call.answer.body.size();
        response.http_status_code = call.answer.status != 0 ? call.answer.status : static_cast<int>(RC_API_SERVER_RESPONSE_RETRYABLE_CLIENT_ERROR);
        call.callback(&response, call.data);
    }
}

void RC_CCONV gameLoaded(int result, const char *error, rc_client_t *client, void *)
{
    if (result != RC_OK)
    {
        g_status = Status::Failed;
        g_message = result == RC_NO_GAME_LOADED ? "RetroAchievements does not know this disc image." : error ? error : "The achievements could not be loaded.";
        std::fprintf(stderr, "[achievements] %s\n", g_message.c_str());
        if (result != RC_NO_GAME_LOADED)
            g_again = Clock::now() + std::chrono::seconds(60);
        return;
    }
    g_status = Status::On, g_message.clear();
    rc_client_user_game_summary_t s{};
    rc_client_get_user_game_summary(client, &s);
    const rc_client_user_t *user = rc_client_get_user_info(client);
    std::fprintf(stderr, "[achievements] on, casual: %u of %u unlocked, %u not supported\n", s.num_unlocked_achievements, s.num_core_achievements,
                 s.num_unsupported_achievements);
    note(user && user->display_name ? user->display_name : "RetroAchievements",
         std::to_string(s.num_unlocked_achievements) + " of " + std::to_string(s.num_core_achievements) + " achievements unlocked");
}

void RC_CCONV signedIn(int result, const char *error, rc_client_t *client, void *)
{
    if (result == RC_OK)
    {
        rc_client_begin_load_game(client, g_hash.c_str(), &gameLoaded, nullptr);
        return;
    }
    const bool refused = result == RC_INVALID_CREDENTIALS || result == RC_EXPIRED_TOKEN || result == RC_ACCESS_DENIED;
    g_message = refused ? "RetroAchievements asks you to sign in again, in the launcher." : "RetroAchievements could not be reached. It is tried again every minute.";
    g_status = refused ? Status::Failed : Status::Waiting;
    if (!refused)
        g_again = Clock::now() + std::chrono::seconds(60);
    if (!g_told || refused)
        note("RetroAchievements", g_message);
    g_told = true;
    std::fprintf(stderr, "[achievements] sign-in: %s\n", error && *error ? error : rc_error_str(result));
}

void RC_CCONV happened(const rc_client_event_t *event, rc_client_t *)
{
    switch (event->type)
    {
    case RC_CLIENT_EVENT_ACHIEVEMENT_TRIGGERED:
        std::fprintf(stderr, "[achievements] unlocked %u: %s\n", event->achievement->id, event->achievement->title);
        note(event->achievement->title, event->achievement->description, event->achievement->points, true);
        break;
    case RC_CLIENT_EVENT_GAME_COMPLETED: note("Every achievement unlocked", "Tales of the Abyss is complete", 0u, true); break;
    case RC_CLIENT_EVENT_SERVER_ERROR:
        std::fprintf(stderr, "[achievements] %s: %s\n", event->server_error->api, event->server_error->error_message);
        note("RetroAchievements", event->server_error->error_message);
        break;
    case RC_CLIENT_EVENT_DISCONNECTED: note("RetroAchievements", "No connection: unlocks are kept and sent when it is back."); break;
    case RC_CLIENT_EVENT_RECONNECTED: note("RetroAchievements", "The connection is back, all unlocks were sent."); break;
    default: break;
    }
}

std::vector<uint8_t> progress()
{
    std::vector<uint8_t> out(rc_client_progress_size(g_client));
    if (out.empty() || rc_client_serialize_progress_sized(g_client, out.data(), out.size()) != RC_OK)
        out.clear();
    return out;
}
void restore(const std::vector<uint8_t> &from) // empty: every achievement starts anew, none is unlocked by the change itself
{
    rc_client_deserialize_progress_sized(g_client, from.empty() ? nullptr : from.data(), from.size());
}

void talk() // what does not depend on the game's memory
{
    answers();
    if (g_again != Clock::time_point{} && Clock::now() >= g_again)
    {
        g_again = {};
        g_status = Status::Waiting;
        if (rc_client_get_user_info(g_client))
            rc_client_begin_load_game(g_client, g_hash.c_str(), &gameLoaded, nullptr);
        else
            rc_client_begin_login_with_token(g_client, g_account.user.c_str(), g_account.token.c_str(), &signedIn, nullptr);
    }
}

// TOA_ACHIEVEMENTS_LOG=1: what following them costs, every 600 fields.
void follow()
{
    static const bool log = [] { const char *v = std::getenv("TOA_ACHIEVEMENTS_LOG"); return v && *v == '1'; }();
    if (!log)
        return rc_client_do_frame(g_client);
    static double sum = 0.0, most = 0.0;
    static uint32_t fields = 0u;
    const Clock::time_point before = Clock::now();
    rc_client_do_frame(g_client);
    const double us = std::chrono::duration<double, std::micro>(Clock::now() - before).count();
    sum += us, most = std::max(most, us);
    if (++fields == 600u)
    {
        std::fprintf(stderr, "[achievements] a field: %.1f us on average, %.1f at most\n", sum / fields, most);
        sum = most = 0.0, fields = 0u;
    }
}

// Every field of the game, on its thread, between two instructions of it.
void field()
{
    const std::lock_guard<std::recursive_mutex> lock(g_mutex);
    talk();
    if (const uint32_t loads = ps2x::savestate::loadCount(); loads != g_loads)
    {
        g_loads = loads;
        if (!std::exchange(g_restored, false))
            restore({}); // a state without its progress
        g_aside = false; // seen again below, with the progress of the state
    }
    static bool cheated = false; // a cheat turned on meanwhile: nothing more is followed in this run
    if (cheated || ps2x::pnach::active() || cheats::gameplayChanged())
    {
        if (!std::exchange(cheated, true))
            g_status = Status::Off, g_message = "Off while a cheat is on. Start the game without it to go on.";
        return;
    }
    const bool aside = story_memory::active();
    if (aside != g_aside)
    {
        if (aside)
            g_kept = progress();
        else // the game is as it was when the memory began: so are they
            restore(g_kept), g_kept.clear();
        g_aside = aside;
        std::fprintf(stderr, "[achievements] %s\n", aside ? "aside while the memory is lived" : "on again");
    }
    if (!aside)
        follow();
    else if (static uint32_t frames = 0u; ++frames % 60u == 0u)
        rc_client_idle(g_client);
}

std::string hashOf(const std::filesystem::path &elf) // rcheevos' rule for a PS2 disc: the boot file's name, then its bytes
{
    std::ifstream in(elf, std::ios::binary);
    const std::string bytes((std::istreambuf_iterator<char>(in)), {}), name = elf.filename().string();
    if (bytes.empty() || bytes.size() > 0x7FFFFFFFu)
        return {};
    md5_state_t state;
    md5_byte_t digest[16];
    md5_init(&state);
    md5_append(&state, reinterpret_cast<const md5_byte_t *>(name.data()), static_cast<int>(name.size()));
    md5_append(&state, reinterpret_cast<const md5_byte_t *>(bytes.data()), static_cast<int>(bytes.size()));
    md5_finish(&state, digest);
    char hex[33];
    for (size_t i = 0; i < 16u; ++i)
        std::snprintf(hex + 2u * i, 3u, "%02x", digest[i]);
    return hex;
}

// A run whose memory is not the game's own: started in the middle of a story, poked, played as an enemy.
const char *testing()
{
    for (const char *name : {"PS2X_PAD_FIFO", "TOA_ASCH_TEST", "TOA_LEGRETTA_TEST", "TOA_GUEST", "TOA_PLAY_ENEMY", "TOA_ASCH_FIGHT"})
        if (const char *v = std::getenv(name); v && *v)
            return name;
    if (const char *v = std::getenv("TOA_RESONANCE"); v && *v == '1')
        return "TOA_RESONANCE";
    return nullptr;
}
} // namespace

void install(PS2Runtime &runtime, const std::filesystem::path &dataDir)
{
    const std::string test = ra::testHost();
    g_file = ra::accountFile(dataDir);
    if (!switchedOn("TOA_ACHIEVEMENTS"))
    {
        g_message = "Turned off in the settings.";
        return;
    }
    if (const char *why = testing(); why && test.empty())
    {
        g_message = std::string("Off: this is a test run (") + why + ").";
        std::fprintf(stderr, "[achievements] %s\n", g_message.c_str());
        return;
    }
    if (ps2x::pnach::active() || cheats::gameplayChanged())
    {
        g_message = "Off while a cheat is on.";
        std::fprintf(stderr, "[achievements] %s\n", g_message.c_str());
        return;
    }
    if (!ra::load(g_file, g_account))
    {
        g_status = Status::SignedOut;
        return;
    }
    g_runtime = &runtime;
    g_hash = hashOf(PS2Runtime::getIoPaths().elfPath);
    g_client = rc_client_create(&readMemory, &serverCall);
    if (!g_client || g_hash.empty())
    {
        g_status = Status::Failed, g_message = "The achievements could not be started.";
        return;
    }
    rc_client_set_hardcore_enabled(g_client, 0); // the site's rule for ports; never on
    rc_client_set_event_handler(g_client, &happened);
    if (!test.empty())
        rc_client_set_host(g_client, test.c_str());
    g_status = Status::Waiting;
    ps2x::savestate::registerExtension(
        "achievements",
        [](ps2x::state::Writer &out) {
            const std::lock_guard<std::recursive_mutex> lock(g_mutex);
            std::vector<uint8_t> bytes = g_aside ? g_kept : progress();
            uint32_t size = static_cast<uint32_t>(bytes.size());
            ps2x::state::field(out, size);
            if (size != 0u)
                out.raw(bytes.data(), size);
        },
        [](ps2x::state::Reader &in) {
            const std::lock_guard<std::recursive_mutex> lock(g_mutex);
            uint32_t size = 0u;
            ps2x::state::field(in, size);
            if (size > kMostProgress)
                throw ps2x::state::Error("achievements: too large");
            std::vector<uint8_t> bytes(size);
            if (size != 0u)
                in.raw(bytes.data(), size);
            restore(bytes);
            g_restored = true;
        });
    std::thread(network).detach();
    ps2x::pnach::addFrameHook(&field);
    const std::lock_guard<std::recursive_mutex> lock(g_mutex);
    rc_client_begin_login_with_token(g_client, g_account.user.c_str(), g_account.token.c_str(), &signedIn, nullptr);
}

void idle()
{
    const std::lock_guard<std::recursive_mutex> lock(g_mutex);
    if (!g_client)
        return;
    talk();
    rc_client_idle(g_client);
}

std::shared_ptr<const View> view()
{
    auto v = std::make_shared<View>();
    const std::lock_guard<std::recursive_mutex> lock(g_mutex);
    v->status = g_status == Status::On && g_aside ? Status::Aside : g_status;
    v->message = g_message;
    if (!g_client)
        return v;
    if (const rc_client_user_t *user = rc_client_get_user_info(g_client); user && user->display_name)
        v->user = user->display_name;
    if (g_status != Status::On)
        return v;
    if (const rc_client_game_t *game = rc_client_get_game_info(g_client); game && game->title)
        v->game = game->title;
    rc_client_user_game_summary_t s{};
    rc_client_get_user_game_summary(g_client, &s);
    v->unlocked = s.num_unlocked_achievements, v->count = s.num_core_achievements, v->points = s.points_unlocked, v->allPoints = s.points_core;
    rc_client_achievement_list_t *list = rc_client_create_achievement_list(g_client, RC_CLIENT_ACHIEVEMENT_CATEGORY_CORE, RC_CLIENT_ACHIEVEMENT_LIST_GROUPING_PROGRESS);
    for (uint32_t b = 0; list && b < list->num_buckets; ++b)
        for (uint32_t i = 0; i < list->buckets[b].num_achievements; ++i)
        {
            const rc_client_achievement_t &a = *list->buckets[b].achievements[i];
            v->entries.push_back({a.id, a.points, a.title ? a.title : "", a.description ? a.description : "", a.measured_progress, a.measured_percent,
                                  a.unlocked != RC_CLIENT_ACHIEVEMENT_UNLOCKED_NONE, a.type == RC_CLIENT_ACHIEVEMENT_TYPE_MISSABLE});
        }
    if (list)
        rc_client_destroy_achievement_list(list);
    return v;
}

bool takeNote(Note &note)
{
    const std::unique_lock<std::recursive_mutex> lock(g_mutex, std::try_to_lock);
    if (!lock.owns_lock() || g_notes.empty())
        return false;
    note = std::move(g_notes.front());
    g_notes.pop_front();
    return true;
}

void stop()
{
    for (int i = 0; i < 30; ++i)
    {
        {
            const std::lock_guard<std::mutex> lock(g_netMutex);
            if (g_busy == 0u)
                return;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    std::fprintf(stderr, "[achievements] the site did not answer in time: an unlock of the last moments may be missing\n");
}
} // namespace toa::achievements
#else
namespace toa::achievements
{
void install(PS2Runtime &, const std::filesystem::path &) {}
void idle() {}
std::shared_ptr<const View> view()
{
    auto v = std::make_shared<View>();
    v->message = "On Windows with the USA disc only.";
    return v;
}
bool takeNote(Note &) { return false; }
void stop() {}
} // namespace toa::achievements
#endif
