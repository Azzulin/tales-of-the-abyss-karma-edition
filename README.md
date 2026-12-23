# Tales of the Abyss Karma Edition

*Tales of the Abyss* (PlayStation 2, 2006) as a native program for Windows, Linux and Steam Deck, with new battle features, new side stories,
quest markers, a journal and your own music. The game's program is recompiled to C++ ahead of time: there is no
emulator and no BIOS.

**[Download](https://github.com/Azzulin/tales-of-the-abyss-karma-edition/releases/latest)** ·
[Install](docs/INSTALL.md) ·
[Play](docs/PLAYING.md) ·
[Build your own](docs/BUILDING.md) ·
[Credits](docs/CREDITS.md) ·
[Changelog](CHANGELOG.md)

> [!IMPORTANT]
> **Bring your own disc.** You need a disc image (`.iso`) made from your own copy of the **USA release (SLUS-21386)**.
> No game data is included, and please do not ask for disc images here.

> [!NOTE]
> **This is a fork.** The PC port itself is
> [**Tales of the Abyss: Rebirth PC**](https://github.com/LostTheCodeInside/tales-of-the-abyss-rebirth-pc) by
> [**LostTheCodeInside**](https://github.com/LostTheCodeInside). Karma Edition adds to it. It is based on version
> **0.7.0** of that project. See [Credits](#credits).

## Install in five steps (Windows)

Linux and Steam Deck: [docs/INSTALL.md](docs/INSTALL.md#linux). It is one download for both,
`TalesOfTheAbyssKarmaEdition-<version>-linux-steamdeck.tar.gz`, and it runs without Proton. **Experimental.**

1. Download `TalesOfTheAbyssKarmaEdition-<version>-win.zip` from the
   [latest release](https://github.com/Azzulin/tales-of-the-abyss-karma-edition/releases/latest).
2. Unzip it into a **new folder** you can write to, for example `C:\Games\KarmaEdition` (not Program Files, and not over
   another version of the port).
3. Run `toa_launcher.exe`. If Windows says it "protected your PC", choose **More info**, then **Run anyway**: the
   programs are not code-signed.
4. Choose your disc image.
5. Press **Play**.

You need Windows 10 or 11 (64-bit) and a graphics card with a current Vulkan driver. The longer version, with updates,
saves and what to do when something fails: [docs/INSTALL.md](docs/INSTALL.md).

## What Karma Edition adds

**All of it is optional.** Everything in the three tables below, except the fixes for 16:9, has its own switch in the
launcher under **Settings > Karma Edition**. One more switch there, also in the settings over the game (F1), turns
everything off at once: then the game plays as in Rebirth PC. Your saves work either way
([details](docs/PLAYING.md#turning-the-new-features-off)).

### In battle

| | |
|---|---|
| **The whole party in every battle** | **L2** stops the fight: left, down or right brings a reserve in, up picks who leaves. HP, TP and experience stay with each character. Story bosses included ([details](docs/fork/battle-roster.md)) |
| **Free run on the left stick** | No need to hold L2 or to learn the Free Run skill. The d-pad keeps the line and jumps |
| **Mirror Resonance** | A new arte for Luke. Once learned, **R3** calls Asch to fight in his place for 30 seconds (40 TP) ([details](docs/fork/battle-roster.md)) |
| **Clean 16:9 battles** | No specks over the numbers, no misplaced letters, and the battle's opening fills the whole width |

### New stories

These are fan-made. The texts are in English, without voice acting.

> [!WARNING]
> **Work in progress.** *The Sword at the Radiation Gate* (Asch) and *A Bullet for Vandesdelca* (Legretta) are still being written
> and developed. They are **not the final result**: they are here to show that new content can be added to the game. Scenes,
> texts and battles will change. The game says so too before each one begins.

| | |
|---|---|
| **The other half of the note** | A side quest that starts at the sword in Luke's room and teaches Mirror Resonance ([details, spoilers](docs/fork/mirror-quest.md)) |
| **The Sword at the Radiation Gate** | Played as Asch: how he got the Sword of Lorelei. Opens late in the game, from the flight log in Sheridan ([details, spoilers](docs/fork/asch-story.md)) |
| **A Bullet for Vandesdelca** | Played as Legretta: her years with Van. Opens late in the game, from Tear in Yulia City's garden ([details, spoilers](docs/fork/legretta-story.md)) |

### Finding your way, and music

| | |
|---|---|
| **Markers** | The story's next place in gold and side quests in teal, also on the world map's small map ([details](docs/fork/guide.md)) |
| **Journal** | **L3** where you can walk: what to do next, 109 side quests with a "Last chance" line before one closes, and the Synopsis ([details](docs/fork/guide.md)) |
| **Your own music** | Playlists of the game's tracks and your own MP3, Ogg, FLAC and WAV files, for exploring, the world map and ordinary battles ([details](docs/fork/music-player.md)) |
| **Achievements** | Those of [RetroAchievements](https://retroachievements.org), in casual mode, once you sign in with your free account ([details](docs/fork/retroachievements.md)) |
| **Quick menu** | **F1**, or SELECT + START held for a second: achievements, journal, music, save state and settings |
| **Karma Edition title screen** | Luke and Asch by night in Tataroo Valley. The downloadable version shows the game's own logo over it |

### What comes from Rebirth PC

All of this is LostTheCodeInside's work: the native port and its Vulkan renderer, 1x to 8x internal resolution,
60 fps and in-between frames up to 240 fps, widescreen (16:9, 21:9, 32:9), texture upscaling and texture packs, skipping
cutscenes, the autosave, New Game+, volume sliders, the import of PCSX2 saves, sharper movies, the
launcher, Xbox and PlayStation controllers, one file per save, save states, cheats and the settings panel in the game (F1).

## Controls for the new features

| | Controller | Keyboard |
|---|---|---|
| Free run in battle | Left stick | W A S D |
| Bring in a reserve | L2, then the d-pad | 1, then J K L (who comes in) or I (who leaves) |
| Mirror Resonance | R3 | G |
| Journal, markers, music | L3 | F |
| Quick menu (achievements, journal, music, save state, settings) | SELECT + START, held for a second | F1 |

All keys, and how to turn the new features off: [docs/PLAYING.md](docs/PLAYING.md).

## State of the project

This is an **early version**. It was tested on one Windows 11 PC, with an NVIDIA RTX 3050 laptop card and with Intel UHD
graphics, using an undubbed image made from the USA disc.

**Not tested yet:** Windows 10, AMD graphics cards, a physical controller on the new features, an unmodified USA image,
a real Steam Deck or Linux graphics card, and a whole playthrough. The Linux version was started and looked at on a virtual machine
with a software renderer only. The new stories and quests were tested scene by scene. Keep more than one save.

**Not included:** macOS and the Japanese disc. The code for them comes from Rebirth PC and was not built or tested here. On Linux and Steam
Deck there are no achievements yet.

### Reporting a problem

[Open an issue](https://github.com/Azzulin/tales-of-the-abyss-karma-edition/issues) with where it happened, what you did,
your graphics card and the file `logs\last_run.log`. Please do not attach files from the game, and do not report problems of
this version to Rebirth PC, PCSX2 or PS2Recomp.

## Build your own

Everything in the release can be built from this repository and your own disc image, with one command: about 45 minutes on a 6-core
laptop, after the tools are installed. It installs the tools it needs and can be started again after a stop. The guide is [docs/BUILDING.md](docs/BUILDING.md).

Windows:

```bat
git clone https://github.com/Azzulin/tales-of-the-abyss-karma-edition.git C:\karma
C:\karma\build_windows.bat "D:\path\to\your\image.iso"
```

Linux (on a Steam Deck add `--container`):

```sh
git clone https://github.com/Azzulin/tales-of-the-abyss-karma-edition.git karma
./karma/build_linux.sh "/path/to/your/image.iso"
```

How the code is organised, and how new battles, scenes and quests are made:
[docs/fork/README.md](docs/fork/README.md).

## Questions

**Is this an emulator?**
No. The game's program was translated to native code ahead of time and runs directly on your PC. One of the two
renderers you can choose is PCSX2's.

**Which disc do I need?**
The USA release, SLUS-21386. An undubbed image made from the USA disc works too. European and Japanese discs do not work
with the released package.

**Do I have to use the new features?**
No. Turn off the ones you do not want, or all of them, in the launcher under **Settings > Karma Edition**. What is off
follows the original game's rules, and its buttons do what they did there.

**Do I need an HD texture pack?**
No. The game is complete with only your disc image, and no pack is included. If you have one in PCSX2's format, you can add
it in the launcher under **Settings > Textures and text > Import Texture Pack**, and switch it on or off there at any time
([details](docs/PLAYING.md#texture-packs)).

**Can I use my PCSX2 saves?**
Yes, from an 8 MB memory card: [docs/INSTALL.md](docs/INSTALL.md#bring-your-pcsx2-saves).

**Does it update itself?**
No. Download the new version and move your settings and saves over
([how](docs/INSTALL.md#update-to-a-new-version)). Do not unzip a Rebirth PC release over it: that replaces Karma Edition.

## Credits

Karma Edition exists because of other people's work. The full list, with licences, is in
**[docs/CREDITS.md](docs/CREDITS.md)**.

| Who | What |
|---|---|
| **[LostTheCodeInside](https://github.com/LostTheCodeInside)** | **[Tales of the Abyss: Rebirth PC](https://github.com/LostTheCodeInside/tales-of-the-abyss-rebirth-pc)**, the PC port this is built on. You can support them on [Ko-fi](https://ko-fi.com/lostthecodeinside) |
| **[ran-j](https://github.com/ran-j)** and contributors | [PS2Recomp](https://github.com/ran-j/PS2Recomp), the static recompiler and PS2 runtime |
| **[LightVelox](https://github.com/LightVelox)** | The [`sotc-port` branch of PS2Recomp](https://github.com/LightVelox/PS2Recomp) and the [Shadow of the Colossus port](https://github.com/LightVelox/sotc-vibe-pc) |
| **[thiagordsfx](https://github.com/thiagordsfx)** | The [Urban Reign port](https://github.com/thiagordsfx/urban-reign-recomp), where the runtime, the IOP and the bridge to PCSX2's renderer come from |
| **[PCSX2 team](https://github.com/PCSX2/pcsx2)** | The GS renderer, and the emulator used as the reference for how the game should look |
| **[sal063](https://github.com/sal063)** | The movie (IPU) decoder, from the [Ace Combat 5 recompilation](https://github.com/sal063/Ace-Combat-5-Static-recompilation) |
| **[Azzulin](https://github.com/Azzulin)** | Karma Edition: its features, side stories and direction |
| **Claude** (Anthropic) | The AI assistant Karma Edition's code and documents were written with |
| **Namco Tales Studio** and **Namco** (now Bandai Namco Entertainment) | *Tales of the Abyss*, the original game |

## Legal notice

- This is a non-commercial fan project. It is not made, endorsed or supported by Bandai Namco Entertainment or anyone
  who holds rights to the game.
- The repository and its releases contain no disc image and no files from the disc: no graphics, sound, music or movies.
  The released `toa.exe` holds the game's program translated to native code, and reads everything else from your disc
  image each time it starts.
- *Tales of the Abyss*, its data, names and trademarks belong to their owners.

## Licence

[GPL-3.0-or-later](LICENSE), as Rebirth PC. Code from other projects keeps its own notice
([licenses/](licenses/)). The licence does not cover the original game.
