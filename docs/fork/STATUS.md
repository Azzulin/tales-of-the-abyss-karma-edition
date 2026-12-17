# Fork status

Updated 2026-12-17. Upstream base: `f7b111c` (v0.5.0). Evaluation of that base on the owner's PC: [EVALUATION.md](EVALUATION.md).

## Building and running here

1. `set DISC=..\Tales of the Abyss (USA) [Partial Undub - JP Skits].iso` and `build.bat generate` (disc files, recompilers with MSVC,
   recompile; about 9 minutes).
2. `set JOBS=8` and `tools\clang_build_windows.bat` (it calls vcvars64, configures `build\clang` with Ninja and
   `cmake/toolchain-clang-cl-windows.cmake`, builds `toa` and `toa_launcher`). clang-cl 23.1.3 is unpacked in `build/toolchain`; Ninja
   comes from `../toa-recomp/build/toolchain/ninja`. First build 32 minutes, later ones a minute or two.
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
| **Battle free run on the left stick**, without holding L2 and without the Free Run skill; the d-pad keeps the line and jumps; attack, arte or guard go through the game's code. `[Game] FreeRun = original` turns it off | `src/battle_free_run.*` |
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

0. **Reserve swap in battle** (toa-recomp PLAN section 6, group C): the battle's per-member setup is being mapped first.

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
| A warp to the world map (8000) with start point 0,0,0 | landed in a town, then a field battle |
| `!load` of a field state during a battle | the picture froze for good |
