# Karma Edition for developers: what it adds, and where it is written

*Tales of the Abyss Karma Edition* is a fork of *Tales of the Abyss: Rebirth PC*. These are its working notes; "the owner" is Azzulin, who directs it. Players: see the [README](../../README.md).
**Start with [STATUS.md](STATUS.md)**: what was asked for, what is checked and what is not, what comes next, what
failed. This page is the map. Updated 2026-12-22 (Rebirth PC 0.7.0 merged).

## What it adds

| What | In the game | Document |
|---|---|---|
| Karma Edition title screen | the title | STATUS.md, "Changed from upstream" |
| Battle free run | the left stick runs, the d-pad keeps the line and jumps | STATUS.md |
| The whole party in every battle | **L2**: the battle stands still; left, down, right bring a reserve in, up picks who leaves | [battle-roster.md](battle-roster.md) |
| Mirror Resonance, Luke's arte | **R3** in a battle, once learned: Asch for 30 s, 40 TP; again: Luke back | [battle-roster.md](battle-roster.md) |
| Side quest "The other half of the note" | the sword in Luke's room, then the machine in Choral Castle; teaches the arte | [mirror-quest.md](mirror-quest.md) |
| Side story "The Sword at the Radiation Gate" | the flight log in Sheridan's engineers' hall, from late in the story: Asch's day at the Radiation Gate, played as Asch alone; the game comes back as it was | [asch-story.md](asch-story.md) |
| Side story "A Bullet for Vandesdelca" | Tear in Yulia City's garden, once Legretta's letter was read: her years with Van, played as Legretta; the game comes back as it was | [legretta-story.md](legretta-story.md) |
| Markers | the story's next place in gold, side quests in teal; also on the world map's small map | [guide.md](guide.md) |
| Journal | **L3** where one can walk: what is next, side quests with their deadlines, the Synopsis, the music | [guide.md](guide.md) |
| One's own choice of music | journal, page Music: the game's tracks and one's own MP3, OGG, FLAC, WAV, for exploring, the world map, battles | [music-player.md](music-player.md) |
| Achievements | RetroAchievements, casual mode, after a sign-in in the launcher | [retroachievements.md](retroachievements.md) |
| Quick menu | **F1**, or **SELECT + START** held for a second: achievements, journal, music, save state, settings | [retroachievements.md](retroachievements.md) |
| Automatic and faster dialogue | **SELECT** in a scene: lines go on by themselves; **R2** held: three times as fast | [dialogue.md](dialogue.md) |
| 128 MB of EE RAM | nothing to see: what the roster and new events live in | [battle-roster.md](battle-roster.md) |
| HUD and 2D at 16:9 | no specks, no letters out of place, the battle's opening over the whole width | STATUS.md |

Ideas put aside: [fof-design.md](fof-design.md) (elements for the melee fighters). History: [reserve-swap.md](reserve-swap.md) (the first swap, replaced), [EVALUATION.md](EVALUATION.md)
(upstream's base on the owner's PC).

## Files of the player, next to `toa.exe`

