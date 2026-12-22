# Study: the God-Generals as playable fighters

2026-12-21, asked for by the owner: study a mode where the God-Generals are playable, and check whether they have movesets a player can use.
**Answer: yes.** Sync, Legretta, Largo, Arietta, Asch (the boss) and Van have whole movesets, mystic artes included, and the battle engine
already lets the pad drive any fighter. This is a study with a prototype (`src/battle_general.*`, off by default), not a mode.

## What was checked, and how

In battles started from the quick state on stage 0x61, at 1x, with the prototype's log of state, action, motion, place and HP, and pictures:

- **the pad drives them, through the game's own manual control**: all six run right and left and guard; Sync, Legretta and Arietta were also seen to
  jump and step back. The attack and arte buttons start moves of the general's own file.
- **the moves start and come back to standing**, one after another. Files tried: Sync 271 (26 of 26), Legretta 274 (20 of 20), Asch 268 (11 of 11), all against a party standing still;
  Largo 277 (13 of 13, but the party was fighting back and cut three of them short); Arietta 280 (11 of 12: the last, a second Big Bang right after
  the first, was given up after one frame, why is not known) and Van 282 (16 of 17: his last, Celestial Elegy, was only seen to begin, as the run ended there). Nothing froze or crashed. The other files (Van's last, 283, among them) were read, not played.
- mystic artes play whole, with the cut-in and the camera (Van's Imperial Slaughter; Largo's Brimstone Tempest, Sync's Akashic Torment, Legretta's Prism Ballet
  by hits and log).
- **on the party's side** (Legretta against Arietta and Largo, her side bits set to 0 and Luke's record lent to her): her spells hit the generals
  (Arietta 26,000 to 24,300 HP) and her artes are announced in the party's blue. **Her shots hit herself**: see "What is missing".

Not checked: a fight played by hand, balance, sound by ear, the party's AI beside a general, results and experience, Kaiser Dist, frame times. Largo's, Asch's and Van's
jump and back step (their runs had a wrong button name, or came before the skill was answered).

## Movesets

Enemy numbers are positions in `BTL_ENM.BIN`; each general has one file per fight. "Moves" counts entries, several of them the same arte twice. The table is read from the files.

| General | Files | Moves | Attacks and artes of their own | Spells | Mystic artes | As a player's fighter |
|---|---|---|---|---|---|---|
| Asch | 267, 268 | 11 | sword blows, Havoc Strike, Rending Thrust, Raging Blast, Rending Fang Blade, Fang Blade Rage, Light Spear Cannon, Swallow Fury | Explosion, Thunder Blade | none in his file | the most complete: 55 motions (Luke 62). The party's Asch already exists and is better |
| Sync | 269-271, replica 311 | 26 | the widest: about ten blows, Reaper's Toll, Dragon Shot, Stone Dragon Ascent, Cyclone Blaze | Turbulence, Thunder Blade, Ground Dasher, Flare Tornado, Gravity Well, Frigid Coffin | Akashic Torment, Harrowing Gale | **the best candidate**: fast blows (41 to 148 frames, most under 110), 37 motions |
| Van | 281-283 | 17-19 | sword blows, Radiant Dragon, Shining Blade, Shining Dragon, Raging Blast, Guardian Frost, Lightning Tiger Blade | Negative Gate, Ground Dasher, Holy Lance, Infernal Prison, Judgment, Prism Sword | Imperial Slaughter, Celestial Elegy, Ancient Requiem | complete and strong, 34 motions |
| Legretta | 272-274, replica 312 | 20 | shots at a distance, Rage Laser, Searing Sorrow, Inlay Nocturne | Eclair de Larmes, Holy Lance, Blessed Drops | Prism Ballet | complete, a shooter, 31 motions |
| Largo | 275-277, replica 313 | 13 | slow scythe blows, Stone Beast, Blazing Talon, Beast, Savage Flame, Ravaging Thunder, Infernal Blast | none | Brimstone Tempest | complete but heavy: 113 to 155 frames a blow, 26 motions |
| Arietta | 278-280, replica 314 | 12 | two blows | Barrier, Sharpness, Limited, Negative Gate, Bloody Howling | Evil Light, Big Bang | a caster only, 24 motions; no blow to live on alone |
| Dist | 296-298 | 7-13 | his machines: Blast Strike, Twin Laser | none | one shared arte, its name still in Japanese | he never fights himself; the machine is a different kind of fighter |

Also in the archive with files of the same kind: Mohs (299), Nebilim (304), the Sword Dancer (305-307), Reid, Nanaly, Philia and Mint (301-303, 308).

## Motions, against the party's

Every fighter has the same table of motions (actor +0x380, slots 0 to 0x27 common to all, 0x28 up their own). The generals have standing, running, guard, being hurt,
casting and overlimit. What they lack:

| Motion (slot) | Asch | Sync | Legretta | Van | Largo | Arietta |
|---|---|---|---|---|---|---|
| Take-off of a jump (08) | yes | - | - | - | - | - |
| In the air, landing (09, 0A) | yes | yes | yes | yes | - | - |
| Back step (0C) | yes | yes | yes | - | - | - |
| Item on another (0E) / on oneself (0D) | yes | self | - | - | self | self |
| Victory (1F) | yes | - | - | - | - | - |

A missing motion does not stop the game: Arietta jumps and steps back in the pose she was in. (What slots 08, 0E, 0D and 1F are comes from the code that plays them and
from comparing the tables; 02, 07 and 22, which they also lack, are not known for certain.)

## How it works in the engine (BTL overlay, USA addresses)

