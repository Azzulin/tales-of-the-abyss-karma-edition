#pragma once

// The quick menu (docs/fork/retroachievements.md): F1, or SELECT + START held for a second, over the standing game: the achievements,
// the journal, the music, the quick save state and the port's settings, which those buttons open directly when the menu is left out
// ([Game] QuickMenu = 0, TOA_QUICK_MENU=0). Also the notes of the achievements in the picture's corner. Main thread.
namespace toa::quick_menu
{
void installUi(bool nativeRenderer); // after the settings panel and the journal: it stands in front of both
} // namespace toa::quick_menu
