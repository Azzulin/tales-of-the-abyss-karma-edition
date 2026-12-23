#pragma once
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <vector>

// Where the story goes on, read from the game's own scripts (docs/fork/guide.md).
//
// Every map's package holds a script (SB7) for a small stack machine. A function bound to a trigger (someone to talk to,
// something to examine, an area to walk into) compares the story's progress (script variable 0x88, 1EEESSS: episode and
// step), plays its scene and sets the next step; another leads to another map. Walking all of them once gives, for each
// step, the places that bring the next one, and the graph of maps. Nothing of it is stored in the repository: the index is
// made from the player's disc on a thread of its own and kept next to the saves.
namespace toa::story_index
{
enum Trigger : uint8_t { Arrival = 0u, Talk = 1u, Examine = 2u, Area = 3u };

struct Goal // what brings the story from one step to the next
{
    int32_t map = 0;
    uint8_t trigger = Arrival;
    uint16_t id = 0u;    // of the character, object or area
    uint32_t next = 0u;
    bool operator==(const Goal &) const = default;
};
struct Exit // a way out of a map, valid in a range of steps
{
    int32_t map = 0;
    uint8_t trigger = Area;
    uint16_t id = 0u;
    int32_t to = 0;
    uint32_t first = 0u, last = 0u;
};
struct Place // an entrance on the world map; id as in the world map's triggers
{
    uint16_t id = 0u;
    float x = 0.0f, y = 0.0f, z = 0.0f;
    std::string name;
};
// ---- For the side quests: the scripts of the events that give their rewards, and of those that set what they ask for.
struct Op
{
    uint32_t op = 0u, a = 0u, b = 0u, c = 0u;
};
struct Function
{
    uint32_t arguments = 0u;
    std::vector<Op> code;
};
struct Event
{
    int32_t map = 0;
    uint8_t trigger = Arrival;
    uint16_t id = 0u;
    uint32_t function = 0u;
    std::vector<uint16_t> rewards;  // rows of quest_journal::table()
    std::vector<uint16_t> sets;     // flags it can set
    std::vector<uint16_t> asks;     // flags it or what it calls tests
    std::vector<uint32_t> steps;    // steps of the story it names
    uint32_t main = 0u;             // the map's main function, which puts the character or area there (asks and steps include its),
    std::vector<uint32_t> placers;  // through these functions; none: not known to be put there by it
};
struct Index
{
    std::map<uint32_t, std::vector<Goal>> goals; // by step
    std::vector<Exit> exits;
    std::vector<Place> places;
    std::vector<uint32_t> steps; // every step, in order
    std::vector<std::string> areas; // by map: the area code its package begins with (not kept in the file)
    std::vector<Event> events;
    std::map<int32_t, std::map<uint32_t, Function>> code; // by map and function
};

// The world map's scripts by map id; 8001 is 8000's other state and shares its script.
constexpr int32_t kWorld = 8000, kWorldEnd = 8010;
int32_t worldScript(int32_t map); // 8000, 8002, 8003 or 8004

// Reads or makes the index on a thread of its own; `names` are the maps' package names by id (from the game's table).
void start(std::filesystem::path cache, std::vector<std::string> names);
const Index *get(); // null until it is there
} // namespace toa::story_index
