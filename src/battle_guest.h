#pragma once
#include <array>
#include <cstdint>

class PS2Runtime;

// A God-General on the party's side, in the player's hands (docs/fork/god-generals.md). USA release only.
//
// The game loads the fighter as an enemy, with their own file of moves. As the battle opens they leave the enemies' order for the party's:
// the game's code reads sides and targets from those two lists, so that from then on their shots and spells hit the enemies, the
// HUD shows them, and the battle is won and lost with them. The party member whose place they take is out of the field until the end.
namespace toa::battle_guest
{
struct Plan
{
    // Numbers of the fighters in BTL_ENM.BIN. The first `allies` of them fight on the party's side: the first is the player's, the
    // others fight by their own enemy's AI, behind whoever else the line-up has.
    std::array<uint16_t, 8> fighters{};
    uint32_t count = 0u, allies = 1u;
    bool noEscape = true;
};
void stage(const Plan &plan); // for the next battle that begins; EE thread
void clear();                 // that battle is not coming

// While the fight lasts: the player's guest (an actor), or 0.
uint32_t fighter();
// The one of the enemies' order as it is now (0: the first), or 0.
uint32_t enemy(uint32_t index);
uint32_t ally(uint32_t index); // of the plan's allies after the first

void install(PS2Runtime &runtime);
} // namespace toa::battle_guest
