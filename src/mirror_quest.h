#pragma once
#include <cstdint>

class PS2Runtime;

// The side quest "The other half of the note" (docs/fork/mirror-quest.md): Luke makes his peace with being a replica, in his old room
// and at the machine he was made in, and learns "Mirror Resonance" (battle_roster.h). USA release only.
namespace toa::mirror_quest
{
// The game's own flags (saved with the game), of numbers no script uses.
constexpr uint32_t kBegun = 3200u, kLearned = 3201u;
// The steps of the story it can be played in: from the last episode before the Absorption Gate until Asch's duel with Luke in Eldrant.
constexpr uint32_t kFirstStep = 3030000u, kLastStep = 4039119u;
constexpr int32_t kRoomMap = 103, kMachineMap = 110;
constexpr uint32_t kSwords = 2390u, kMachine = 1900u; // what starts each part: a thing to talk to, an area

void install(PS2Runtime &runtime); // before script_events::install
} // namespace toa::mirror_quest
