#pragma once
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

class PS2Runtime;

// RetroAchievements (docs/fork/retroachievements.md): the site's own set for the game, followed by its library, rcheevos, with the
// running game's memory. Casual mode only, as the site asks of ports. Nothing happens until the player has signed in in the launcher.
// Off with [Game] Achievements = 0 (TOA_ACHIEVEMENTS=0), and in every run with test switches or a cheat: those change the game's memory.
namespace toa::achievements
{
enum class Status : uint8_t
{
    Off,       // left out of this run; View::message says why
    SignedOut, // nobody signed in in the launcher
    Waiting,   // for the site
    On,
    Aside,  // a side story's memory is lived: its story is not the game's
    Failed, // View::message
};
struct Entry
{
    uint32_t id = 0u, points = 0u;
    std::string title, description, progress; // progress: "3/10", or empty
    float percent = 0.0f;
    bool unlocked = false, missable = false;
};
struct View
{
    Status status = Status::Off;
    std::string message, user, game;
    uint32_t unlocked = 0u, count = 0u, points = 0u, allPoints = 0u;
    std::vector<Entry> entries; // those unlocked last, then by the site's order
};
struct Note // for a corner of the picture
{
    std::string title, text;
    uint32_t points = 0u;
    bool unlock = false;
};

void install(PS2Runtime &runtime, const std::filesystem::path &dataDir);
// Main thread, while the game stands still behind a menu: answers of the site are taken, the connection is kept.
void idle();
std::shared_ptr<const View> view(); // made anew; any thread
bool takeNote(Note &note);          // any thread
void stop();                        // the program ends: a last unlock is given a few seconds to go out
} // namespace toa::achievements
