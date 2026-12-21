# Side story: "The Sword at the Radiation Gate"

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

## How it is played

| | Where | What |
|---|---|---|
| 1 | Sheridan, the engineers' hall (map 380), upper floor: the flight log on the round table | from step 4034080; Luke reads it, may reach out through the link ("Not now" leaves it) |
| 2 | Radiation Gate, the landing (436) | arrival; Van's guards: battle, formation 276 (Oracle Knight, Rune, Brass) |
| 3 | Radiation Gate, the ring's chamber (438), the upper ledge: a line where the game's Mohs scene has its first one | the ring's guards: formation 277 (High Oracle Knight, Knight, Rune) |
| 4 | The same, the passage ring: the line of the Mohs battle | the link with Luke, the ring reacts; a Fonic Golem, the gate's guardian: formation 96, stage 101, track 90 |
| 5 | The ring | Lorelei's voice (in silence, as the game has it), the Sword rises into Asch's hand; the Jewel is missing; Lorelei is being drawn into Van |
| 6 | Sheridan | Luke comes to where he stood; flag 3202 |

Music, from what the game uses each track for: the place's own (54); 80 (urgency) for the guards; 71 (the Asch and Luke theme of the Tower of
Rem) for the link and the end; 82 (mystery) for the guardian; 90 for the boss, as the game's monster bosses; 79 in Sheridan. Battle stages:
102 for the guards (the Radiation Gate's own, which the game's unused encounter function of these maps names), 101 for the boss (the Mohs
fight's). The texts are the port's, in English, without voices.

## A contained memory (`asch_story.cpp`, host side)

Script variables 0xF10 (state), 0xF11 (stage), 0xF12 (a battle), 0xF13 (the light), 0xF14, 0xF15 (what goes on after a battle).

- **Kept and put back**: when Luke reaches out, the port copies what a save holds: the game data G (0x6D2860) up to +0x2A60 (the save builder
  `0x2E2850` reads no further) and the scripts' 32 KB of variables (`*(0x5F4FC0)`). At the end all of it is written back but the map and the next
  map (G+0x3AC to +0x3E0), so that the script's own change to Sheridan goes on. Party, records, levels, experience, items, gald, flags and the
  story's step come back; only flag 3202 is set. Nothing of the memory has a reward.
- **Asch alone**: the script calls the game's own `415(7)` and `412(7)` (join, lead); the port then writes the line-up (G+0x661) as Asch and
  nobody else. *The game's command adds him after the others: removing them with `416` left him in a reserve's place with the four active ones empty,
  and a battle then never finished loading.* He gets Luke's level and strength (the record's +0x10 and +0x18..+0x87 from Luke's, with
  what Luke wears), HP and TP full: he grows with the player, as the resonance's Asch does. His control mode is the player's for slot 0.
- **The story's step** is 3033999 while it is lived (the day of the descent; no scene of these maps runs at it). The guide shows nothing then
  (`asch_story::active()` in `guide.cpp`); the world-map exit of the landing is taken away.
- **Battles**: a scene asks with 0xF12; it ends and gives the party back, and half a second later the port writes the battle request
  (`*(0x5D780C)`: stage, formation, track) and the mode, as an enemy on the field would (the game's own scenes never start one inside themselves either). No map is entered again after a battle: what follows runs from the map's loop (`Events::looped`, a new hook of script_events).
- **Balance**: the enemies were made for four at their own level. At the fight's start the port brings each to Asch's level (ratio
  (L+1)/e, HP by its power 1.25, attacks and defences by it), then HP x0.36 and attacks x0.9 for the guards, HP x1.15 and attacks x1.85 for the
  guardian. Measured with Asch on auto, level 44, no items (`TOA_ASCH_LOG=1` prints each fight's length and what is left of him):
  ring's guards 67.6 s, 47 % HP left; guardian 155.4 and 130.0 s in two runs, 27 and 32 % left (before: 66 to 105 s and 59 to 84 % left, too easy).
- **Saving meanwhile**: the ring's chamber has a save point. A save made during the memory is built from what was kept: loaded, it is the game
  before the memory (`saveBuild` hook). Loading any game ends the memory without putting anything back.
- **Light**: the link's two waves and the white, as in the mirror quest, drawn while 0xF13 is 1 or 2 on these maps.

## Tests

`TOA_ASCH_TEST=N` starts the memory from the first walk on a field (the state kept is that of the loaded game): 0 the landing, 1 the ring's
chamber at its entrance, 2 its ledge, 3 the Key's scene, 4 the ring's guards' scene, 5 the ring's scene and the guardian. `TOA_ASCH_STRENGTH=0`
leaves Asch as his record has him. `TOA_ASCH_LOG=1` logs the enemies' scaling.

Checked on 2026-12-21 with `tools/play_plan.py`: from Sheridan at step 4034080 (the owner's save with the step set), the log, the light, the arrival,
the gate's guards' battle won and the scene after it; from tests 3, 4 and 5 the ring's guards and the guardian won, the Key's scene, the game
put back (step, line-up 1 4 6 5 3 2, Asch back to level 26, flag 3202) and Luke in Sheridan; pictures of each.

**Not checked**: walking from the landing to the ring's chamber and over its two lines (the tests put Asch there; the lines are where the game's
own Mohs scenes have theirs), the cameras of the ring's scenes (one shows a pillar more than Asch), a save made during it and loaded, a lost battle
(it is the game's game over: the last save is from before the memory), the sounds by ear, Asch's portrait in the battle's HUD (Luke's, as for the resonance).
