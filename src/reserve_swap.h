#pragma once

class PS2Runtime;

// Reserve swap in battle (toa-recomp's plan, section 6 group C; docs/fork/reserve-swap.md). Replaces the character in one
// party slot by another, in the middle of a fight, reusing the same actor and the same model slot: the old model instance
// and animations are destroyed with the game's own calls, the newcomer's battle file is read from the disc image by the
// host and unpacked into one heap block, registered as the battle's loader does (0x68B330), and the actor is bound to it
// again (0x667DB0, 0x668010). All of it runs in one frame, from the battle's frame dispatcher (BTL 0x64FBB0) in the fight
// state (6), before that frame's logic.
//
// First step: started from the pad FIFO, "!cmd swap SLOT ID" (party slot 0..3, character id 1..7). Weapons are not
// swapped yet. USA release only.
namespace toa::reserve_swap
{
void install(PS2Runtime &runtime);
}
