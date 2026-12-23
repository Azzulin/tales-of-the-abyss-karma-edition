# Side story: "A Bullet for Vandesdelca"

> **Work in progress** (the owner, 2026-12-23): still being written and developed, not the final result; here to show that new content can be
> added to the game. `Scene::unfinished()` in `src/script_scene.h` says so before the choice that begins it. Take it out when the story is done.

Since 2026-12-22, asked for by the owner: how Giselle Oslo came to Van to kill him and stayed as Legretta. Played as her, a contained memory as
[asch-story.md](asch-story.md)'s: when it ends the game is as it was. `src/legretta_story.*` (the scenes), on `src/story_memory.*` (the memory, shared with
Asch's story), `src/battle_guest.*` (her in battle, [god-generals.md](god-generals.md)), `src/script_scene.h` and [script-events.md](script-events.md).

## What the game says, and what this adds

Her last letter (`yur_i01_03`, `yur_t00e` F979 to F981): she tried to kill Van for her brother, whose death at Chesedonia the Score had foretold and Van had let
happen; he took her in as his adjutant, to be killed whenever she could; "follow your own ideals". This story fills in what lies between. The texts are
the port's, in English, without voices. **Owner's decision: the brother is not shown**, and the texts never name him; Tear says so at the end.

## How it is played

| | Where | What |
|---|---|---|
| 0 | Yulia City, the garden (map 622), once the letter was read (flag 1268, from step 4039200) | Tear among the selenias: another sheet behind the pendant's lid. "Leave it for now" leaves it |
| 1 | Daath, the library (149), night | walk to the shelf in the right aisle; two knights: **battle 1**; the Closed Score's line on Chesedonia, signed by Van |
| 2 | Yulia City, the square (611) | "Van Grants! For my brother!": **battle 2** against Van, made to be lost; won or lost, the story goes on; "be my adjutant" |
| 3 | Daath, the Commandant's office (146) | his back: aim or not, she does not fire |
| 4 | Daath, the cathedral (142), evening | assassins: "That man is MINE to kill!": **battle 3**, Van at her side |
| 5 | The garden (622) | no fight: Tear as her pupil |
| 6 | The square (611) | Hod; he does not defend himself, she does not fire |
| 7 | The cathedral (142), dawn | walk to Van; the shot, not at him. "For Van" or "For Giselle" changes what she says here, to Van afterwards, and what Tear says at the end; the reformists: **battle 4** with Van; "Legretta" |
| 8 | The garden | Tear and Luke; flag 3203 |

She is shown as Giselle until the last scene. A lost battle (1, 3, 4) gives "Stand up" (again, HP and TP full) or "Fold the letter" (the game put back, it can be read again).

## How it is made

- **Which story**: script variable 0xF16 (0 Asch, 1 Legretta); 0xF17 what was chosen at the shot, the one thing that outlives the game put back (until the epilogue ends).
  Two maps are used twice, so every scene asks for its story, its stage (0xF11) and what comes next (0xF15). *The map one leaves runs its loop once more after the leap: without the stage
  in the question the garden took the library's first scene.*
- **On the maps** she lives in Asch's place: the letters `npc/ash00.npc` at 0x57B890 become `npc/boc020.npc` and the byte at 0x5D7D44 makes the game load the walkers again. In the scenes
  her model is loaded by name; the game's command for a party member's model (46E) gives Asch's. His record gets her name (its first 16 bytes) for the results screen.
- **Battles**: formation 0x115 replaced by the port's own (`battle_guest::Plan`). Stages: 73 for the archive, 42 Yulia City, 72 the cathedral.
- **Balance**, measured with a script that only presses attack and arte, never guards or heals, level 44 with Luke's strength: battle 1 26.8 s, 96 % HP left; battle 3 28.6 and 36.4 s, 48 %;
  battle 4 38.7, 25.0 and 46.2 s, 35 to 60 %; battle 2 lost after 14 to 20 s by someone who does nothing.
- If she falls with Van still standing, his HP go to 1 after 3 s: with some 130,000 he fought on for minutes.

## Tests

`TOA_LEGRETTA_TEST=N`: 0 the garden of the present (with the flags of the letter's scenes), 1 the archive, 2 the attempt, 3 the office, 4 the assassins, 5 the pupil, 6 Hod, 7 the last dawn, 8 after the last
battle, 9 motions of the two. `TOA_ASCH_FIGHT`, `_LOG` (also every change of the story's variables), `_WHERE` and `_STRENGTH` serve this story too.

Checked on 2026-12-22 with `tools/play_plan.py`, pictures of each piece looked through: from Tear in the garden through both first battles to the office (one run); office to the assassins; assassins, the fight, the garden; the garden,
Hod, the dawn (one run); the dawn, both answers at the shot, the last fight, both ends, back to walking as Luke; a battle lost, "Stand up" and won; lost again, "Fold the letter"; "Leave it for now" and speaking with
Tear again; the four battles without help; the journal's entry; Asch's story still starts, leaps and fights.

**Not checked**: all of it in one run without a cut; the sounds and music by ear; a save made inside it (the code is Asch's, checked there); fleeing (switched off in these battles); the story reached in a game played to that
point (the tests set its flags on a state of step 3031080); battle 2 won; frame times.

**To play it at once**: `Jogar a quest da Legretta.bat` in the owner's workspace, outside the repository, made as Asch's.
