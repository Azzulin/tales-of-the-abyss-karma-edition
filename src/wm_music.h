#pragma once

class PS2Runtime;

namespace toa::wm_music
{
    // GitHub issue 11 (wm-music-1213): from the Katsbert ferry to the fall of Akzeriuth, leaving a town (Desert
    // Oasis, Baticul, ...) for the world map keeps that town's track instead of the world map theme. A world map
    // entry plays script variable 0x152 / 0x153 / 0x154 (by vehicle) through sub_00337940; in that stretch of the
    // story the scripts leave all of them 0, and id 0 is not in the stream table, so the play does nothing and the
    // old track goes on - a retail bug. The fix plays the world map theme (2 / 8 / 7, what the variables hold before
    // the stretch) instead, only in that stretch (story variable 0x88) and only for the world map code's call. It
    // writes no game state, so saves stay as on the console. On by default; TOA_WM_MUSIC_FIX=0 turns it off.
    void install(PS2Runtime &runtime);
}