- Party and enemies are the same actor (0x2D10 bytes at battle state +0x99070; 0 to 3 the party, from 4 on the enemies) with the same update, `0x688630`.
- `0x665A70(actor)` asks what the fighter does this frame, by the control mode in +0x249 bits 0-2: 0 manual, 1 semi-automatic, 2 the party's AI, 3 the enemies' AI. Bits 6-7:
  the pad. The answer goes to +0x6A: 3 run, 1 guard, 0x10 jump, 0x20 attack or arte. Nothing in it asks whether the fighter is of the party.
- An enemy's file ("BTEM"): +0xC the statistics (name first, number of moves at +0x120), +0x10 the moves (0x4C bytes each: +0 weight, +4 flags, +0x1C reach, +0x2C arte of the common
  table or 0, +0x48 the next move of a series), then the timelines of its own moves, model, motions, effects.
- `0x68C730(actor, move)` takes a move of that file, request 0x20 starts it. The arte in +0x2B44 has to be cleared first: a move without one keeps the last.
- `0x67CF10()` is "the player's fighter" (camera and others): it looks only in the party. `0x69E100(actor, skill)` answers no for any enemy, which is what stops
  their back step and free run.
- +0x24A: bits 0-1 the side, bits 2-4 the enemy file. +0x28: the character's record, null for enemies.
- `!poke BD0C8C N` takes the position in the formation table **plus one**: 0x35 Sync, 0x33 Legretta, 0x31 Largo, 0x34 Asch, 0x36 and 0x37 Van, 0x2F Arietta with two others,
  0x2C Legretta with Arietta and Largo, 0x43 the four replicas.

## The prototype

`TOA_PLAY_ENEMY=N` gives the player the Nth enemy of each battle and the party to its AI. `TOA_PLAY_QUIET=1` the party stands still, with a log; `TOA_PLAY_AUDIT=FRAMES[:FIRST]` does
every move by itself; `TOA_PLAY_ALLY=1` the trial on the party's side. Attack and arte by direction, L1 with arte for four more (table in `src/battle_general.cpp`).

## What is missing for a mode

1. **Physical hits on the right side.** Seen with Legretta: spells follow the fighter's side, her shots and Rage Laser do not. So the moves most likely carry whom they hit,
   written for an enemy; the place that tests it was not looked for yet. The first thing to solve.
2. **Joining blows.** A boss does one move at a time. The player needs a series (blow, blow, arte), with moments where one cancels into the next. The party's rules are known, theirs would be written per general.
3. **Numbers.** Bosses have tens of thousands of HP and no TP. They need a record like a party member's: HP, TP, costs, level. The resonance's Asch shows the way (a copied record).
4. **The party's place.** Portrait and HP panel, results, victory pose, items, the list of artes. No panel portrait was looked for; the announcement of artes does have a face for each.
5. **Outside battle** nothing is needed if the mode is only battles. For walking on maps their field models were not studied.

## Ways to make it

| Way | What it is | Rests on | Risk |
|---|---|---|---|
| A. Be the boss | the player as the general against Luke's party | works today in the prototype; needs 2 and numbers | low |
| **B. Arena of the generals** (recommended) | choose a general, or a team, against chosen enemies; entered from a place in the game, nothing kept in the save | 1, 2, 3 and the panel of 4 | medium |
| C. A general in the party | in the roster, in any battle of the story | all of the above, plus memory, saves, events | high |
| D. Side stories | as Asch's: a general's own episode, with scenes | B, plus the script tools of asch-story.md | medium, long |

Recommended order: solve 1 with **Sync** (the best moveset), then his series of blows and his numbers, play it by hand, and only then the other generals and the arena around them.
A is a by-product that can ship first. D fits well after B: the memories of each general, as in "The Sword at the Radiation Gate".

## On the party's side: done for Legretta (2026-12-22, `src/battle_guest.*`)

Used by [legretta-story.md](legretta-story.md). "What is missing" 1 to 4 above are solved for her; the others need their own table of moves.

- The battle is loaded with her as an enemy (a formation of the port's, at most 4 kinds and 8 fighters). As it opens she leaves the enemies' order (B+0x229A) for the party's (B+0x2292), takes the side, record, id, place and strength of the member who
  leads, who is parked as the roster parks its reserves. At the end everything goes back, for the game frees by those lists.
- **Her shots hit nothing** at first: for the party's side the game takes a shot's data from the actor's +0x29B4 and +0x29B0, which an enemy's move leaves at 0 (0x690A28, 0x69CCB8). They are filled from her own file (`ownShots`).
- **She fired backwards**: an enemy's move expects its AI to have turned it. `face` does it at each move.
- The party's code took circle up in the middle of a blow and made Luke's arte of it: the attack and arte masks (B+0x22B0) are 0 while she fights, the port reads the pad.
- **Joining blows**: an arte cuts an attack short once it has hit, and any move cuts the long rest after another. *0x658340 leaves the actor in the blow's state (+4 = 7) with nothing under way: no move started again until someone hit her. The state is set to 1 after it.*
- Artes cost 16 TP (spells their own), each blow that lands gives 2; casting runs three times as fast as an enemy's.
- **Portraits**: her file has a face of 32x32 for the announcement of artes (offset at word 248). It is enlarged into the HUD's sheet as the game unpacks it (hook on 0x335100). The HUD goes by the actor's id: hers is Asch's (Luke's pictures), an ally's 3 (Jade's).
  The announcement itself still shows the face of that id.
- An ally (Van, 281) keeps his enemy's AI, HP and artes.
- Not checked: overlimit, chaining in the air, items on her, two players.
