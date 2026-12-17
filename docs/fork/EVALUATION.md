# Evaluation on the owner's PC (2026-12-17)

Upstream `f7b111c` (v0.5.0) built and run on Windows 11, i5-11400H (6 cores), 16 GB, RTX 3050 Laptop, 1600x900 at 120 Hz,
with the owner's undubbed image (`Tales of the Abyss (USA) [Partial Undub - JP Skits].iso`). Compared with the owner's
earlier port, `Azzulin/toa-recomp` (its `docs/STATUS.md`, ninth session).

## Build

| Step | Time | Notes |
|---|---|---|
| `build.bat generate` (disc, tools with MSVC, recompile) | ~9 min | 14,786 C++ files |
| Game with clang-cl 23.1.3 + Ninja, `-j 8`, below-normal priority | 32 min first build, 1 min after a CMake change | peak 13.3 GB in use on the whole PC (other programs included) |

Fork changes needed (committed): `tools/prep_elf.py` accepts the undubbed `SLUS_213.86` (puts the retail branch back at
0x2445E8 and checks the retail SHA-1), `cmake/toolchain-clang-cl-windows.cmake` (clang-cl on a Windows host), and DXC's
Windows build in `cmake/deps.cmake` so the native renderer is built on Windows (upstream builds it only on Linux hosts).

How it was run: `build/clang-build.bat` (vcvars64, Ninja from `../toa-recomp/build/toolchain/ninja`); run scripts in
`build/runs/r*/run.bat` with `PS2X_PAD_FIFO`, `PS2X_FRAME_TIMES`, `PS2X_FPS_LOG`. Saves: the owner's 64 MB PCSX2 card is
refused by the import ("too large"); its two ToA saves were copied into an 8 MB card (checked file for file) and imported.
`PS2X_SCREENSHOT_FIELDS` with 250 entries arrived empty; 40 work.

## Results, 16:9, 3x, native renderer, presents capped at 60 (`PS2X_FRAME_RATE=60`)

| Scene (one minute each) | Presents | Over 20 ms | Game ticks |
|---|---|---|---|
| Ruins (`aji_d01`, map 315), walking | 60.1/s | 0 of 3,615 (max 20.0 ms) | 60, with the audio rule off (below) |
| A town reached by a warp, walking | 60.1/s | 0 of 3,728 (max 19.5 ms) | 60 (100% of field frames) |
| Battle, formation 347 on stage 0x61, artes | 60.1/s | 0 of 4,195 (max 19.8 ms) | 60 |
| World map encounter battle | 60/s | not counted separately | 60 |

Default settings at 120 Hz: 120 presents a second, in-between frames from the game's own frames.

## Problems found

1. **field60 falls back to 30 on a false audio alarm.** In the ruins, at 120 Hz and at 60, every fall-back read
   "0 of 60 frames over 20.8 ms, mean 16.63 ms ... audio: time-stretch on, speed 1.000"; after two or three the map
   is locked at 30 for three sessions (`field60-learn.txt`). With `PS2X_FIELD_60_GUARD_AUDIO=0` the ruins stayed at
   60 for the whole minute with no late frame. The audio rule's time-stretch trigger (`src/field60.cpp:352`) fires
   here without a speed dip.
   **Fixed** in the fork: those were drain stretches (the queue 118-128 ms full, not short); see STATUS.md.
2. **A state load during a battle freezes the picture.** `!load` (F9) of a field state while a battle ran: the game
   went on (sound, ticks, `[fps-bar] counter 0.0 fps, game 120`) but nothing was presented again.
3. **Battle HUD at 16:9**: the enemy's name and the strategy label are cut at the screen's edges (the owner's
   port places them inside).
4. The warp to map 8000 (world map) with start point (0,0,0) landed in a town first, then in a field battle.

Their sound-bank guard engaged in a battle load (`[se-guard] battle loader waits for sound slot 2 ... goes on after 1
field(s)`): the hang it prevents is real on this machine's timing too.

Not done: pixel comparison with PCSX2, listening tests, the opening movie's speed.
