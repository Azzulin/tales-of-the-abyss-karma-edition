#pragma once

class PS2Runtime;

// Free run in battle without holding its button (toa-recomp's plan, section 6 group A). The left stick runs freely, the
// d-pad keeps the line: the game's mover (BTL 0x663EA0) takes its free run branch when the free run mask (battle state
// +0x22BE, L2 by default) is held, then reads the d-pad or, failing that, the left stick (dead zone 0.5). For a character
// the player controls, while the left stick is tilted past that dead zone, no d-pad direction is held and attack, arte and
// guard (+0x22B0, +0x22B2, +0x22B4) are let go, the mask is held for that call. So a press of attack, arte or guard, a d-pad
// step, jump (d-pad up), backstep and magic guard go through the game's own code as before; stick up runs away from the
// camera instead of jumping. The AD skill Free Run (5) is not needed while this is on (its check at 0x664260 answers yes).
//
// On by default: [Game] FreeRun = original (or TOA_FREE_RUN=original) gives the game's own rule back. USA release only.
namespace toa::battle_free_run
{
void install(PS2Runtime &runtime);
}
