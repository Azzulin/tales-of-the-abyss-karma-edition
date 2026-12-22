#pragma once

class PS2Runtime;

// Study (docs/fork/god-generals.md): the player holds an enemy fighter with the pad. Off unless TOA_PLAY_ENEMY is set. USA release only.
//
// TOA_PLAY_ENEMY=N: the Nth enemy of each battle (0: the first) is set to the game's manual control on pad 1 and the party to its AI. The game's own code
// then walks, runs, jumps, guards and steps back with it; the attack and arte buttons ask for one of the enemy's own moves, by the left stick or the
// d-pad: attack (none, side, down), arte (none, side, up, down), and both with L1 held: more artes.
namespace toa::battle_general
{
void install(PS2Runtime &runtime);
}
