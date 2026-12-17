# Fork status

Updated 2026-12-17, end of the first session in this fork. Upstream base: `f7b111c` (v0.5.0). Evaluation of that base on the owner's PC:
[EVALUATION.md](EVALUATION.md).

## Resume here

Closed by the owner on 2026-12-17; everything committed and pushed to `origin`, no program left running. `build/clang/bin/toa.exe` is the
newest build (all commits up to "Battle free run" included).

The owner's two current requests, in their order:

1. **Free run without holding L2: done** (below, "Changed from upstream"). Waiting for the owner to try it by hand with Luke on manual or
   semi-auto (their save has him on auto, where it never applies).
2. **Swapping a character for a reserve in the middle of a battle: static mapping done (second session, 2026-12-17), no code yet.**
   Findings, the chosen approach (reload one model slot in place, reusing the same actor, with the game's own destroy and load calls)
   and the open questions for the run-time spike: [reserve-swap.md](reserve-swap.md). Run r15 measured the heap in five battles: 1.5 to 3.8 MB
   free in one block, steady while a battle runs; the worst swap measured needs about 1.4 MB, so the swap checks the heap first and
   refuses when it does not fit. The unpack buffer comes from the heap. Run r16: the HUD portrait follows the actor's id, nothing to
   load for it; the AI set-up is per actor and reruns with the swap; the weapon is per slot and reloads with the model. First swap started:
   its pieces are mapped ("Pieces for the first swap" in reserve-swap.md: hook `0x64FBB0` in state 6, host-side file read, the model
   from the resource registry, which the battle partly empties, weapons as a second step); **First swap works** (`src/reserve_swap.*`, pad FIFO
   `!cmd swap SLOT ID`): Tear for Anise and back 20 times in a fight, no leak, the game on at 60 (reserve-swap.md, runs r17, r18).
   Next: see the newcomer on screen, weapons, Jade (a model the battle unloaded), the 100-swap test, then the pad combination
   (L2 + d-pad) and the rules. The rest of this item is the
   original brief, kept for reference. The design and rules the owner
   approved are in `../toa-recomp/docs/PLAN.md`, section 6, "Group C: reserve swap" (hold L2 + a d-pad direction per reserve, 8 s interval,
   no invulnerability on entry, fallen reserves cannot be called; replace the content of a party slot, never a fifth slot). L2 is free for it
   now that free run no longer needs it. The plan asks for a spike first (go or no-go): map the per-member setup, measure free heap in heavy
   battles, swap a slot 100 times looking for leaks and stale pointers.

   A read-only agent was mapping the battle's per-member setup when the session ended; it was stopped before writing anything. Run it again
   (or do it by hand) with this brief: from the battle's start, every function that sets up a party slot (file load 0x68B330 and what
   decompresses and registers model, textures, motions, artes, sounds, AI; actor init 0x668010; HUD portrait and name), what each writes and
   whether it waits for the disc; where a slot's data is allocated and freed; every pointer to or index of a party actor held outside it
   (enemy targets +0x40, AI, camera, HUD, effects, the order list B+0x2292); the mid-battle join of enemy 0x11C (0x6B6A90: hide flags
   +0x246, timer +0x2578, line-up update 0x230B50) and whether it can bring a reserve in; what the results and experience code reads.
   Then choose between preloading reserves (spare actor slots + the game's hide/show) and reloading a slot in place.

   Known for it (read in this session's code; addresses are the USA build's):

   | What | Where |
   |---|---|
   | Battle state block B | `*(0x5D86E0)` (gp - 0x4E10), 0xC8C20 bytes; B+0x2290 active members, B+0x2292.. actor order, B+0x22B0.. button masks (attack 0x22B0, arte 0x22B2, guard 0x22B4, free run 0x22BE; defaults X, Circle, Square, L2) |
   | Actors | B+0x99070 + i*0x2D10, party 0..3, enemies from 4; per-slot models at B+0xBB4A0 + slot*0xA38 |
   | Actor control byte +0x249 | bits 0..2 mode (0 manual, 1 semi-auto, 2 auto), bits 3..5 an index, bits 6..7 the pad; set from game data +0x669 + index in 0x668010; 0x667B00 steps the mode |
   | Manual control | state handler 0x664EE0 (reached through a table) calls the mover 0x663EA0 every frame; auto actors never call it |
   | Pads | `*(0x5D8078)` + pad*0x7C: left stick +0x30/+0x34 floats, held +0x38, pressed +0x40 |
   | Line-up | game data G = `*(0x5D7808)`; G+0x661..+0x664 one character id per slot (1-based); records at G+0x690 + (id-1)*0x350 |
   | Overlay hooks | write `g_ps2RecompiledFunctionTable_btl[(address - base) >> 2]` (see `bind` in `src/battle_free_run.cpp`); calls inside the overlay go through that table |

   Test set-up that works: `build\runs\r14\run.bat` (16:9, 3x, 60 fps cap, `TOA_FREE_RUN_LOG=1`); 25 s after start `!load` (the ruins), then
   `!poke8 6D2EC9 0` (Luke manual), `!poke BD0C88 61`, `!poke BD0C8C 15B`, `!poke 6D2C0C 80060008` (a battle against two Ligan, a Knight
   Replica and a Rune Replica). Pictures of the game window: `powershell -File tools\grab_window.ps1 -Out shot.png`. Buttons on the FIFO: `cross:0.2`; stick:
   `lup`, `ldown`, `lleft`, `lright`; together with `+` (`lright+cross:0.4`). Start pauses a battle; Triangle opens its menu.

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
| **Reserve swap, first step**: `!cmd swap SLOT ID` replaces a party member mid-fight (model, animations, record; not weapons) | `src/reserve_swap.*`; FIFO `!cmd` in `ps2_host_input.cpp`, `ps2_save_state.*` |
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
| Pressing Start during a mystic arte to open the battle menu | the picture stayed on the arte's last frame while the game ran on (not looked into; Start is pause, the menu is Triangle) |
