# New events in the game's maps

Since 2026-12-21. `src/script_events.*` adds functions to a map's own script (SB7, see [guide.md](guide.md)), so that new scenes run on the
game's interpreter with its dialogue boxes, characters, cameras, music and faces. First user: [mirror-quest.md](mirror-quest.md).

## How it gets in

`0x22B510(manager, scene, script)` takes in a map's script; the manager keeps it at +0x6654. The hook makes a longer copy with the game's `malloc`
and passes that. All in it are offsets: the functions' table from the start (+0x30), code from +0x48, texts from +0x50. New code and texts
go after the original; the table is copied behind them with the new entries. `0x22AE90` (the manager goes) frees the copy; +0x18 of the header
marks it as ours. A script is recognised by its function count, code size and text size; any other one is left alone.

- **`entered`**: a function of the map that only returns 0 and is called once by the main function as the map is entered. It runs `onEnter`
  instead, which puts the event's object or area there. Every map has several (what puts characters, areas, objects).
- **`triggered`**: started by the game when one speaks to that character (1), examines (2) or walks into that area (3).
- Library functions 0 to 221 are the same in every map; from 222 on they differ.

## Instructions, beyond those in guide.md

Pushed constant: `2, 1, value, 2` integer, `..., 3` float; `2, 2, offset, 0` text (from the texts' start); `2, 5D, 0, 4n` an entry of text
table n, its index taken from the stack. `5..9` + - * / %, `1B` and, `1C` or, `22` a variable's address for += .
In a text: `\n` line, `\f` next page, `08` and four bytes the voice. Lines of about 40 letters, three to a page.
Variables 0xE01 to 0xFFF and flags 2034 to 3299 are in no script (all 599 looked through); taken by this fork: variables 0xF00 and 0xF10 to 0xF15, flags 3200 to 3202.

`tools/sb7.py extract IMAGE FOLDER` writes every script as text in half a minute: the way to find a scene to learn from, a map's empty functions, a free number.
`tools/play_plan.py` plays the new one (`warp`, `pos`) and takes its pictures.

| Command | What |
|---|---|
| `405`, `406` | the player cannot move, can again (library 23 and 24 do it with the fades) |
| `46E(id)`, `42C(file)`, `42D(motion)` | a party member's model, another model, a motion; kept in a variable |
| `419(who, x, y, z, facing, model, 0, 0)` | puts a character there. **Again with the same id makes a second one**: `41C(who)` first |
| `419(who, ..., 11, 0, 0)`, `426(who, 17, 5)` | something invisible one can examine |
| `426(who, 9, 1)`, `426(who, 10, 1)` | no ground under them |
| `421(who, 0, x, y, z, speed)`, `3F3(5, who)` | walks there; wait for it. **Never arrives when something is in the way**: use `3F2(frames)` |
| `41E`, `4A0(who, at, 0)`, `4A9(-1111, who, sign, frames)` | turns, looks at, sign over the head (0 "...", 5 "!") |
| `436(who, motion, 0, blend, 1)`; motion 0 | plays a motion; stands |
| library `194(who, name)`, `195` | eyes, mouth (`EYE_LAUGH00`, `MOUTH_PAIN49`...) |
| `402(3, 80000000, x, y, z, frames, 0)`, `402(14, 80000000, down, facing, 0, frames, 0)` | camera; `3F5(80000)`, `402(0,0,1,0,0,0,0)` before a cut, `3F3(10, 0)` after |
| `3F4(20, distance)` | the nearest the camera draws: 150, for close pictures 50 (else the face is cut away) |
| `434(0, 0, place, who, name, text)`, `453(0, 1, 1, name, text)`, `453(0, 7, 6, name, text)` | says; thinks; a voice in Luke's head. `3F3(3, 0)` waits for the button |
| `453(0, 0, 3 or 128, "", text)` | the "Notice" window |
| `3ED(id, x, y, z, x, y, z, height)`, `3F1(id)` | a line to walk over; takes it away |
| `40B(flag)`, `40D(flag)` | sets, tests a flag |
| `412(who)` | who is shown on the map. Library 23 calls `412(1)` (Luke) and 24 undoes it (`412(999999)`): with another leader, call it again before a map change (`403`) or a battle in the scene |
| `45C(61, 0)` | loads the battle's portraits again (after flag 2003: Asch in Luke's place) |
| `41B(id)` | not 0 when that character is there |
| `433(-1, r, g, b)` | the ambient light of the map and its characters (0.2 at the Radiation Gate's landing: people nearly black, 0.45 for a scene) |
| library `16`, `17`, `215(number, volume, frames)`, `217`, `218`, `219` | fade out, in; music; the map's music steps back, comes back |

Facing: atan2(x, z) in degrees, 90 is +x. A map's ground that has not been walked to is not drawn: black. `TOA_EVENTS_LOG=1` logs the copies freed.