| File | What |
|---|---|
| `toa.ini` | the settings; `[Game]`: `KarmaEdition` (0: nothing of the fork), `Party`, `FreeRun`, `MirrorQuest`, `AschStory`, `LegrettaStory`, `Markers`, `Journal`, `Music`, `Achievements`, `QuickMenu`, `Dialogue`, `KarmaTitle` (0 turns one off; [PLAYING.md](../PLAYING.md#turning-the-new-features-off)). `Guide = 0` is the older key for markers and journal, `FreeRun = original` for `FreeRun = 0` |
| `music/`, `music.ini`, `music-loudness.txt` | one's own files, the lists, what was measured (may be deleted) |
| `guide.idx` | the index of the story's scripts, made from the disc in about 7 s (may be deleted) |
| `retroachievements.dat` | the RetroAchievements name and token, encrypted for this Windows user (deleted by Sign out) |
| `savedata/`, `memcards/` | the saves. The quest's and the arte's flags are in the game's own save |

## Switches for tests (environment variables)

| Variable | What |
|---|---|
| `TOA_KARMA=0` | everything below off, as `[Game] KarmaEdition = 0`. `main.cpp` turns the `[Game]` keys into these variables, one set by hand wins; a part asks `switchedOn` (`src/feature_switch.h`) when it is installed |
| `TOA_PARTY=0`, `TOA_MIRROR=0`, `TOA_ASCH=0`, `TOA_LEGRETTA=0`, `TOA_MARKERS=0`, `TOA_JOURNAL=0`, `TOA_FREE_RUN=original`, `TOA_TITLE_KARMA=0` | one part off. `TOA_PARTY=0` takes only the choice away: the resonance and Legretta's battles still use the roster |
| `TOA_ROSTER=0`, `TOA_ROSTER_LOG=1`, `TOA_SWAP_INTERVAL=s`, `TOA_SWAP_BUTTON=l2` | the roster: off, log, seconds between swaps, button |
| `TOA_RESONANCE=0` or `1`, `TOA_RESONANCE_SECONDS=s` | the arte: off, there without the quest; how long Asch stays |
| `TOA_GUIDE=0`, `TOA_GUIDE_LOG=1`, `TOA_GUIDE_RECOUNT=s` | markers and journal; the side quests counted from the start again and again, s seconds apart (to measure what it costs) |
| `TOA_MUSIC=0`, `TOA_MUSIC_LOG=1`, `TOA_MUSIC_FILE=file` | the music; another file than the player's `music.ini` |
| `TOA_ACHIEVEMENTS=0`, `TOA_ACHIEVEMENTS_LOG=1`, `TOA_RA_HOST=http://127.0.0.1:PORT`, `TOA_QUICK_MENU=0` | achievements off, what they cost, a stand-in server; the menu off. A run with test switches follows no achievements without `TOA_RA_HOST` |
| `TOA_DIALOGUE=0`, `TOA_DIALOGUE_AUTO=1`, `TOA_DIALOGUE_LOG=1` | automatic and faster dialogue off; automatic lines on from the start; how long each page stays |
| `TOA_EVENTS_LOG=1` | new events in the maps |
| `TOA_ASCH_TEST=N`, `TOA_ASCH_FIGHT=win` or `lose`, `TOA_ASCH_LOG=1`, `TOA_ASCH_STRENGTH=0`, `TOA_ASCH_WHERE=FILE` | Asch's side story: start it at stage N (asch-story.md), its battles won or lost quickly, log them, Asch as his record has him, the leader's place for `play_plan.py walk` |
| `TOA_LEGRETTA_TEST=N` | Legretta's side story from stage N (legretta-story.md); the other `TOA_ASCH_` ones serve it too |
| `TOA_GUEST=ALLIES:ID,ID,...`, `TOA_GUEST_LOG=1` or `2`, `TOA_GUEST_AUDIT=FRAMES[:FIRST]`, `TOA_GUEST_WIN=1` | a God-General on the party's side in every battle (274 Legretta, 281 Van), the log, every move by itself, enemies with 1 HP (god-generals.md) |
| `TOA_PLAY_ENEMY=N`, with `TOA_PLAY_QUIET=1`, `TOA_PLAY_AUDIT=FRAMES[:FIRST]`, `TOA_PLAY_ALLY=1` | study of the God-Generals as playable fighters ([god-generals.md](god-generals.md)): the player holds the Nth enemy of each battle |
| `TOA_FREE_RUN=original`, `TOA_FREE_RUN_LOG=1`, `TOA_TITLE_KARMA=0` | free run, title |
| `TOA_EXT_RAM=0` or `only` | 32 MB as on the console; everything new above them |
| `TOA_HUD_CUT=0`, `TOA_HUD_LOG=N`, `TOA_SCREEN_PIECES=squeeze` or `shots`, `TOA_RAM_GUARD=from-to,...` (hex) | the 2D's fixes and diagnosis |
| `PS2X_PAD_FIFO`, `PS2X_PANEL_SCRIPT`, `PS2X_FRAME_TIMES`, `PS2X_MEMCARD=0`, `PS2X_AUDIO_MUTE=1`, `PS2X_SCREENSHOT_DIR` | upstream's, used in most tests: a file of pad and test commands, a script for the panel, frame times, no memory card written, no sound, the folder of `!shot` |

## Tools of this fork

| Tool | What |
|---|---|
| `build_windows.bat` (`tools/build_windows.ps1`, `tools/unpack_llvm.py`), `build_linux.sh` | everything from a disc image in one command, the tools included; for players ([BUILDING.md](../BUILDING.md)) |
| `tools/package_release.ps1`, `tools/package_release_linux.sh` | the two downloads of a release; the Linux one refuses programs that need a glibc newer than 2.35 |
| `tools/release/steam-deck.sh` | in the Linux download: takes the disc image, writes `toa.ini` and adds the game to Steam |
| `tools/ra_stand_in.py` | a stand-in for RetroAchievements on this PC (`TOA_RA_HOST`) |
| `tools/play_plan.py` | plays timed steps in the game (loads, buttons, warps, positions) and takes pictures of the window; `TOA_EXE` names another copy of the game, for tests that write saves |
| `tools/battle_stress.py` | battles with random swaps and the arte (`TOA_RESONANCE=1`) |
| `tools/sb7.py` | the maps' scripts as readable text: every scene, trigger and flag of the game |
| `tools/ee_dis.py` | disassembly, and who calls an address, in the program and its overlays |
| `tools/heard_music.py` | names the music in a recording of the game's mix |
| `tools/grab_window.ps1`, `tools/card_to_8mb.py`, `tools/karma_logo.py`, `tools/clang_build_windows.bat` | a picture of the window, a larger PCSX2 card's saves, the title's logo, the build |

States for tests are in `states/` (not in the repository): `quick.state`, the ruins, which `!load` takes; `world.state`, on foot outside Choral Castle: copy it over `quick.state`
for a run and put that one back. Text and data out of the disc never go into the repository.

The promotional panels and the pictures for Reddit are made by `../Referencias/Promocional/gerador/` in the owner's workspace (outside the repository: no pictures here).

## How new things are made here

- **A fight**: `src/battle_roster.*`. The game's own functions are called from the frame hook, one by one (`g_build.add`), so that one that waits can be resumed.
- **A scene or side quest**: `src/script_events.*` adds functions in the game's script language to a map (on entering it, every frame, on a trigger), with the
  commands of `src/script_scene.h`; `src/mirror_quest.cpp` and `src/asch_story.cpp` are the examples (the second plays a contained memory, with battles), `Finder::mirror` in `src/quest_journal.cpp` puts it
  in the journal. Look first at how the game does it, with `tools/sb7.py`.
- **Something over the picture**: `host_ui::addLayer`; for a page in the journal `src/guide_ui.cpp`.
- **Music**: `music_deck` takes any source of 48 kHz stereo.
