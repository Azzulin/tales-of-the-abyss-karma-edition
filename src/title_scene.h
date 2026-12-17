#pragma once

class PS2Runtime;

// The Karma Edition title screen: Luke and Asch over the sea by night in Tataroo Valley (gle_d00), where the story starts,
// with "meaning of birth"; the name under the logo is a replacement picture (TOA_TITLE_LOGO_PACK, src/render/title_logo.h,
// made by tools/karma_logo.py). Everything else comes from the player's disc. USA release only.
//
// On by default: [Game] KarmaTitle = 0 in toa.ini or the settings panel switch it off, TOA_TITLE=original or karma decides
// for one run. For trying other scenes: TOA_TITLE_MAP=NAME (a map of TO7MAP.CVM without its extension) loads that map
// behind the title's menu; TOA_TITLE_CAMERA=X,Y,Z,X,Y,Z[;...] puts its camera there (position, then the point it looks at;
// several views take turns, TOA_TITLE_CAMERA_FRAMES each, default 20); TOA_TITLE_LUKE=X,Y,Z,ANGLE and
// TOA_TITLE_ASCH=X,Y,Z,ANGLE place them (degrees).
//
// Hooks (install after fast_load, which replaces the map load first): the map load 0x217380, a character's place, draw
// and destroy (0x20B2A0, 0x20B080, 0x20B5F0), the camera's look-at 0x32D6C0 and RwIm2D's primitive 0x1BD2A8.
namespace toa::title_scene
{

void install(PS2Runtime &runtime);

// Which title shows the next time it opens. Any thread. Ignored when TOA_TITLE or TOA_TITLE_MAP decided it.
void setKarma(bool on);
bool karma();

} // namespace toa::title_scene
