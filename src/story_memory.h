#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "battle_guest.h"

class PS2Runtime;

// A side story that is lived as a memory (asch_story.cpp, legretta_story.cpp; docs/fork/asch-story.md, legretta-story.md): the scenes are
// the scripts' (script_events), and this is the port's side of them. When a memory begins, the game is kept as it is (what a save
// holds); it is lived with one character alone, as strong as Luke; its battles are started from the field and made for one; when it ends
// or is let go of, the game is put back. A save made meanwhile holds the game from before it. USA release only.
namespace toa::story_memory
{
// Script variables no script of the game uses (0xE01 to 0xFFF; 0xF00 is the mirror quest's light). One memory at a time: shared.
constexpr uint32_t kState = 0xF10u; // 0 none; 1 the port keeps the game as it is (then 2); 2 the memory is lived; 4 make its character as strong as
                                    // Luke, and alone (then 2); 5 HP and TP full (then 2); 6 it ends: the port puts the game back (then 7); 7 back
                                    // in the present, whose scene goes on (then 0); 8 it is let go of before its end: the game put back, nothing lived (then 0)
constexpr uint32_t kStage = 0xF11u; // how far the memory is
constexpr uint32_t kFight = 0xF12u; // a battle of the story's (Battle::number): the port starts it from the field, then 0
constexpr uint32_t kLight = 0xF13u; // the port's light: 1 the waves gather, 2 the light opens
constexpr uint32_t kAnswer = 0xF14u;
constexpr uint32_t kAfter = 0xF15u; // the scene that goes on after the battle the port starts: kFought + n until it is over, then n (won) or
                                    // kLost + n (lost or fled from), written by the port back on the field
constexpr uint32_t kWhich = 0xF16u; // which story: Story::number
constexpr uint32_t kThought = 0xF17u; // what was chosen in it and still counts in the present (kept when the game is put back)
constexpr uint32_t kLost = 20u, kFought = 40u;

struct Battle
{
    uint32_t number = 0u;                  // what the scene writes to kFight
    uint32_t formation = 0u, stage = 0u, music = 0u; // the game's; music 0: the usual
    float health = 1.0f, strength = 1.0f;  // of the enemies' HP and attacks, once brought to the character's level
    bool mayEndEitherWay = false;          // lost or won, the story goes on the same
    battle_guest::Plan guest;              // count 0: the party's own fighter
};
struct Test // where TOA_<NAME>_TEST=N begins
{
    int32_t map = 0;
    float x = 0.0f, y = 0.0f, z = 0.0f, facing = 0.0f;
    uint32_t stage = 0u, after = 0u;
    bool lived = true; // false: before the memory, in the present
};
struct Story
{
    uint32_t number = 0u;
    std::string name;         // for the log and the tests' variable
    uint32_t seen = 0u;       // the flag set when it was lived
    uint32_t firstStep = 0u;  // the story's step from which it can be (tests of the present)
    uint32_t firstFlag = 0u;  // the same: a flag it asks for, or 0
    uint32_t then = 0u;       // the story's step while it is lived
    std::vector<int32_t> maps; // where the light is drawn
    std::string walker;       // the file that takes Asch's place on the maps (npc/..., 15 letters at most); empty: himself
    std::string shown;        // the character's name in the menus and battle results (15 letters at most); empty: Asch
    std::vector<Battle> battles;
    std::vector<Test> tests;
    std::vector<uint32_t> testFlags; // tests of the present: more flags the game has by then
};
void add(Story story); // before install

bool active(); // a memory is being lived (any thread; a snapshot of a flag)

void install(PS2Runtime &runtime);
} // namespace toa::story_memory
