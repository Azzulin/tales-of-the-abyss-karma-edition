# Fork status

Updated 2026-12-23, thirteenth session in this fork. Upstream base: `939e834` (v0.7.0). The map of the documents, features, buttons, switches and tools: [README.md](README.md).

## Resume here

`build/clang/bin/toa.exe` is the newest build (all commits included). **Nothing is half done.** **Next: the owner signs in to RetroAchievements in the launcher and plays**; one real unlock is what is missing. Everything below waits for the owner to play it; what they find comes first, then "Next".
**Thirteenth session (2026-12-23): Linux and Steam Deck, one-command builds, a notice on the new stories**, asked for by the owner (no macOS). Release `v0.7.0-karma.2`.
- One download for Linux and Steam Deck, made on Ubuntu 22.04 (glibc 2.35). `steam-deck.sh` in it asks for the disc image and adds the game to Steam. DXC needs glibc 2.38 and stopped the first build:
  `cmake/dxc_host.cmake` runs it on Ubuntu 24.04's C libraries, unpacked in the build folder.
- `build_windows.bat` and `build_linux.sh [--container]`: everything from a disc image, tools included ([BUILDING.md](../BUILDING.md)).
- Asch's and Legretta's stories say before they begin that they are unfinished (`Scene::unfinished`), also in the journal, the launcher and the documents.
Checked: both notices, in the game, with the choice and the story after them (Legretta's from the Windows zip, unzipped in a folder with a space and accents). The Linux archive on Ubuntu 22.04 (first start from the disc image, the opening movie, a state,
the launcher) and on 24.04 (`steam-deck.sh` with the path typed, a state in the native renderer's exact mode, as a Deck has it). All of it in WSL with Mesa's software driver: **no real Deck, no Linux graphics card, no sound, no pad, no Game Mode**.
Checked: `build_windows.bat` from a clean clone (22 minutes with 8 jobs; `generated/` the same as ours, file by file), `build_linux.sh` from a clean clone as a plain user on a new Ubuntu 24.04 (24 minutes), stopped and started again on both;
`build_linux.sh --container` with podman, the way for a Deck (22 minutes; needs glibc 2.35, a state loaded). The published files were downloaded again and compared. After the build folders were removed the owner's game still starts and loads a state.
Not checked: the scripts installing Visual Studio, Python or CMake with winget; Debian, Fedora, Arch; docker.
Found by those runs and fixed: `build.bat` was looked for in the current folder only; a relative path for the package; the C++ made again for any change in `tools/`; the launcher asked for the disc image the script knew; `--package` on a new system failed only at the end.
Misled: on 22.04's old Mesa `PS2X_GS_RENDERER=native-vk` has no exact mode and shows half-drawn pictures, on Windows too (`PS2X_NATIVE_TEST_NO_INTERLOCK=1`); without the variable such a system gets the built-in renderer, which is right. GTK opens on WSLg's own
screen unless `GDK_BACKEND=x11`. Two builds at a time left the PC 0.4 GB of memory: one at a time.
**The build folders were removed afterwards, on the owner's word**: only `build/clang/bin` (the playable game with its saves) is left. `build_windows.bat` brings the rest back.
**Twelfth session (2026-12-23): automatic and faster dialogue**, asked for by the owner: SELECT for automatic lines, R2 held for three times the speed. [dialogue.md](dialogue.md) has how it works. In release `v0.7.0-karma.2`.
Checked with `play_plan.py`: about 20 lines without a voice and two windows of two pages went on alone (Asch's story); SELECT on and off, and kept in the ini; R2 on and off with its mark; in Luke's room a voiced line, whose voice ended 33 fields after the text
and whose page went at 57. That line first stayed for good: 5 had been taken for "playing" and is the player's end (fixed).
Not checked: a long voiced conversation, talking to people in a town, a question, the launcher's switch and `Dialogue = 0` in the running game, R2's speed with a clock, frame times with and without it, a real pad. The mark is drawn by the native renderer only.
Loading times were not measured on the owner's PC; the numbers told are upstream's.
Found, not fixed (0.7.0-karma.1 has it too): holding Triangle in the prologue's movie (`AS_002.sfd`) logs "movie: Start (the game's own skip)" and the movie goes on; a real START ends it. The START that `cutscene_skip.cpp` puts in is the place to look.
Misled: `PS2X_MEMCARD=0` stops the start at "Checking memory card" when no state is loaded (`PS2X_MEMCARD_DIR` with an empty folder works); a state saved in Luke's room loaded with the leader not answering the pad, not looked into; walking
through the game to look for voiced scenes took far too long, and **the owner asked for no more of it**: one short scene, then hand it over to be played.

**Eleventh session (2026-12-22): Rebirth PC 0.7.0 merged** (from 0.5.0), asked for by the owner. Release `v0.7.0-karma.1`.
Upstream's 0.6.0 to 0.7.0 bring the autosave and Continue, New Game+, skipping scenes, volumes, more cheats, the save import and side-quest notes. Decided where the two sides meet:
- the fork's `side_quests` is `src/quest_journal.*` now, because upstream has a `src/side_quests.*` of its own. Its notes stay off while our markers are on;
- upstream's L2 switch is installed only when our party choice is off; field at 60 stays on by default (upstream: off);
- **no autosave during a side story** (`autosave::setHold`): the autosave calls the game's save builder directly, past our hook that keeps the memory out of saves;
- achievements also stop with the multipliers and "No encounters" (`cheats::gameplayChanged`);
- upstream's new code took 32 MB of EE RAM for granted (`0x01FFFFFF`) in five files; it is `PS2_RAM_MASK` / `PS2_RAM_SIZE` here. **Look for this again at each merge**, and for guest functions hooked by both sides;
- upstream's handling of cut 2D calls replaces our `runWhole` in `src/widescreen.h`.
Checked with `play_plan.py` in copies (2x, 16:9, 60): title menu; a save loaded, a map change, the autosave, Continue; walking, markers, journal (21, 28, 15, 7), its music page; quick menu and settings tabs; a battle with free run, a swap on L2,
the resonance and back; Asch's story from stage 0 and Legretta's from 1 and 4 (scenes skipped, fights begun, no autosave written); the world map; `TOA_KARMA=0` with upstream's L2 switch; the launcher's settings and its sign-in; one achievement
unlocked and none with `ExpMultiplier=2`, both against `tools/ra_stand_in.py`. Frame times one game at a time, 3x, 60, walking (13 s) and a battle (12 s): mean 16.67 ms and none over 20 ms before and after (longest 18.9 before, 19.2 after).
At 120 on the laptop's own 120 Hz screen (2x, `PS2X_WARP_SHOW_STAMPS`): walking 120 pictures a second, 8.33 ms apart (p99 8.4 to 8.6), as before. **A battle runs at 60 by upstream's choice** (`PS2X_BATTLE_LOCK60`, 0 gives the in-between
frames back). With 120 set on a 60 Hz screen upstream leaves its above-60 group off: 2 late frames walking (a first start, the index being made), 71 with karma.4. The package was unzipped in a new folder with a space and an accent and played.
Not explained: at 120 the title made no in-between frames in the new build (60 a second; karma.4 made them), the present call taking 15.6 ms; the test had moved the window from the 60 Hz screen. Walking after it is right.
Not checked: a real achievements account, both stories to their end, the save import with a real card, New Game+ and the skipping by hand, the Intel card, another PC.
Not included: upstream's battle subtitles, whose text (`generated/battle_subs_text.inc`) is not in its repository.
Misled: `PS2X_STATE_LOAD_AT` does not decode `%20` (use a relative path); R3 does nothing after Luke was swapped out; the launcher's L2 row stayed grey after the party switch was turned off, found by driving the page (fixed).

**Tenth session (2026-12-22): achievements, the quick menu, a faster count**, asked for by the owner. Release `v0.5.0-karma.4`.
RetroAchievements in casual mode with a sign-in in the launcher, and a menu on F1 or SELECT + START in front of the settings panel: [retroachievements.md](retroachievements.md) has how it works, every check, the cost and what is
open. All of it was checked against a stand-in server on the PC; **the owner's account was never used, no real unlock was seen**. The side quests are counted about six times faster
([guide.md](guide.md)): 7.7 to 8.6 s before, 1.2 to 1.4 s now on the owner's save, the same lists in 71 states of the story, no late picture while it counts.
Misled: a first series of measurements while the owner played another game; one run at 44 pictures a second for reasons of the PC, gone in the next. Pauses of 210 ms between fields on the title are the
game waiting for nothing: the pictures go on. The external monitor is 60 Hz; the 120 Hz screen of the laptop was not measured.

**Ninth session (2026-12-22): everything the fork adds can be turned off**, asked for by the owner ("nobody must be forced to use it"). `[Game] KarmaEdition = 0` for all, one key for each part
([PLAYING.md](../PLAYING.md#turning-the-new-features-off)), the launcher's Settings > Karma Edition, one row in the F1 panel. Release `v0.5.0-karma.2`. All on by default.
Checked with `play_plan.py` in a copy: all off (the log has nothing of the fork installed, L3 and L2 do nothing of ours, a battle, a save loaded and walked in); all on (journal, the choice on L2); `Party = 0` with the resonance (no choice, Asch comes) and with Legretta's
fight at stage 4 (fought, won, the story goes on); `Music = 0` (the journal has no Music page); the launcher's switches driven in its page, `toa.ini` read after each; the panel's row writes the key.
both stories, the quest and the title off together (`TOA_ASCH_TEST=6` starts nothing).
Not checked: each story off alone, the Linux launcher. The extended memory (96 MB) and the picture and sound fixes have no switch: invisible, and save states carry the memory.
Misled: a pad FIFO command cannot close the journal, because the game stands still behind it.
**Then the journal's "0 side quests"** (`v0.5.0-karma.3`): the counting takes 7.7 s at step 3031080 and 12.0 s at 3000040, on a thread; the journal drew the view of the frame it was opened in, and the game, which
renews the view, stands still behind it. It asks `quest_journal::get()` itself now and shows "..." until there is a list; the thread waits for the index (a first start), and a game with an earlier step
drops the list of the one before. Checked: the old build at 0 after 14 s, the new one at 21, 28, 15, 7; without `guide.idx`; after a step back ("...", then the count in the log). A faster count came in the tenth session.

**Eighth session (2026-12-22): published as *Tales of the Abyss Karma Edition***, asked for by the owner: the repository is public under its new name
(`Azzulin/tales-of-the-abyss-karma-edition`, before: `toa-rebirth`, which GitHub redirects), with the release `v0.5.0-karma.1`. The name is in the launcher, the windows' titles, the program's
properties, the shortcuts and the package (`TalesOfTheAbyssKarmaEdition-<version>-win.zip`); the Linux and macOS hosts keep the old one (not built here). New documents: [INSTALL.md](../INSTALL.md),
the steps at the top of [BUILDING.md](../BUILDING.md), [CREDITS.md](../CREDITS.md) (Real-ESRGAN, PCSX2's libraries and others were missing), the licences of every library in the package.
**The owner's rule: no pictures in the repository**; `docs/images` is gone and `.gitignore` keeps them out (upstream's are still in the history from before). In the documents "fork" and `fork.1` mean Karma Edition.
Checked: the LLVM download and `tar` of BUILDING.md's step 3 as a plain user, the winget names, every link between the documents, the package unzipped in a new folder (launcher, title, a save loaded at 120 fps, walking).
Not run again: the whole build from a clean clone (done in the seventh session; since then only names and documents changed). The next version: a section in `CHANGELOG.md`, `package_release.ps1`, a tag `v<version>`, a release with the zip and `SHA256SUMS.txt`.

**Seventh session (2026-12-22): ready for other people to test**, asked for by the owner. `dist/TalesOfTheAbyss-0.5.0-fork.1-win.zip` (85 MB, `tools/package_release.ps1`,
[BUILDING.md](../BUILDING.md#with-clang-cl-on-windows)) is what a tester gets; published in the eighth session under the new name.
Fixed for it: the launcher offered upstream's signed releases, whose install would have replaced the fork's `toa.exe` (`launcher/release_key.inc` is the placeholder now: no
updates); the Visual C++ runtime was needed and not said (it is in the package); the package script asked for `toa_jp.exe` and upstream's key; `tools/clang_build_windows.bat`
had this PC's folders in it (it looks for Visual Studio, Ninja and LLVM now); the d-pad had no keys, so nobody could choose a reserve without a pad (I J K L now).
**A crash fixed**: the game closed by itself (0xC0000409, 4 of 4 starts) when the markers were first drawn after a save was loaded at 120 fps. The first overlay makes the swapchain again in the
middle of a frame's shows, which stops the show thread and empties `warpShowPredict()`; `gs_native_frame_rate.cpp` then called it (`std::bad_function_call` on the GS thread, no message in the log). Upstream's issue 14
(alt-tab, a new window size), fixed later there; the same check is here now. After it: the same start 3 times, and 14 sizes, minimizes and restores of the window in one run.
Scale and FrameRate `auto` are 1x and 60 on a graphics card that is part of the processor (`Device::integrated`); the launcher's Settings still name the monitor's values.
Measured with the PC idle, 14 s of walking in the save's room, defaults: RTX 3050 laptop, 3x, 119.9 pictures a second, 8.33 ms apart (p99 8.43, longest 9.1, from `PS2X_WARP_SHOW_STAMPS`);
Intel UHD (i5-11400H), 60.1 a second, none over 20 ms. Before the change the Intel card made 5 a second of the title at 3x. No battle was measured on it. `PS2X_FRAME_TIMES` rows above 60 fps are the posts to the show
thread, in pairs, not what the screen gets. The build from a clean clone works: `build.bat generate` 11 min, `clang_build_windows.bat` 33 min, and its game starts.
Not explained: `guide.idx` made after CONTINUE has 3 goals (steps 1001999, 1002000, 1002010) and 2 ways of map 648 that the ones made after loading a state have not, the owner's of 12-18 too.
Checked with the unzipped package in a new folder with a space and an accent in its name, with only Windows in the PATH: first start without the launcher and with it (disc
chosen in the dialog, Play, Stop), a new game, saving and loading with the keyboard alone, the move to a new version's folder, the integrated Intel GPU.
Not checked: another PC, Windows 10, an AMD card, a real pad, the retail (not undubbed) image, Linux and Proton. The title shows the game's own logo in the package: the Karma
Edition one is made from the game's art and stays out of it.
Misled: black pictures of the Intel run. The screen had gone off (after 5 minutes without use); keep it on in tests (`SetThreadExecutionState`, 0x80000003).

**Sixth session (2026-12-22): Legretta's side story, "A Bullet for Vandesdelca"** ([legretta-story.md](legretta-story.md)): seven chapters, four battles, two ways to end, played as her; the owner approved the outline and has not
played it yet. With it: a God-General on the party's side in the player's hands (`battle_guest`, [god-generals.md](god-generals.md)), the memory's host side shared by both stories (`story_memory`), its entry in the journal. What was checked and what
was not is in legretta-story.md. Failed on the way: her shots went backwards and hit nothing; after an arte joined to a blow she could not attack; the shot's second answer gave the first one's lines (index 1 read as the first thought); the garden took the
library's scene; the scenes showed Asch's body. The PC goes to sleep after 45 minutes without use: about six hours of that night were lost to it.

Fifth session (2026-12-21): Asch's side story at the Radiation Gate (8, finished in the fifth session), the side quest that teaches the resonance and the new events it rests on (6), the resonance's fighter held still (5), the music (7), the concept for
elements (Next 0), and the test tools in `tools/` ([README.md](README.md)).

**Study, not a feature: the God-Generals as playable fighters** ([god-generals.md](god-generals.md), 2026-12-21). They have whole movesets and the pad drives them in a prototype that is off by default
(`TOA_PLAY_ENEMY`). To go on: make their physical hits strike enemies when they are on the party's side, starting with Sync. The owner chooses the way (A to D there).
Failed on the way: formation numbers are the table position plus one (two runs with the wrong battle); moves without an arte kept the last one until +0x2B44 was cleared.

On the pad FIFO: `!dump PATH` (all EE RAM), `!shot` (a picture from the renderer, needs `PS2X_SCREENSHOT_DIR`), `!cmd TEXT` (a line for the hooks). The old run folders were
deleted in the clean-ups of 2026-12-18 and 2026-12-22; `build/runs` keeps r14 (the plain set-up) and r44 (the battle stress set-up).
Run numbers in the documents are history. The same clean-up took `build/recomp-out` (a copy of `generated/`, made again by `build.bat generate`)
and the old port's builds, runs and clang. **Do not delete `../toa-recomp/build/toolchain/ninja`**: this build uses it. `../toa-recomp/build` also
keeps `pcsx2` (with the copied saves; its `textures/SLUS-21386` is a junction to the HD pack), `cards`, `reference` and `rg`; its WSL distribution `toa-build` was removed on 2026-12-22.

The owner's current requests, in their order:

1. **Free run without holding L2: done** (below, "Changed from upstream"). Waiting for the owner to try it by hand with Luke on
   manual or semi-auto (their save has him on auto, where it never applies).
2. **The whole party in every battle: done on 2026-12-18**, with the pad, the rules and cards on the screen ([battle-roster.md](battle-roster.md)).
   Replaces the first swap (reserve-swap.md, now history; `src/reserve_swap.*` is gone). It rests on **128 MB of EE RAM**
   (`src/extended_ram.*`). Checked:
   - all seven characters, also Guy, Anise and Asch as reserves; 110 random swaps in 50 s in any state, twice, once with every
     allocation above 32 MB (`TOA_EXT_RAM=only`); 11 battles in a row in two runs (200 swaps), won and lost, back to the field;
   - frame times with a swap a second against the roster off: 16.64 and 16.63 ms, two presents of 3,366 over 20 ms (20.1, 20.7);
   - HP and TP stay with each one across swaps.
   - **added later the same day** (details in battle-roster.md): L2 stops the battle while choosing (49 choices, the fight's clock did not
     move a frame); the one who leaves dissolves into light and the other comes out of it; an arte is cut short after a third of a
     second instead of refusing the swap;
   - **experience**: right for who left, who came in and who never played, with level-ups and skills on the results screen;
   - **story battles**: boss formations 1C, 1E, 23, 24, 2B, 2E, 36, 37 and 43 with swaps, no crash (36 and 43 were only lost, never won, in
     the tests); 3B and 3D set up the reserves and were won, without a swap; 17 has its own smaller party. In 37 the last boss's
     script held Luke, then Tear, in the field;
   - stress with `tools/battle_stress.py`: about 400 swaps in 13 formations, the last 90 on the final code; frame times as without the roster (mean 16.63 ms, none over 22).
   Not checked: these fights inside the story itself (the tests start them from the ruins), sounds and voices by ear, two players, the
   weapon costume cases (`0x6A1790`), a state saved in a battle (loading one in a battle freezes the picture anyway, "Next" 1).
3. **Markers, side quests and a better journal: done on 2026-12-18** ([guide.md](guide.md)). The story's next place is read from the game's own
   scripts; a marker leads there map by map, L3 opens a journal over the stopped game. Checked in the pictures of test runs: an area in
   the Meggiora Highlands, exits (Daath, the highlands), the world map (Daath, Belkend), people in Sheridan and Daath's cathedral, the
   journal's pages; frame times with and without it are the same (16.64, 16.63 ms). **Not checked**: L3 and the journal's buttons on a real pad (tests
   use the FIFO and `PS2X_PANEL_SCRIPT`), flying the Albiore, a whole chapter played by its markers.
   - Since 2026-12-21 the journal also has the port's own quest (109 in all) with a short description, and the page Music.
   - **Side quests** (added later the same day): 108, with what is open, not ready, done and missed, read from the scripts with the running game's
     flags; teal marks on their people and places, a "Last chance" line before one closes. Compared with the test save's inventory only; seen in
     pictures: the journal's pages, a mark in Grand Chokmah, the line (with the story's step set by hand).
   - **The world map's small map**: the story's next place in gold, towns with open side quests in teal. Seen on foot outside Daath, where the gold
     mark lies on the game's own dot of the Meggiora Highlands; frame times there are the same with and without the guide (16.635 ms).
   - **Open**: things to examine have no mark, the small map in flight was not seen, the atlas (R3) has no marks.
   - Battles after it: formation 15B won twice with 25 swaps; the run over other formations was cut short (its window was closed), not repeated.
4. **HUD and 2D at 16:9**, all found on 2026-12-18; waiting for the owner to confirm in play:
   - numbers and letters out of place for one frame: a thread switch in the middle of a 2D call (`runtime/ee_hold.h`);
   - dark specks over the numbers and thin lines by the boxes: the filter read the next piece of the sheet; each piece is now drawn
     from its first texel's centre to its last's (`cutInside` in `src/battle_panels.cpp`; `TOA_HUD_CUT=0` is the game's way);
   - **the breaking glass that opens a battle** was squeezed into the 4:3 middle with white at the sides: pieces of the screen drawn over
     their own place are no longer squeezed (`screenPiece` in `src/widescreen.h`; `TOA_SCREEN_PIECES=squeeze` shows the old way).
   - Diagnosis: `TOA_HUD_LOG=N`, `TOA_SCREEN_PIECES=shots`. The straight edges in "Turbulence" are the arte's own cylinders, as far as
     the pictures tell; not compared with PCSX2.
5. **Luke's arte "Mirror Resonance": done on 2026-12-18** ([battle-roster.md](battle-roster.md)), waiting for the owner to try it. R3 in a battle:
   the fight stands still, two waves of light come into tune, and Asch fights in Luke's place for 30 s (40 TP), in the party or not.
   - Checked, on the ruins' stage: pictures of the whole change; R3 through the pad FIFO, again to call Luke back (0.5 s), Asch felled (Luke back with a
     quarter of his HP, refused afterwards); formations 15B, 1C and 2B won with it mixed into swaps, also with Asch in the field at the
     end; Luke's experience and HP right, Asch's record unchanged; 13,453 presents, mean 16.63 ms, one over 20 (22.3).
   - Not checked: a real pad, the sounds by ear, Luke on manual, Asch as a real member of the line-up, fights inside the story.
   - Open: the HUD keeps Luke's portrait; no entry in the artes menu (its number would go into the save).
   - Since 2026-12-21 it has to be learned (6), and nobody begins an attack while the light holds them (3 of 9 uses in a combo before, none of 19 after).
   - R3 is the game's own while the arte is not learned.
6. **Side quest for that arte, "The other half of the note": done on 2026-12-21** ([mirror-quest.md](mirror-quest.md)), waiting for the owner to play it:
   Luke's room, then the machine in Choral Castle. New scenes run in the game's own script language ([script-events.md](script-events.md)), which can carry more
   side quests. What was and was not checked is at the end of mirror-quest.md.
8. **Side story "The Sword at the Radiation Gate": built on 2026-12-21** ([asch-story.md](asch-story.md)), asked for by the owner after reading with them
   what the game tells of how Asch got the Sword of Lorelei (only told, never shown). Played as Asch alone at the Radiation Gate on the day of the
   descent: Van's guards, a Fonic Golem guarding the passage ring, Lorelei's voice and the Sword; a contained memory (everything is put back but
   flag 3202). Optional, from the flight log in Sheridan at step 4034080. Checked piece by piece with test starts (`TOA_ASCH_TEST`), the three battles
   balanced and measured. Second pass the same day, asked for by the owner: the ring's cameras redone from pictures; walked on foot from the landing down
   the tower to its middle (fixed: Luke on the field after a battle; the game's new game plus scene in the tower taking the map).
   **Fifth session, its open problems solved**: the way down is a leap of the memory from the landing to the ring's chamber (the tower on foot was
   the end's dungeon, without anything of this story); a lost or fled battle offers the fight again or lets the memory go, no game over; a save made during it
   is the game from before it; Luke no longer shown in Asch's place; cameras, light and the engineer in Sheridan put right; the ring's two lines
   walked. Played whole in one run, battles shortened; the checks, and what was not checked (sounds by ear, fleeing by pad), at the end of asch-story.md.
   On the way: `script_scene.h` (the scenes' commands, now shared with the mirror quest), `Function::include`, and the per-frame hook `Events::looped`.
7. **The player's own choice of music: done on 2026-12-21** ([music-player.md](music-player.md)), waiting for the owner to hear it: lists of the game's tracks and of their own
   files (MP3, OGG, FLAC, WAV) for exploring, the world map and ordinary battles, on the journal's page Music. Scenes and bosses keep theirs.

Test set-up that works: `python tools/play_plan.py` with a plan of steps (since 2026-12-21), or by hand `build\runs\r14\run.bat` (16:9, 3x, 60 fps cap); 25 s after start `!load` (the
ruins), then `!poke BD0C88 61`, `!poke BD0C8C 15B`, `!poke 6D2C0C 80060008` (a battle against two Ligan, a Knight Replica and a
Rune Replica; `!poke8 6D2EC9 0` sets Luke to manual). Pictures: `!shot` with `PS2X_SCREENSHOT_DIR` set (the picture without the port's own
overlays; `tools\grab_window.ps1` has the whole window, covered or not, and never reads the rest of the screen). **Set `PS2X_MEMCARD=0` in
test runs**: that spot is next to a save point, and a stray cross once opened the save screen (nothing was written). Buttons on the FIFO: `cross:0.2`; stick: `lup`, `ldown`, `lleft`,
`lright`; together with `+` (`lright+cross:0.4`). Start pauses a battle; Triangle opens its menu.

Battle addresses (USA build):

| What | Where |
|---|---|
| Battle state block B | `*(0x5D86E0)` (gp - 0x4E10), 0xC8C20 bytes; B+0x68 battle state (6 = fight), B+0x2290 active members, B+0x2292.. actor order, B+0x22B0.. button masks (attack 0x22B0, arte 0x22B2, guard 0x22B4, free run 0x22BE) |
| Actors | B+0x99070 + i*0x2D10, party 0..3, enemies from 4; per-slot models at B+0xBB4A0 + slot*0xA38 |
| Actor control byte +0x249 | bits 0..2 mode (0 manual, 1 semi-auto, 2 auto), bits 3..5 the model slot, bits 6..7 the pad |
| Manual control | state handler 0x664EE0 calls the mover 0x663EA0 every frame; auto actors never call it |
| Pads | `*(0x5D8078)` + pad*0x7C: left stick +0x30/+0x34 floats, held +0x38, pressed +0x40 |
| Line-up | game data G = `*(0x5D7808)`; G+0x661..+0x664 the party, G+0x665.. the reserves (ids 1-based); records at G+0x690 + (id-1)*0x350 |
| Heap | table `*(0x5D8010)`, 12 bytes a heap (+4 free list, +8 used list; block +4 next, +8 size); `malloc` 0x32AAB0, `free` 0x32AA70 |
| Who asks for a fighter's next action | `0x665A70(actor)`, once a frame, pad or AI: +0x6A, 0 none ([battle-roster.md](battle-roster.md)) |
| Artes' table; fields of fonons | 0xE667F0 with a map loaded; made by `0x69EA50`, looked for by `0x67B8E0` ([fof-design.md](fof-design.md)) |
| Overlay hooks | write `g_ps2RecompiledFunctionTable_btl[(address - base) >> 2]` (see `bind` in `src/battle_free_run.cpp`) |

Elsewhere (USA build):

| What | Where |
|---|---|
| Save flags | bit n at G+0x58; 2034 to 3299 are in no script. This fork's: 3200 (quest begun), 3201 (arte learned) |
| Script variables | `*(0x5F4FC0)` + 8 * n + 4; 0xE01 to 0xFFF are in no script. This fork's: 0xF00 (the light of a scene) |
| A map's script; its objects and triggers | manager +0x6654; scene `*(0x5D7AE4)` +0xC0 and +0x25C ([script-events.md](script-events.md), [guide.md](guide.md)) |
| Next map | G+0x3C4, start point +0x3CC, facing +0x3D8, change counter +0x3C8 (0x6D2C24, 0x6D2C2C, 0x6D2C38, 0x6D2C28) |
| Battle request | `*(0x5D780C)`: +8 stage, +0xC formation, +0x14 a track of its own |
| Music | `0x3374A0(track, channel, volume, fade)`; what plays: s16 at 0x5D68E0 + 2 * channel ([music-player.md](music-player.md)) |

## Building and running here

1. `set DISC=..\Tales of the Abyss (USA) [Partial Undub - JP Skits].iso` and `build.bat generate` (disc files, recompilers with MSVC,
   recompile; about 9 minutes).
2. `set JOBS=8` and `tools\clang_build_windows.bat` (it calls vcvars64, configures `build\clang` with Ninja and
   `cmake/toolchain-clang-cl-windows.cmake`, builds `toa` and `toa_launcher`). clang-cl 23.1.3 is unpacked in `build/toolchain`; Ninja
   comes from `../toa-recomp/build/toolchain/ninja` when it is there, else from the PATH or Visual Studio. First build 32 minutes, later ones a minute or two.
3. The game: `build\clang\bin\toa.exe --iso <image>`, or `toa_launcher.exe` next to it. Saves are in `build\clang\bin\savedata`, imported from
   an 8 MB card (`memcards\Mcd001.ps2`, read once). The owner's PCSX2 card is 64 MB, which the import refuses: its saves were copied into
   an 8 MB card with `tools/card_to_8mb.py`.
4. Test runs: `build\runs\r*\run.bat` set `PS2X_PAD_FIFO` (buttons, `!poke ADDR VALUE`, `!save`, `!load` written to a file while the game
   runs), `PS2X_FRAME_TIMES` (a CSV row per present), `PS2X_FPS_LOG`. A quick state of the ruins after loading the owner's save is
   `states/quick.state` (`!load` from the title). Starting a battle: `!poke BD0C88 <stage>`, `!poke BD0C8C <formation>`,
   `!poke 6D2C0C 80060008` (findings/007-maps.md).

## Changed from upstream

| Change | Where |
|---|---|
| Builds from the undubbed image: the retail branch at 0x2445E8 is put back and the retail SHA-1 checked | `tools/prep_elf.py` |
| clang-cl on a Windows host | `cmake/toolchain-clang-cl-windows.cmake` |
| The native renderer on Windows hosts: DXC's Windows build of the same release (upstream only built it from Linux) | `cmake/deps.cmake`, `src/render/CMakeLists.txt` |
| **Karma Edition title screen** (from toa-recomp): Tataroo Valley by night, Luke and Asch, "meaning of birth", the logo with "Karma Edition". On by default; `[Game] KarmaTitle = 0` or the panel's switch for the game's own title | `src/title_scene.*`, `src/render/title_logo.h`, the override in `src/render/gs_tex_pack.h`, `tools/karma_logo.py`; the logo picture goes in `<exe>/textures/karma` |
| **field60 no longer falls back to 30 when the sound queue drains an excess**: such a time-stretch is counted apart (`drainStarts`), the guard still reacts to a shortfall (speed, queue, late), underruns and pitch dips | `runtime/ps2xRuntime/src/lib/ps2_audio_queue.h`, comment in `src/field60.cpp` |
| **Battle free run on the left stick**, without holding L2 and without the Free Run skill; the d-pad keeps the line and jumps; attack, arte or guard go through the game's code. `[Game] FreeRun = 0` turns it off | `src/battle_free_run.*` |
| **HUD pieces out of place for one frame**: the checkpoints wait while a hook's 2D call runs | `runtime/.../runtime/ee_hold.h`, `ps2_runtime.cpp`, `src/widescreen.h`, `src/battle_panels.cpp` |
| Pad FIFO `!shots N`: pictures of the next N fields | `ps2_host_input.cpp`, `src/render/gs_native_backend.cpp` |
| `TOA_RAM_GUARD`: names who writes in given ranges of EE RAM (diagnosis, Windows) | `src/ram_guard.*` |
| **128 MB of EE RAM**, 96 of them added to the game's own heap; states made before load | `src/extended_ram.*`, `runtime/.../ps2_memory.h`, `ps2_save_state.cpp` |
| **The whole party in every battle**: reserves as parked fighters, swapped at once with L2 and the d-pad | `src/battle_roster.*`, `src/battle_files.*` |
| **Luke's arte "Mirror Resonance"**: Asch in his place for a while, on R3. `TOA_RESONANCE=0` turns it off | `src/battle_roster.*`, `src/battle_roster_ui.cpp` |
| **New events in the game's maps**, and the side quest that teaches the arte | `src/script_events.*`, `src/mirror_quest.*` |
| **The player's own choice of music**, on the journal's page | `src/music_player.*`, `src/music_deck.*`, `src/music_source.*`, `src/guide_ui.cpp`, `mixPass` in `src/cri_audio/rna_native.cpp`, `setHeldSource` in the sound sink |
| **Guide**: the story's next place marked in the world, the journal on L3. `[Game] Guide = 0` turns it off | `src/story_index.*`, `src/guide.*`, `src/guide_ui.cpp` |
| Test and research tools: timed steps with pictures, the scripts as text, disassembly, naming the music of a recording | `tools/play_plan.py`, `tools/sb7.py`, `tools/ee_dis.py`, `tools/heard_music.py` |
| Overlay layers over the game's picture; the reserves' cards | `src/host_ui.*`, `src/battle_roster_ui.*` |
| **16:9**: screen pieces (the battle's opening) keep their place; HUD pieces do not read past their cut | `src/widescreen.h`, `src/battle_panels.cpp` |
| Pad FIFO `!shot`: the native renderer saves the next field in `PS2X_SCREENSHOT_DIR` (works with the game window covered) | `ps2_host_input.cpp`, `ps2_save_state.*`, `src/render/gs_native_backend.cpp` |
| Pad FIFO `!dump PATH`: all 128 MB of EE RAM to a file, on the EE thread |  `runtime/.../ps2_host_input.cpp`, `ps2_save_state.*` |
| Pad FIFO `!poke8 ADDRESS VALUE` (one byte) | `runtime/.../ps2_host_input.cpp`, `ps2_save_state.*` |
| **Battle 2D at a wide picture** (from toa-recomp): the strategy label and the target's name no longer show cut at the edges; the end wave drawn whole | `src/battle_panels.*`, `src/im2d_keep.h`, two lines in `src/widescreen.h` |

field60 fix, checked in the ruins (map 315) with the audio rule on and `field60-learn.txt` deleted, a minute walking each: at 60
(`PS2X_FRAME_RATE=60`) 100 % of field frames at 60 after the entry step, 0 fall-backs, 3,580 presents in 59.5 s, none over 20 ms (max 19.0),
0 underruns, one drain stretch (queue 118 ms, speed 1.00); at the default 120 Hz, 100 % at 60, 0 fall-backs, two drain stretches. Before
(run r8, same scene): the drain stretches made 1 to 3 fall-backs a minute and the map was locked at 30 for three sessions.

Checked in the game (16:9, 3x): the title shows the scene and logo, a save loads from it into the ruins with Luke as he should be; in a
battle the side bands stay clear. Not checked: the title's song by ear, the switch in the panel by hand, the end wave of a battle,
the title on the PCSX2 renderer (the logo needs the native one).

Free run, checked in a battle (formation 347 on stage 0x61) with Luke set to manual (`!poke8 6D2EC9 0`: the control mode of player 1 is
game data +0x669, 0 manual, 1 semi-auto, 2 auto; the owner's save has Luke on auto, where the mover 0x663EA0 is never called): left stick up
ran Luke into the arena and the camera turned as in the game's free run; attack with the stick tilted attacked. Not checked by hand:
jump on d-pad up, backstep, magic guard, artes by direction while running, semi-auto, a second player.

## Next

0. **Put aside by the owner on 2026-12-21, to come back to**: elements and Fields of Fonons for the melee fighters ([fof-design.md](fof-design.md), a concept; three
   decisions are theirs: a choice of element or an automatic one, whether the damage becomes elemental, the table of elements).
1. A state load during a battle freezes the picture ([EVALUATION.md](EVALUATION.md), problem 2).
2. From toa-recomp, still to bring: the route player and the comparison with PCSX2 (pictures and RAM at a pad read;
   `src/debug/route.cpp`, `tools/run_route.py`, `tools/reference/pcsx2.py`), the compressed texture packs in VRAM (`src/texture_pack.cpp`,
   BC7) if the HD pack costs GPU time here; the import of cards over 8 MB in the game itself (for now `tools/card_to_8mb.py`).
3. Listen: music, voices, skits in Japanese.
4. At 60 the EE makes about 0.4 % more sound than the card takes (48,150 against 47,950 frames a second in the ruins): the queue drains an
   excess every 20 to 30 s. Harmless now; it may say the vertical blank's clock and the card's differ.

## What failed or misled

| Attempt | Result |
|---|---|
| Importing the owner's 64 MB PCSX2 card | refused, "too large": the import takes 8 MB cards only |
| `PS2X_SCREENSHOT_FIELDS` with 250 entries | arrived empty in the game; 40 work |
| A warp to the world map (8000) by poke, whatever the start point | lands on map 0: leave a town or a castle by its door instead (Choral Castle: `warp 106 -100 10 -100 -90`, `pos -245 5 -100`, cross), or load `states/world.state` |
| `!load` of a field state during a battle | the picture froze for good |
| Asch's side story: Asch made the only member with the game's `416` on everyone else | the four active places stayed empty (he was left in a reserve's place); the battle never finished loading. The port writes the line-up |
| Asch's side story: looking for that hang elsewhere first (a battle started while a scene still ran; the scene's models; the copy of Luke's strength) | none of them was it: the line-up was. The battle now starts after the scene has ended, as the game's own do, and was kept so; whether one started inside a scene would work was not tried again |
| Asch's side story: a thing made with object kind 11 and an Examine trigger | the prompt shows, nothing runs: that kind starts the Talk function (as in the mirror quest) |
| Asch's side story: the step 3033999 for the memory | in a new game plus the game's own silent scene of Asch in the tower ran and changed the map to Luke's room; 3033990 now |
| Asch's side story: walking the tower by straight lines | down to its middle; the way below was not found, and is not needed since the memory leaps over it |
| Asch's side story: a save made during it, with the kept game swapped in under a plain `EeHold` | the save held the memory: the builder outlives the hold's 1 ms and ended on the live data. `EeHold(cycles)` now, and `ctx->pc` checked after it |
| Asch's side story: going on after a battle as soon as it was asked for | the scene after it was let go at the request, so a flight counted as a win; the port now writes the outcome when the field is back |
| Asch's side story: the fight again after a loss | lost at once: his record still said "fallen" (+0x84) |
| Asch's side story: the HUD's portrait called Asch's from small pictures | it was Luke's; seen when the promotional pictures were made, fixed with flag 2003 and `45C(61, 0)` |
| Asch's side story: cameras copied from a scene of the game on the same map | empty floor: that scene's people stand elsewhere |
| Measuring a fight until the field is back | the results screen counts as battle mode and waits for a button: measure the fight state (B+0x68 = 6) |
| Free run tested with the owner's save as it is | nothing happened: Luke is on auto, where the mover is never called |
| Reserve swap: re-running the set-up calls without the game's clean-up (`0x668830`) first | about 270 KB lost per swap (`0x666360` allocates actor +0x20 each time) |
| Reserve swap: destroying only the model instance and animations, keeping the actor's action state | after Jade, the actor's old action and sound numbers were read in the newcomer's tables (suspected; the sound crash) |
| Reserve swap: the heap's largest free block as a leak measure | it falls at the first swap (fragmentation) and then stays; the total free is the measure |
| Pressing Start during a mystic arte to open the battle menu | the picture stayed on the arte's last frame while the game ran on (not looked into; Start is pause, the menu is Triangle) |
| Decoding the game's SLZ files with a window of zeros (`../toa-recomp/tools/analysis/slz.py`, not corrected there) | a few wrong bytes in some files; use `lzss` in `src/render/gs_tex_disc.cpp` or `unslz` in `src/reserve_swap.cpp` |
| Pressing Cross ten times to leave the results screen in the ruins | the party stands at a save point: it opened the save menu (on "No", nothing written) |
| Resonance: common effect 0xD made in the still at the newcomer | it froze, bright, in front of him until the still ended, and stood aside: a parked fighter's middle (+0x2854) is old. Taken out; the middle is now handed over |
| A host hook that changes guest memory, calls the original function and puts it back | a checkpoint inside makes the call return half way, and it resumes in the original, not the hook: hold it with `ps2x::EeHold`, or check `ctx->pc` |
| Reading a battle sheet's size from its raster (+0xC, +0x10) | it is the palettes' (16x2): the sheets are 256 a side |
| Starting a battle by poke while another one runs | CRI's sound code writes through a null handle: wait for the field first |
| A scene that waits for a character to arrive (`3F3(5, who)`) with something in the way | Luke ran on the spot for good: wait a number of frames |
| Putting a character of a scene a second time | two of them: take the first away before |
| Warping by poke to the map one is on | nothing happens: go to another one first; and a start point outside the drawn part falls for good |
| An overlay layer's `shows` that asks ImGui for the time | the game fell at its start: it is asked before ImGui is there |
| An arte's own element set to fire in the artes' table (+0x12), to make a field of fonons | no field: an event inside the arte's motion or effect makes it |
| The nearest distance the camera draws (`3F4(20, n)`) lowered for a whole scene | in the small room walls and arms came before the camera: only for close pictures |
| Decoding pieces of any length into a ring with room for one of 4,096 frames | bursts of wrong samples in the player's files: found by comparing a recording with the file, not by ear |
| Four games at once for tests | one stood almost still when its battle loaded: measure with one alone |
| Changing `runtime/ps2_memory.h` or `ps2_runtime_macros.h` | everything is compiled again, about an hour (the VU1 programs take most of it) |
