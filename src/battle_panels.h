#pragma once

class PS2Runtime;

// Battle 2D at a wide picture (from the owner's earlier port). The widescreen squeezes the game's 2D into the 4:3 middle
// (widescreen.h); the battle keeps panels it is not showing (the strategy label, the target's name) just outside the 4:3
// screen and slides them in, so squeezed they would sit in the side bands. Here such a piece is pushed out of the
// picture while it rests outside, and fades while it crosses the edge. The wave that covers the screen at a battle's end
// grows from one side: it is drawn whole from its first strip. Damage numbers, names and status over the fighters are left
// to the widescreen (their projection is already the 4:3 one).
//
// Hooks RwIm2DRenderPrimitive 0x1BD2A8 and RwIm2DRenderIndexedPrimitive 0x1BD318 (install after title_scene). k: the
// picture's width over the 4:3 one (1: off, nothing is bound).
namespace toa::battle_panels
{
void install(PS2Runtime &runtime, float k);
}
