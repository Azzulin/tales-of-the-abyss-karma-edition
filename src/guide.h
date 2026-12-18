#pragma once
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "side_quests.h"

class PS2Runtime;

// The guide (docs/fork/guide.md): where the story goes on, a marker on the way there, and a journal over the game.
// What comes next and how the maps hang together is in story_index.h; this module reads the game as it runs (the map, the
// step of the story, the party, the triggers and characters placed on the map, the camera) and finds the way.
// USA release only.
namespace toa::guide
{
struct Chapter // of the game's own Synopsis, as far as the story has come
{
    std::string title;
    std::vector<std::string> parts;
};
struct Story // changes with the story or the map, not every frame
{
    uint32_t step = 0u;
    int32_t map = 0;
    std::string here;               // where the party is
    bool known = false;             // the index is there: without an objective the story goes on by itself
    std::string objective;          // one line: what to do next
    std::vector<std::string> route; // the places on the way, the last one the goal
    std::vector<Chapter> chapters;
};
enum class Mark : uint8_t { None, Way, Talk, Spot };
struct View // a copy a frame; any thread
{
    std::shared_ptr<const Story> story; // null: no story running
    std::shared_ptr<const side_quests::List> sides; // null until they are known
    struct Side // a place on this map with something open, or that a side quest needs next
    {
        uint16_t quest = 0u; // in sides
        float at[3]{};
        float distance = 0.0f;
    };
    std::vector<Side> sidesHere;
    bool roaming = false;               // the party can be moved: markers show
    bool world = false;                 // on the world map
    Mark mark = Mark::None;
    float camera[16]{}; // world to screen: x' = x / z, 0..1
    float at[3]{};      // the mark
    float distance = 0.0f;
    std::string label;  // what is behind it
};
View view();
std::string placeName(int32_t map); // as the game shows it; main thread or the game's

void install(PS2Runtime &runtime, std::filesystem::path dataDir);
void installUi();
} // namespace toa::guide
