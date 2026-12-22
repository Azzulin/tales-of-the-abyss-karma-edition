<p align="center">
  <img src="docs/images/banner.svg" width="100%" alt="Tales of the Abyss: Rebirth PC, the PlayStation 2 game recompiled for Windows, Linux and macOS">
</p>

<p align="center">
  <a href="#this-fork">This fork</a> ·
  <a href="#getting-started">Getting started</a> ·
  <a href="#questions">Questions</a> ·
  <a href="docs/PLAYING.md">Playing</a> ·
  <a href="docs/BUILDING.md">Building</a> ·
  <a href="docs/fork/STATUS.md">Fork status</a> ·
  <a href="#credits">Credits</a>
</p>

> [!NOTE]
> **This is a fork.** It is a private working copy of
> [**Tales of the Abyss: Rebirth PC**](https://github.com/LostTheCodeInside/tales-of-the-abyss-rebirth-pc) by
> [LostTheCodeInside](https://github.com/LostTheCodeInside), the native PC port this repository is built on. Everything
> the port does (recompiler set-up, runtime, renderers, launcher, widescreen, 60 fps, saves) is their work. This fork
> adds new gameplay, side stories and quality-of-life features on top of it ([below](#this-fork)). It is based on
> upstream **v0.5.0** (`f7b111c`); upstream's later releases (0.6.0 to 0.7.0) are not merged yet.

Luke, Tear and the rest of the party, on your PC: *Tales of the Abyss* (PlayStation 2, 2006) as a native 64-bit
program for Windows, Linux and macOS. Same story, same battles, same world, now sharper, smoother and quicker to
load. The game's program is recompiled to C++ ahead of time, so there is no emulator and no BIOS in between.

> [!IMPORTANT]
> Bring your own disc: you need a disc image of the **USA release (SLUS-21386)** or, on Windows and Linux, the
> **Japanese release (SLPS-25586, experimental)**. Nothing from the game is included.

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/images/launcher-play-dark.png">
    <img src="docs/images/launcher-play-light.png" width="49%" alt="The launcher's Play page: the Play button, the main settings at a glance and the disc image check">
  </picture>
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/images/launcher-settings-dark.png">
    <img src="docs/images/launcher-settings-light.png" width="49%" alt="The launcher's Settings page: internal resolution, sharp scaling, texture upscaling and sharp text">
  </picture>
</p>
<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/images/launcher-controls-dark.png">
    <img src="docs/images/launcher-controls-light.png" width="49%" alt="The launcher's Controls page: a gamepad map and the keyboard and gamepad bindings">
  </picture>
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/images/launcher-cheats-dark.png">
    <img src="docs/images/launcher-cheats-light.png" width="49%" alt="The launcher's Cheats page: the built-in cheat list with switches">
  </picture>
</p>

## This fork

Built on upstream v0.5.0, since 2026-12-17. What it adds, with the document that explains each part:

### New in battle

| | |
|---|---|
| **The whole party in every battle** | Press **L2** and the battle stands still: left, down or right brings a reserve member in, up picks who leaves. The one who leaves dissolves into light and the other comes out of it; HP, TP and experience stay with each character. All seven characters, story bosses included ([battle-roster.md](docs/fork/battle-roster.md)) |
| **Free run without holding L2** | The left stick runs freely in battle, without the Free Run skill; the d-pad keeps the line and jumps. `[Game] FreeRun = original` restores the game's way |
| **Mirror Resonance, Luke's new arte** | Once learned, **R3** in battle: two waves of light come into tune and Asch fights in Luke's place for 30 seconds (40 TP); R3 again calls Luke back ([battle-roster.md](docs/fork/battle-roster.md)) |
| **HUD and 2D fixes at 16:9** | No more specks over the numbers, letters out of place for a frame, or the battle's opening squeezed into the 4:3 middle |

### New stories

| | |
|---|---|
| **Side quest "The other half of the note"** | Starts at the sword in Luke's room and ends at the machine in Choral Castle; Luke accepts what he is, and learns Mirror Resonance ([mirror-quest.md](docs/fork/mirror-quest.md)) |
| **Side story "The Sword at the Radiation Gate"** | The game only tells how Asch got the Sword of Lorelei; here it is played. Asch alone at the Radiation Gate on the day of the descent: Van's guards, a Fonic Golem at the passage ring, Lorelei's voice. Optional, from the flight log in Sheridan late in the story; a contained memory, after which the game is as it was ([asch-story.md](docs/fork/asch-story.md)) |
| **New scenes in the game's own script language** | Both are written as functions in the game's own event scripts, added to its maps at run time; the same way can carry more side quests ([script-events.md](docs/fork/script-events.md)) |

### Finding your way

| | |
|---|---|
| **Markers** | The story's next place in gold, side quests in teal, read from the game's own scripts; also on the world map's small map ([guide.md](docs/fork/guide.md)) |
| **Journal** | **L3** wherever you can walk: what to do next, 109 side quests with what is open, done or missed and a "Last chance" line before one closes, the Synopsis, and the music ([guide.md](docs/fork/guide.md)) |

### Look and sound

| | |
|---|---|
| **Karma Edition title screen** | Tataroo Valley by night, Luke and Asch, "meaning of birth", and the logo with "Karma Edition"; brought over from the owner's earlier port. `[Game] KarmaTitle = 0` for the game's own title |
| **Your own choice of music** | On the journal's Music page: playlists of the game's tracks and of your own MP3, Ogg, FLAC and WAV files, for exploring, the world map and ordinary battles. Scenes and bosses keep their own music ([music-player.md](docs/fork/music-player.md)) |

### Under the hood

- **128 MB of emulated EE RAM** (the PS2 has 32 MB): room for the reserve party and the new events. `TOA_EXT_RAM=0` goes back to 32 MB.
- **Builds from an undubbed image** of the USA disc: the retail branch is put back and the retail program checked.
- **Builds on Windows with clang-cl**, the native renderer included (upstream builds that renderer only from Linux).
- **Test tools**: timed play plans with pictures, a battle stress test, a reader for the game's map scripts, a disassembler for its program and overlays ([docs/fork/README.md](docs/fork/README.md)).

Most of this waits to be played through by hand; what was and was not checked is in [STATUS.md](docs/fork/STATUS.md).
Set aside for later: elements and Fields of Fonons for the melee fighters ([fof-design.md](docs/fork/fof-design.md)).

> [!TIP]
> Where to start reading: [docs/fork/STATUS.md](docs/fork/STATUS.md) (state, what comes next, what failed) and
> [docs/fork/README.md](docs/fork/README.md) (the map: features, buttons, settings, test switches, tools).

## What upstream's port does

### New in upstream 0.5.0

- **Japanese disc:** play your own SLPS-25586 disc image, with its own saves (experimental, Windows and Linux).
- **Widescreen:** see more of the world on 16:9, 21:9 and 32:9 screens (experimental).
- **In-game settings:** press F1, or hold SELECT + START for a second.
- **Smoother above 60 fps:** evenly spaced frames on Windows and Linux.

Everything else is in the [changelog](CHANGELOG.md).

### How it looks

| | |
|:---:|---|
| <img src="docs/images/tile-picture.svg" width="36" alt=""><br>**Picture** | 1x to 8x internal resolution, or matched to your monitor; 4:3, 16:9 or fill the window; the port's own Vulkan renderer, or PCSX2's GS renderer (Windows)<br><sub>PlayStation 2: 640×448, 4:3</sub> |
| <img src="docs/images/tile-widescreen.svg" width="36" alt=""><br>**Widescreen** | Shows more of the world at 16:9, 21:9 or 32:9, with menus at their normal size (experimental; Japanese disc: 16:9 only)<br><sub>PlayStation 2: 4:3</sub> |
| <img src="docs/images/tile-upscaling.svg" width="36" alt=""><br>**Upscaling** | Makes the game look sharper than it did on a PS2: texture upscaling (xBRZ, Hybrid, or AI on Windows), and texture packs in PCSX2's format (Windows and Linux)<br><sub>PlayStation 2: original textures</sub> |

### How it plays

| | |
|:---:|---|
| <img src="docs/images/tile-framerate.svg" width="36" alt=""><br>**Frame&nbsp;rate** | 60 fps; up to 240 fps on a fast monitor, with in-between frames (experimental)<br><sub>PlayStation 2: 30 fps in towns, dungeons and on the world map, 60 fps in battle</sub> |
| <img src="docs/images/tile-sound.svg" width="36" alt=""><br>**Sound** | HD audio for voices and music<br><sub>PlayStation 2: SPU2 at 48 kHz</sub> |
| <img src="docs/images/tile-controllers.svg" width="36" alt=""><br>**Controllers** | Xbox, DualSense, DualShock 4 and more, or the keyboard; button prompts in PlayStation, Xbox or keyboard style<br><sub>PlayStation 2: DualShock 2</sub> |

### Around the game

| | |
|:---:|---|
| <img src="docs/images/tile-saves.svg" width="36" alt=""><br>**Saves** | One file per save, next to the game; quick save states<br><sub>PlayStation 2: 8 MB memory card</sub> |
| <img src="docs/images/tile-launcher.svg" width="36" alt=""><br>**Launcher** | Disc check and first-start copy of the game's files, picture, sound and control settings, save backups, patch notes, cheats (a built-in list and your own .pnach files) |
| <img src="docs/images/tile-settings.svg" width="36" alt=""><br>**In-game settings** | Press F1, or hold SELECT + START for a second, to change settings without leaving the game |
| <img src="docs/images/tile-intro.svg" width="36" alt=""><br>**Intro** | Skip the publisher logos and the opening movie |

## Getting started

**From a test package** (`TalesOfTheAbyss-<version>-win.zip`, made with `tools/package_release.ps1`):

1. Unzip it into a new folder you can write to (not Program Files, not over upstream's version).
2. Run `toa_launcher.exe` and choose your disc image of the USA release (undubbed images work too).
3. Press **Play**. Buttons and what is new: [docs/PLAYING.md](docs/PLAYING.md).

It needs Windows 10/11 64-bit, a Vulkan graphics card and the Microsoft Edge WebView2 Runtime (part of Windows 11). The
Visual C++ runtime is in the package. There is no package for Linux or macOS.

**From source**, with your own disc image: [Building](#building). Then the same launcher, `build\clang\bin\toa_launcher.exe`.

The launcher of this fork does not update itself: upstream's releases would replace the fork's game.

Upstream's [releases](https://github.com/LostTheCodeInside/tales-of-the-abyss-rebirth-pc/releases) are the way to play
the port without this fork's additions. What they need:

| System | File, launcher and what it needs |
|---|---|
| Windows | `TalesOfTheAbyss-<version>-win.zip`, `toa_launcher.exe`. Windows 10/11 64-bit, a Vulkan graphics card, the Microsoft Edge WebView2 Runtime (part of Windows 11). "Windows protected your PC": choose **More info → Run anyway** (the programs are not code-signed) |
| Linux (experimental) | `TalesOfTheAbyss-<version>-linux-x86_64.tar.gz`, `toa_launcher`. x86-64 with glibc 2.35 or newer (Ubuntu 22.04, Debian 12, Fedora 36 or later), X11 or Wayland (through XWayland), Vulkan drivers and WebKitGTK ([packages](docs/PLAYING.md#linux-experimental)). Not yet tested on Linux hardware |
| macOS | `TalesOfTheAbyss-<version>-mac-arm64.zip`, `Tales of the Abyss.app`. Apple Silicon (M1 or later), macOS 14.4 or later. Not notarized: unpack the zip (Safari may already have done this), move the folder where you want it, run once in Terminal `xattr -dr com.apple.quarantine <folder>`, then open `Tales of the Abyss.app` |

> [!NOTE]
> This is still an early version: busy places such as towns can slow down on slower CPUs. If something breaks,
> please [open an issue upstream](https://github.com/LostTheCodeInside/tales-of-the-abyss-rebirth-pc/issues) (this fork's own additions: here). Settings and keys: [docs/PLAYING.md](docs/PLAYING.md).

## Questions

**Is this an emulator?**  
No. The game's program was translated to native code ahead of time and runs directly on your PC. For the picture you
can pick the port's own Vulkan renderer or, on Windows, PCSX2's GS renderer.

**Which disc do I need?**  
The USA release, SLUS-21386. An undubbed image made from the USA disc works too. On Windows and Linux you can also use
the Japanese release, SLPS-25586 (experimental). Other releases are not supported.

**Does it run on Steam Deck?**  
Add `toa.exe` to your Steam library and start it under Proton. On its first start it sets itself up from your disc
image without the launcher ([details](docs/PLAYING.md#launcher)).

**Where are my saves?**  
Next to the game, in `savedata`. The launcher's Saves page backs them up.

## Building

The build recompiles the game from your own disc image, so nothing builds without it. Visual Studio 2022, CMake and
Python 3: [docs/BUILDING.md](docs/BUILDING.md).
This fork also builds from an undubbed image of the USA disc, and with clang-cl on Windows, which is much quicker and
is how its packages are made ([With clang-cl on Windows](docs/BUILDING.md#with-clang-cl-on-windows)).

## Legal notice

- This is a fan project. It is not made, endorsed or supported by the game's developer or publisher, or anyone who
  holds rights to the game.
- This repository and its releases contain **no game data**: no disc image, no files from the disc, no graphics,
  sound, music or movies. The game's executable holds the game's program translated to native code only; at every
  start it reads the game's data from your disc image.
- To play you need your own copy of the USA disc or, on Windows and Linux, the Japanese disc. Other releases are not
  supported.
- The project sells nothing.

## Credits

This fork stands on the work of others:

- **[Tales of the Abyss: Rebirth PC](https://github.com/LostTheCodeInside/tales-of-the-abyss-rebirth-pc)** by
  **[LostTheCodeInside](https://github.com/LostTheCodeInside)**: the port itself. The recompiler set-up, the runtime,
  the native Vulkan/Direct3D 12 renderer, widescreen, 60 fps and above, the launcher, saves, cheats, texture upscaling,
  the Japanese disc, and the documented findings this fork relies on. Its README text, documents and pictures are kept
  here.
- **[PS2Recomp](https://github.com/ran-j/PS2Recomp)** by **ran-j**, the static recompiler and PS2 runtime the port is
  built with, with **TaylorNAlbarnaz**'s [`sotc-port` fork](https://github.com/TaylorNAlbarnaz/PS2Recomp) and
  **thiagordsfx**'s [Urban Reign port](https://github.com/thiagordsfx/urban-reign-recomp) (the IOP, the bridge to
  PCSX2's GS, `thirdparty/`).
- **[PCSX2](https://github.com/PCSX2/pcsx2)**: its GS renderer is built into the port, and it was the reference the
  tests here were compared against.
- **[Ace Combat 5 static recompilation](https://github.com/sal063/Ace-Combat-5-Static-recompilation)** (sal063): the
  IPU (movie) decoder.
- **[raylib](https://github.com/raysan5/raylib)**, **[SDL3](https://github.com/libsdl-org/SDL)**,
  **[Dear ImGui](https://github.com/ocornut/imgui)**: window, controllers, debug UI. This fork's music player decodes
  your files with the decoders raylib carries: **[dr_libs](https://github.com/mackron/dr_libs)** (dr_mp3, dr_flac,
  dr_wav) by David Reid and **[stb_vorbis](https://github.com/nothings/stb)** by Sean Barrett.
- **[LLVM](https://llvm.org/)** (clang-cl, lld) and Microsoft's
  **[DirectX Shader Compiler](https://github.com/microsoft/DirectXShaderCompiler)**: this fork's Windows build.
- **toa-recomp**, the owner's own earlier port of the game (private): the Karma Edition title screen and the battle 2D
  fix came from it.
- Everything else (xBRZ, libmpeg2, zlib, hidapi, WebView2, Roboto, Material Icons, Redump, decomp.me and more), with
  licences: [docs/CREDITS.md](docs/CREDITS.md).

*Tales of the Abyss* was made by Namco Tales Studio and published by Namco (now Bandai Namco Entertainment). This
project is not affiliated with them.

## Licence

[GPL-3.0-or-later](LICENSE), as upstream. The original game, its data, names and trademarks belong to their owners and
are not covered by this licence. Code adapted from other projects keeps its own notice (`licenses/`).
