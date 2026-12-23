# Automatic and faster dialogue

Asked for by the owner on 2026-12-23, as other games of the series have it. `[Game] Dialogue = 0` leaves it out.

| Button, in a scene or a talk | What |
|---|---|
| **SELECT** (a tap) | automatic lines on or off; kept in `toa.ini` as `DialogueAuto` (0 at first) |
| **R2**, held | the scene at three times its speed, without sound, its lines not waiting |

## How it works

`src/dialogue_flow.*`. Every line of talk of the game's 599 scripts waits the same way: `3F3(3, 0)`, 112,963 times. The window it waits for
(manager `*(field + 0xEC)`) has a state at +0x3A0: 1 opens, 2 writes, 3 the page is written, 4 closes, 5 closed; +0x3A4 counts the fields in it.
In state 3 the game looks at the button, and at **the word 0x5D7C10**: when it is not 0, a finished page is turned (or the window closed)
after that many fields. Only a script command could set it (0x2A4A84), and no script does. The port writes it before each step of a window
(0x2A37D0) and puts 0 back after it, so everything else about lines, pages and what follows is the game's.

- **How long a page stays**: with a voice, until it has ended and 24 fields more (the player at `g_Sys + 0x11C`, its state read as `ADXT_GetStat` does:
  3 and 4 play, **5 is the end**, and it stays 5 until the next line);
  without one, 30 fields and 1.7 for each letter of the page (`0xC` in the text begins the next page), 45 at least.
- **Where**: `cutscene_skip::talk`: a cutscene or a talk holds the field. Not in menus, not while a question waits for its answer (wait type 0x16), not in a
  puzzle that reads the pad. Skits and movies keep the game's way.
- **R2** is `ps2x::ff` with a speed (`setScene`, `kSceneSpeed`): the scheduler waits a third of a field after each vblank. Backspace is still as fast as the PC can.
- The game's own L2 also closes a line, as Cross does.

Tests: `TOA_DIALOGUE=0`, `TOA_DIALOGUE_AUTO=1`, `TOA_DIALOGUE_LOG=1` (each page: how long it stays, whether its voice was heard).
