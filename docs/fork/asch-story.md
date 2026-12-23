# Side story: "The Sword at the Radiation Gate"

> **Work in progress** (the owner, 2026-12-23): still being written and developed, not the final result; here to show that new content can be
> added to the game. `Scene::unfinished()` in `src/script_scene.h` says so before the choice that begins it. Take it out when the story is done.

Since 2026-12-21, asked for by the owner: how Asch came to hold the Sword of Lorelei, which the game only tells. Played as Asch, alone; a
contained memory: when it ends, the game is as it was before it began. `src/asch_story.*`, on [script-events.md](script-events.md) and
`src/script_scene.h` (the scenes' commands, shared with [mirror-quest.md](mirror-quest.md)).

## What the game says, and what this adds

The scripts were read for every line about the Key (`tools/sb7.py`). After Van falls at the Absorption Gate, Lorelei calls "Asch, Luke! I will
send you the key!" (`sou_d15_01`); in Grand Chokmah a witness says Asch has it (`wat_t00e`); at Mt. Roneal he holds the sword and says it
"must have flown out through one of the Sephiroth" (`ice_d04`), later "Lorelei passed the Key up through the Sephiroth" (`cap_i05_01`). In
Sheridan Luke hears that Asch borrowed the Albiore III "around the time the Outer Lands got lowered" and "was going to the Radiation Gate"
(`mei_i01_00`, step 4034070), and thinks "That's when he helped me". The memory plays that day: the Radiation Gate is where memory particles
leave the core (the Absorption Gate is where they return), so the sword comes up to Asch there while the Jewel goes into Luke at the other gate
("This idiot accepted it from Lorelei just fine", `hev_d09`). The God-Generals are not met: they were hurt in the avalanche of Mt. Roneal then
(Legretta, `fon_d00e`); Van was at the Absorption Gate; Mohs is not yet a monster.

**The game's own glimpse of that day.** In a new game plus (flag 1000, which only "Clear Data" sets), entering the tower (`nor_d01`, map 437) at
step 3033999 plays a silent scene: Asch at the bottom of the tower walks to something humming (object 3500, a looping sound), the screen goes white,
and the game goes on with Luke waking in his room (`F391`, `F356`). It shows him there on the day of the descent, and not what he found. This side
story tells it; it stays clear of that scene (its own step is 3033990).

## How it is played

| | Where | What |
|---|---|---|
| 1 | Sheridan, the engineers' hall (map 380), upper floor: the flight log on the round table | from step 4034080; Luke reads it, may reach out through the link ("Not now" leaves it) |
| 2 | Radiation Gate, the landing (436) | arrival; Van's guards: battle, formation 276 (Oracle Knight, Rune, Brass) |
| | From the landing the memory leaps to the ring's chamber: Asch says the ring is far below, the link's light, "Deep inside the Radiation Gate" | HP and TP full again |
| 3 | Radiation Gate, the ring's chamber (438), the upper ledge: a line where the game's Mohs scene has its first one | the ring's guards: formation 277 (High Oracle Knight, Knight, Rune) |
| 4 | The same, the passage ring: the line of the Mohs battle | the link with Luke, the ring reacts; a Fonic Golem, the gate's guardian: formation 96, stage 101, track 90 |
| 5 | The ring | Lorelei's voice (in silence, as the game has it), the Sword rises into Asch's hand; the Jewel is missing; Lorelei is being drawn into Van |
| 6 | Sheridan | Luke comes to where he stood; flag 3202 |

Music, from what the game uses each track for: the place's own (54); 80 (urgency) for the guards; 71 (the Asch and Luke theme of the Tower of
Rem) for the link and the end; 82 (mystery) for the guardian; 90 for the boss, as the game's monster bosses; 79 in Sheridan. Battle stages:
102 for the guards (the Radiation Gate's own, which the game's unused encounter function of these maps names), 101 for the boss (the Mohs
fight's). The texts are the port's, in English, without voices.

**Why the leap**: the way down between them (maps 436 and 437 by turns) is the dungeon of the story's end, long, made for the whole party, with
monsters of level 57 and 58; nothing of this story happens there. The exits of the landing and of the chamber are taken away meanwhile.

**Losing or fleeing** a battle is no game over: Luke thinks "That isn't how it went" and chooses between living that fight again (HP and TP
full) and letting the memory go, which puts the game back with nothing lived; the log can be read again.

## A contained memory (`src/story_memory.*`, host side)

Since 2026-12-22 in a file of its own, shared with [legretta-story.md](legretta-story.md): a story registers its steps, maps, battles and tests (`story_memory::Story`). Its log lines begin with `[memory]`.

Script variables 0xF10 (state), 0xF11 (stage), 0xF12 (a battle), 0xF13 (the light), 0xF14, 0xF15 (what goes on after a battle: 40+n while it is
  fought, then n if won, 20+n if lost or fled; the port writes it when the field is back).

- **Kept and put back**: when Luke reaches out, the port copies what a save holds: the game data G (0x6D2860) up to +0x2A60 (the save builder
  `0x2E2850` reads no further) and the scripts' 32 KB of variables (`*(0x5F4FC0)`). At the end all of it is written back but the map and the next
  map (G+0x3AC to +0x3E0), so that the script's own change to Sheridan goes on. Party, records, levels, experience, items, gald, flags and the
  story's step come back; only flag 3202 is set. Nothing of the memory has a reward.
- **Asch alone**: the script calls the game's own `415(7)` and `412(7)` (join, lead); the port then writes the line-up (G+0x661) as Asch and
  nobody else, and the field's leader (G+0x65F, +0x660) as Asch: after a battle the field puts that one back on the map (Luke walked on after the
  first battle in the tower before it). *The game's command adds him after the others: removing them with `416` left him in a reserve's place with the four active ones empty,
  and a battle then never finished loading.* He gets Luke's level and strength (the record's +0x10 and +0x18..+0x87 from Luke's, with
  what Luke wears), HP and TP full: he grows with the player, as the resonance's Asch does. His control mode is the player's for slot 0.
