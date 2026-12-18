# Fork status

Updated 2026-12-18, third session in this fork. Upstream base: `f7b111c` (v0.5.0). Evaluation of that base on the owner's PC:
[EVALUATION.md](EVALUATION.md).

## Resume here

`build/clang/bin/toa.exe` is the newest build (all commits included). New test tools on the pad FIFO: `!dump PATH` (all EE RAM),
`!shot` (a picture from the renderer, needs `PS2X_SCREENSHOT_DIR`), `!cmd TEXT` (a line for the hooks). Run folders r15 to r35 in
`build/runs` (their `run.bat` and `fifo.txt` show how each test was driven).

The owner's current requests, in their order:

1. **Free run without holding L2: done** (below, "Changed from upstream"). Waiting for the owner to try it by hand with Luke on
   manual or semi-auto (their save has him on auto, where it never applies).
2. **Swapping a character for a reserve in the middle of a battle: works with every character tried (Luke, Tear, Jade, Anise, Asch).**
   The crash after Jade was our SLZ decoder, solved on 2026-12-18. Everything known is in [reserve-swap.md](reserve-swap.md).
   - Code: `src/reserve_swap.*`, still started from the pad FIFO only, `!cmd swap SLOT ID` (party slot 0..3, character id 1..7).
   - 64 swaps in one fight: no crash, no leak; a fight ended with Jade and Tear in, back to the field (runs r31, r32).
   - **Next:** the pad combination (L2 + d-pad) and the plan's rules (`../toa-recomp/docs/PLAN.md`, section 6, "Group C": 8 s
     interval, no invulnerability on entry, fallen reserves cannot be called), the weapon costume cases, experience after a swap.
   - Debug switches: `TOA_SWAP_TRACE=1` (each guest call of a swap), `TOA_RAM_GUARD="FROM-TO,..."` (who writes in those ranges of EE
     RAM, from the first swap on), `TOA_SWAP_CHECK=1` (0x570000..0x580000 compared after each call).
3. **HUD artifacts in battle "that show sometimes": found and fixed on 2026-12-18; waiting for the owner to confirm in play.** Parts of
   numbers and letters showed out of place for one frame (Guy's TP, "TIME" and "GRADE" on the results screen). The 16:9 squeeze
   of the 2D (`src/widescreen.h`) changes the vertices before RenderWare's Im2D handler and puts them back after it; a thread
   switch or interrupt inside the handler ended the call half way, the vertices were put back too early and the rest was drawn
   unsqueezed. Now `ps2x::EeHold` (`runtime/ee_hold.h`) lets the handler run to its end (at most 300,000 cycles).
   - Same battle, 100 s each: with `PS2X_EE_HOLD=0` (as before) over 1,000 calls cut half way and, in 90 pictures in a row, Luke's
     "166" outside its box for one field (run r33); with the fix none cut (r34), and none in r35 with three swaps, 150 pictures.
   - 39 s of that battle: 15 presents over 20 ms before, 0 after (one run each, so part of it may be chance).
   - The log says `[widescreen] 2D draw calls cut half way` if it ever happens again.
   - Not looked into: small dark specks above the HUD boxes and thin lines by the results labels, the same in every frame (likely
     the edge of a texture at 3x). Whole boxes that jump are the game's own shake when a member is hit.

Test set-up that works: `build\runs\r14\run.bat` (16:9, 3x, 60 fps cap) or a later run folder; 25 s after start `!load` (the
ruins), then `!poke BD0C88 61`, `!poke BD0C8C 15B`, `!poke 6D2C0C 80060008` (a battle against two Ligan, a Knight Replica and a
Rune Replica; `!poke8 6D2EC9 0` sets Luke to manual). Pictures: `!shot` with `PS2X_SCREENSHOT_DIR` set (the window may be covered;
`tools\grab_window.ps1` copies the screen and fails then). Buttons on the FIFO: `cross:0.2`; stick: `lup`, `ldown`, `lleft`,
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
| Overlay hooks | write `g_ps2RecompiledFunctionTable_btl[(address - base) >> 2]` (see `bind` in `src/battle_free_run.cpp`) |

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
| **HUD pieces out of place for one frame**: the checkpoints wait while a hook's 2D call runs | `runtime/.../runtime/ee_hold.h`, `ps2_runtime.cpp`, `src/widescreen.h`, `src/battle_panels.cpp` |
| Pad FIFO `!shots N`: pictures of the next N fields | `ps2_host_input.cpp`, `src/render/gs_native_backend.cpp` |
| `TOA_RAM_GUARD`: names who writes in given ranges of EE RAM (diagnosis, Windows) | `src/ram_guard.*` |
| **Reserve swap, in progress**: `!cmd swap SLOT ID` replaces a party member mid-fight (hide, clean-up, model, animations, weapon, set-up; reserves kept loaded at the battle's start). No pad combination or rules yet | `src/reserve_swap.*`; FIFO `!cmd` in `ps2_host_input.cpp`, `ps2_save_state.*` |
| Pad FIFO `!shot`: the native renderer saves the next field in `PS2X_SCREENSHOT_DIR` (works with the game window covered) | `ps2_host_input.cpp`, `ps2_save_state.*`, `src/render/gs_native_backend.cpp` |
| Pad FIFO `!dump PATH`: all 32 MB of EE RAM to a file, on the EE thread |  `runtime/.../ps2_host_input.cpp`, `ps2_save_state.*` |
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

0. Reserve swap in battle: see "Resume here" and [reserve-swap.md](reserve-swap.md).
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
| Free run tested with the owner's save as it is | nothing happened: Luke is on auto, where the mover is never called |
| `tools/grab_window.ps1` while another window covered the game | the picture was of that window (it copies the screen): use `!shot` with `PS2X_SCREENSHOT_DIR`, or check the state from RAM (`!dump`) |
| Reserve swap: re-running the set-up calls without the game's clean-up (`0x668830`) first | about 270 KB lost per swap (`0x666360` allocates actor +0x20 each time) |
| Reserve swap: destroying only the model instance and animations, keeping the actor's action state | after Jade, the actor's old action and sound numbers were read in the newcomer's tables (suspected; the sound crash) |
| Reserve swap: the heap's largest free block as a leak measure | it falls at the first swap (fragmentation) and then stays; the total free is the measure |
| Pressing Start during a mystic arte to open the battle menu | the picture stayed on the arte's last frame while the game ran on (not looked into; Start is pause, the menu is Triangle) |
| Decoding the game's SLZ files with a window of zeros (`../toa-recomp/tools/analysis/slz.py`, not corrected there) | a few wrong bytes in some files; use `lzss` in `src/render/gs_tex_disc.cpp` or `unslz` in `src/reserve_swap.cpp` |
| Pressing Cross ten times to leave the results screen in the ruins | the party stands at a save point: it opened the save menu (on "No", nothing written) |
| A host hook that changes guest memory, calls the original function and puts it back | a checkpoint inside makes the call return half way, and it resumes in the original, not the hook: hold it with `ps2x::EeHold`, or check `ctx->pc` |
