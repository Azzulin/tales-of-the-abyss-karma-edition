# The guide: where the story goes on

Since 2026-12-18. A marker in the world leads to the next event of the story, a line tells a new goal, and **L3** opens a journal. Nothing
was written by hand: the goals, the ways between the maps and the journal's text come from the game.

`tools/sb7.py` writes all of them out as text.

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
world map 8000 and an entrance); `0x4AE` goes to another layer of the world map (8002, entrance); on the world map itself `0x4B9` does.

## The index (`src/story_index.*`)

Each function with a trigger, and those that run when a map is entered, are followed at every step of the story: comparisons with the step are
decided, at any other condition both ways are taken. That gives what sets the next step, and where each exit leads in which
steps. For a step, the goal is the smallest next one; scenes that would play over many steps only count when nothing nearer does.

In the USA game: 607 steps, 2,156 ways, 175 entrances on the world map (`FD_COLI_DATA.CB7`, 212 bytes each: name, +0x80 id, +0x8C position).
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
there and the newest part of the Synopsis; then come the side quests (open, not ready, done and missed), the music ([music-player.md](music-player.md)) and the Synopsis' chapters, the
newest first, only as far as the story has come. The side quests are asked for at each picture, not taken from the view, which stands still too: "..." until they are counted. Up and down choose, left and right turn the page, circle closes; on Music right goes in and circle comes back.

`[Game] Markers = 0` and `Journal = 0` (`TOA_MARKERS=0`, `TOA_JOURNAL=0`) turn one of the two off, `Guide = 0` (`TOA_GUIDE=0`) both. `TOA_GUIDE_LOG=1` logs each plan.

## Side quests (`src/quest_journal.*`)

`quest_journal.inc` is the only part written by hand: 108 rows {library function, a, b, title, reward, hint}. The reward is what the scripts give by
a call that can be recognised: a title (75: character, title), an arte (85), a recipe (126), an item (58, 66), gald (62). The text is ours;
where, when and whether come from the scripts.

The index keeps the scripts of the 216 events that give such a reward or set a flag another of them asks for. A thread at the lowest priority
follows them with the running game's own state (1.2 to 1.4 s after loading the
owner's save, 7.7 to 8.6 s before 2026-12-22, and most often under 0.5 s when a flag changes: what an event did with the same flags is kept; the flags are
looked at twice a second). The lists are the same as the slow count's in 71 states of the story. It costs no picture: counting again and again while walking, 60.0 a second, the longest
17.5 ms, none over 20 (without it 60.0 and 16.9; the monitor's own 60 Hz was the limit):

| What | Where |
|---|---|
| Flags | bits at G+0x58 (`0x40B` sets, `0x40C` clears, `0x40D` tests); variables at `*(0x5F4FC0) + 8 * n + 4` |
| Titles; recipes | character c's record G+0x690 + c * 0x350, +0x14 bits; G+0x2110 bits |
| Items | G+0x3DF + id, one byte each |

| Status | When |
|---|---|
| open | the event would give the reward now, or an earlier event of the chain is there ("first"), **and** the script puts its person or area on the map now |
| not ready | the step of the story is right, something else is missing |
| later | only at a later step, or in an area the story has not come to: the journal does not name it |
| done | the title, recipe or item is there, or only the event's own flags are in the way |
| missed | it was possible at an earlier step only |
| ? | not decided (5 of 108 in the test save): the journal leaves it out |

An area counts as reached when the story stays there (two goals within five steps), as Eldrant is shown in a scene long before. `until` is the first
later step at which an open quest is gone; with four or fewer events of the story left a line warns "Last chance".

On a map, the open ones' people and places carry a teal mark with the title.

The port's own quest is not on the disc: `Finder::mirror` makes its entry from its flags ([mirror-quest.md](mirror-quest.md)).

## The world map's small map

The world map's pictures on the screen are 150 pieces of 0xA8 bytes at `*(0x5D9008) + 0x6D11C`, drawn by `0x66ACF0`: +9 what it is, +0xB drawn, +0x10/+0x14
position in 512 by 448, +0x30.. the texture's corners, +0x3B alpha, +0x60/+0x64 scale. 0x12 is the round map, 0x13 the same map whole, 0x23 to 0x52 the
game's dots. The map's texture is the whole world, 108,800 units, and the round map shows half of it across, 102.4 by 119.5 of the screen at
scale 1; the dots' own table is 256 + world / 212.5, which agrees with the entrances' positions to a tenth of a point (Daath Bay: 51.0, 185.1 against 50.9, 185.2).

On it: the story's next place in gold (at the rim, as a direction, when it is further away) and in teal each town with an open side quest inside. The place
follows the game's own pieces, so also their fading and zoom.

The world map's own command `0x4B9` with (1, 8002, entrance, ...) goes to another layer, as into the Meggiora Highlands and the Inista Marsh: 20 more ways
(`kVersion` 10), the goals unchanged.

## Not done

- **Not checked**: the small map while flying the Albiore; the journal's statuses against a game played through (one save, at 3031080, was compared with
  its inventory, titles and recipes).
- Objects to examine (trigger 2) are not found on their map, so those side quests have no mark there ("Barrel breaker", Sheridan).
- A quest inside an area without a way in from the world map (the Oracle Headquarters) has no teal mark on the small map.
- The atlas on R3 has no marks. The speaker's name in "speak with the marked person".
