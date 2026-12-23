#pragma once

#include <cstdint>

class PS2Runtime;

namespace toa::cutscene_skip
{
    // Remaster-style cutscene skip (cutscene-skip-1214, GitHub issue 11). In an event cutscene (the game's own busy
    // predicate sub_00216A90 with the event lock bit, native 0x405) or a movie (mode 5), holding Triangle
    // for 2 s fills a ring at the bottom right; releasing early cancels it. When it completes:
    //  - a cutscene runs to its end at full speed (ps2x::ff skip: no pacing, presents ~10/s under a covered screen,
    //    native draws dropped, sound muted), message windows closed with confirm presses; every script line still runs,
    //    so story variables, items and unlocks are as after watching it. It stops at a choice (never answered for the
    //    player), a script that reads the pad, a battle, a skit, the camp menu, free control, the world map or after 10 minutes
    //    (it is not cancelled once it runs);
    //  - a movie gets the game's own Start skip (its "may skip" byte 0x5D66EC set first; retail allows it only after
    //    the game is cleared).
    // Skits are left alone: Triangle reaches the game, no ring, and the game's own Start skips them.
    // Triangle is kept from the game while it is held in those scenes, so the held button never opens the camp menu
    // when the cutscene ends. On by default; TOA_CUTSCENE_SKIP=0 (toa.ini [Input] CutsceneSkip=0) leaves it out,
    // TOA_CUTSCENE_SKIP_DISCARD=0 keeps the native renderer drawing while it skips.
    // `nativeRenderer`: the native renderer runs (the only one whose draws may be dropped).
    void install(PS2Runtime &runtime, bool nativeRenderer);

    // The scene is an event cutscene by the same test the skip uses: the event lock bit on a loaded field map, not the
    // title, and no select window is open. Plain talks and shops do not set the bit. For the autosave (src/autosave.cpp); works with the skip off.
    bool inEventCutscene(const uint8_t *rdram);

    // For the lines of talk that go on by themselves (src/dialogue_flow.cpp); works with the skip off. scene: a cutscene or a talk holds
    // the field, no menu is open, nobody is asked anything and no script reads the pad (puzzles). message: a script waits for a window to close.
    struct Talk
    {
        bool scene = false, message = false;
    };
    Talk talk(const uint8_t *rdram);

    // A skip runs (EE thread state, read anywhere): the field runs several updates per game frame, so the game's clocks
    // move by more than one frame's worth between two frames.
    bool skipping() noexcept;

    // How many runs have stopped since the start (EE thread state, read anywhere): a run can begin and end within one
    // game frame, so skipping() alone does not show it to a check made once a frame (src/autosave_card.cpp).
    uint32_t runsEnded() noexcept;

    // What the screen shows (main thread, read by the port overlay every host frame).
    enum class Show : uint32_t
    {
        None,     // nothing
        Ring,     // the ring filling (progress 0..1)
        Skipping, // screen covered + "Skipping..." (the skip runs, or its last frames are still being drawn)
    };
    struct Ui
    {
        Show show = Show::None;
        float progress = 0.0f;
    };
    Ui ui() noexcept;
}
