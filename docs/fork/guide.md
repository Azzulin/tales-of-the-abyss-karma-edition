# The guide: where the story goes on

Since 2026-12-18. A marker in the world leads to the next event of the story, a line tells a new goal, and **L3** opens a journal. Nothing
was written by hand: the goals, the ways between the maps and the journal's text come from the game.

## The scripts (SB7)

Every map's package (`TO7MAP.CVM`, SLZ, then `FPS2`: +4 entries, +0x38 {offset, size, extension} each) has a script, extension `sb7`; the world
map's are `FIELD00..03.SB7` in `TO7ROOT.CVM`. Header: +0x28 number of functions, +0x30 their table, +0x48 the code, +0x50 its end and the strings.
A function is 40 bytes: +4 arguments, +0x10 offset in the code, +0x14 instructions, **+0x20 what triggers it** (1 talk to a character, 2
examine, 3 walk into an area, 0 none) and **+0x24 the trigger's id**.

An instruction is four words. The interpreter is `0x21DE00` (operations by the table at 0x573500), a stack machine:

| Op | Meaning |
|---|---|
| 0, 1 | push a variable's value, its address: {variable, 1, 0x22}. **0x88 is the story's step**, 1EEESSS (episode, step) |
| 2 | push a constant (a = 1: an integer in b) |
| 3 | end of a statement; 4 assignment; 0xA minus |
| 0xB | compare: a = 24 ==, 25 !=, 26 <, 27 <=, 28 >, 29 >= |
| 0xC, 0xD | return, jump (c: offset from the function's start) |
| 0xE, 0xF | jump when false, when true; with b = 1 the value stays on the stack for the next one (a chain of "and", of "or") |
| 0x21 | not |
| 0x10 | call the function at table offset c |
| 0x12, 0x14, 0x15, 0x16, 0x13 | switch: subject, case, case range, default, end |
| 0x3ED and up | the game's commands (a: number of arguments), dispatched by `0x269730`, table at 0x576780 |

Commands used here: `0x3ED`, `0x3EF` and others declare a trigger area (id, points, height); `0x403` changes the map (map, x, y, z, facing; for the
world map 8000 and an entrance); `0x4AE` goes to another layer of the world map (8002, entrance).

## The index (`src/story_index.*`)

Each function with a trigger, and those that run when a map is entered, are followed at every step of the story: comparisons with the step are
decided, at any other condition both ways are taken. That gives what sets the next step, and where each exit leads in which
steps. For a step, the goal is the smallest next one; scenes that would play over many steps only count when nothing nearer does.

In the USA game: 607 steps, 2,136 ways, 175 entrances on the world map (`FD_COLI_DATA.CB7`, 212 bytes each: name, +0x80 id, +0x8C position).
From the first step the goals lead on without a gap to 4039090, in the last dungeon. A way over the maps exists from each goal
to the next for 543 of 590; most others are moves the story makes by itself (the Tartarus, the Albiore).

Made once on a thread of its own from the player's disc (about 7 s beside the running game), then kept as `guide.idx` next to the program
(or in `PS2X_DATA_DIR`). Delete it to make it again; a change in how it is made needs a new `kVersion`.

## Reading the running game (`src/guide.cpp`)

| What | Where |
|---|---|
| Step | `*(0x5F4FC0) + 0x88 * 8 + 4` |
| Map; its names | `0x5D7AE0` (8000.. the world map); `*(0x5D7B10)` + map * 20: package, +4 shown name |
| Scene | `*(0x5D7AE4)`; +0x25C the trigger table (+8: 80 entries of 52 bytes: type, 3 or 100 with a prompt, 0x80808080 free; id; +0xC shape: 2, 3, 4 points or a circle's centre; +0x18 points, s16), +0xC0 the objects (list of {object, order, previous, next}; object +0x14 id, +0x18 position) |
| The party can walk | `0x21BAF0(player)` runs every such frame (field), `0x685FF0` on the world map; party there `*(0x5D9008) + 0x574` |
| Camera | `*(g_Sys + 0x74)`, its matrix at +0x20: x' = x / z from 0 to 1 over the whole picture, also when widened |
| Synopsis | `0x5406D0`: 114 chapters {title, condition, parts {., ., first step, last step, text}}; steps with bit 31 set |

The way is the shortest over the exits open at this step, the world map counting as three maps. The marker stands at the goal, or at the exit
towards it; out of sight it becomes an arrow at the picture's edge. It shows only while the party can walk.

## The journal (`src/guide_ui.cpp`)

The game stands still behind it (`ps2_hold.h`, as behind the settings panel, whose input it shares and passes on). "What is next" has the goal, the way
there and the newest part of the Synopsis; below are its chapters, the newest first, only as far as the story has come.

`[Game] Guide = 0` (`TOA_GUIDE=0`) turns all of it off. `TOA_GUIDE_LOG=1` logs each plan.

## Not done

- **Side quests.** Their progress is in script variables and flags other than 0x88, which the walker takes as unknown. The same scripts hold them:
  next is to list what each trigger sets and needs, then a list of quests with their start and the step that closes them.
- The speaker's name in "speak with the marked person"; a mark on the world map's small map.
