#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

// Side quests (docs/fork/guide.md): which are open, what comes next, until when.
//
// Nothing is copied from a guide. story_index.cpp keeps the scripts of the conversations and places that give a reward and of
// those that prepare them. Here they are followed as the game would follow them, with the state of the running game (its flags,
// variables, titles and the story's step), without touching it: what comes out tells whether the reward can be had now, what has
// to happen first, and, with a later step of the story put in, when it is over.
namespace toa::story_index
{
struct Index;
}

namespace toa::quest_journal
{
struct Text
{
    uint32_t function, a, b; // what the scripts call to give it
    const char *title, *reward, *hint;
    const char *about = nullptr; // what it is about, for the port's own
};
const std::vector<Text> &table();

struct State // of the running game, copied
{
    uint32_t step = 0u;
    int32_t map = 0;
    std::vector<uint8_t> flags;     // bits
    std::vector<int32_t> variables; // by number
    std::vector<uint32_t> titles;   // bits by character (0: Luke)
    uint32_t recipes = 0u;          // bits
    std::vector<uint8_t> items;     // how many, by item
    bool same(const State &o) const { return step == o.step && flags == o.flags && titles == o.titles && recipes == o.recipes; } // variables change all the time
};

enum class Status : uint8_t
{
    Open,    // it is known what to do now
    Unready, // its time, but something else has to happen first
    Later,   // the story has not come to it
    Done,
    Missed,
    Unknown
};
struct Where
{
    int32_t map = 0;
    uint8_t trigger = 0u;
    uint16_t id = 0u;
};
struct Quest
{
    const Text *text = nullptr;
    Status status = Status::Unknown;
    bool last = false;         // the place(s) below give the reward; else they come first
    std::vector<Where> where;  // where to go now
    uint32_t until = 0u;       // the step of the story it is over with, 0: none
    uint32_t left = 0u;        // events of the story until then
    bool soon = false;         // few
};
using List = std::vector<Quest>;

// Any thread. The list for this state is made on a thread of its own; get() has the newest one, null until the first
// of this game is made (some seconds).
void update(const State &state);
std::shared_ptr<const List> get();
} // namespace toa::quest_journal