- **The story's step** is 3033990 while it is lived (the day of the descent). *3033999 was tried first: in a new game plus the game's own silent scene
  of the tower then ran and changed the map to Luke's room (found with `TOA_RAM_GUARD` on the next map, G+0x3C4).* The guide shows nothing then
  (`story_memory::active()` in `guide.cpp`); the world-map exit of the landing is taken away.
- **Battles**: a scene asks with 0xF12; it ends and gives the party back, and half a second later the port writes the battle request
  (`*(0x5D780C)`: stage, formation, track) and the mode, as an enemy on the field would (the game's own scenes never start one inside themselves either). No map is entered again after a battle: what follows runs from the map's loop (`Events::looped`, a new hook of script_events).
- **Balance**: the enemies were made for four at their own level. At the fight's start the port brings each to Asch's level (ratio
  (L+1)/e, HP by its power 1.25, attacks and defences by it), then HP x0.36 and attacks x0.9 for the guards, HP x1.15 and attacks x1.85 for the
  guardian. Measured with Asch on auto, level 44, no items (`TOA_ASCH_LOG=1` prints each fight's length and what is left of him):
  ring's guards 67.6 s, 47 % HP left; guardian 155.4 and 130.0 s in two runs, 27 and 32 % left (before: 66 to 105 s and 59 to 84 % left, too easy).
- **Saving meanwhile**: the ring's chamber has a save point. A save made during the memory is built from what was kept: loaded, it is the game
  before the memory (`saveBuild` hook on `0x2E2850`). Two things were needed for it: the builder runs far longer than an `EeHold`'s usual 1 ms (it now asks
  for its own length; cut short, the rest of the save came from the memory), and it first calls `0x2C85C0`, which writes the leader's place and the
  camera of the running scene into the game data (done as the memory begins instead, `keepSpot`). Loading any game ends the memory without putting anything back.
- **Light**: the link's two waves and the white, as in the mirror quest, drawn while 0xF13 is 1 or 2 on these maps.

## Tests

`TOA_ASCH_TEST=N` starts the memory from the first walk on a field (the state kept is that of the loaded game): 0 the landing, 1 the ring's
chamber at its entrance, 2 its ledge, 3 the Key's scene, 4 the ring's guards' scene, 5 the ring's scene and the guardian, 6 the whole story from
the log in Sheridan (step 4034080), 7 right after the gate's guards (the leap). `TOA_ASCH_FIGHT=win` gives the enemies 1 HP, `lose` holds Asch at 1 HP
until one battle is lost. `TOA_ASCH_STRENGTH=0` leaves Asch as his record has him. `TOA_ASCH_LOG=1` logs the enemies' scaling. `TOA_ASCH_WHERE=FILE`:
the leader's place, for `tools/play_plan.py walk X Z`.

Checked on 2026-12-21 with `tools/play_plan.py`, in pieces that overlap, each with pictures:

| Piece | Result |
|---|---|
| **The whole story in one go** (test 6, `TOA_ASCH_FIGHT=win`): the log, three battles, the leap, both walks, the Sword, back to walking in Sheridan, 4 min 44 s | good, 175 pictures looked through |
| Sheridan by the log, reaching out, the Albiore's landing, the arrival, the guards' lines | good |
| The leap to the ring's chamber, Asch there, walked from its entrance to the guards' line, whose scene starts | good |
| The ring's guards won, the scene after it; walked from the ledge down the spiral to the ring's line, whose scene starts | good |
| The guardian won, Lorelei, the Sword, the game put back, Luke in Sheridan | good |
| A battle lost: the choice; the second fight runs; "Let the memory go" puts the game back | good (the second fight was not played to its end) |
| Saved at the chamber's save point on a copy with its own card folder, then loaded from the title | Luke where he was before the memory, step, line-up and label of then |
| Asch's portrait in the battle's HUD | his since the portrait fix below (Luke's before; an earlier version of this table was wrong); Luke's is back in a battle after both ends |

**Not checked**: fleeing with the pad (it takes the same way as a loss, by the disassembly); the sounds by ear; the balance
again (its numbers are unchanged; the fights of these checks were shortened with `TOA_ASCH_FIGHT`); frame times.

**To play it at once**: `Jogar a quest do Asch.bat` in the owner's workspace, outside the repository: `PS2X_STATE_LOAD_AT=600:` with
`states/asch-quest.state` (a copy of `quick.state`), `TOA_ASCH_TEST=6`, and its own card folder and quick slot in `states/asch-quest/`. At field 30, as the
launcher does, the load did not take here; at 600 it does.

## Found on the way

- **The battle's portraits**: the game loads one of `btl_face00/01/02.slz` (`0x22FC80`): 02, with Asch in Luke's place, when flag 2003 is set, 01 when 2005 is.
  The script command `45C(61, 0)` loads them again; the game's own scripts do both where Asch is played (`cap_i06_00`). The story's battles do the same, and
  load them once more when the game is put back.
- The battle request `*(0x5D780C)`: +0x28 is the outcome (0 won, 1 lost, 2 fled); +0x4B bit 0 "may be lost" makes the main loop (0x119390) skip
  the game over, and is cleared after each battle.
- A character's record: +0x84 bit 0 is "fallen" (`0x28BA60`). A battle begun with it set is lost at once.
- Areas 1600 to 1602 of map 436 (`F163`) are camera zones, not currents as an earlier version of this page said.
- Sheridan's hall: the old engineer is character 2210 at steps 4034070 to 4034080 and 2160 from 4034999; he stands where Luke comes to, so the scenes take
  him away and put him back.
