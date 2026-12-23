# Playing

How to install, update and bring saves over: `INSTALL.md`, next to this file.

## Keys and buttons

These are the defaults. The launcher's **Controls** page changes them.

| PlayStation 2 | Xbox controller | Keyboard | In the game |
|---|---|---|---|
| Left stick | Left stick | W A S D | move |
| Right stick | Right stick | - | |
| D-pad up, down, left, right | D-pad | I, K, J, L | menus |
| Cross | A | Down arrow | confirm, talk, attack |
| Circle | B | Right arrow | cancel, artes |
| Square | X | Left arrow | guard |
| Triangle | Y | Up arrow | menu |
| L1, R1 | LB, RB | Q, E | |
| L2, R2 | LT, RT | 1, 3 | |
| L3, R3 (press the stick) | L3, R3 | F, G | |
| START | Menu | Enter | pause in battle |
| SELECT | View | Tab | |

| Key | In the game window |
|---|---|
| F1, or SELECT + START held for a second | the quick menu: achievements, journal, music, save state, settings |
| F3 | frame rate |
| F5, F9 | save and load a save state. Do not load one during a battle: the picture freezes |
| F11 | full screen |

## What Karma Edition adds

| | Pad | Keyboard | |
|---|---|---|---|
| Free run in battle | left stick | W A S D | the character must be on Manual or Semi-Auto. The d-pad keeps the line and jumps |
| Bring in a reserve | L2, then the d-pad | 1, then J K L or I | the fight stands still: left (J), down (K) or right (L) brings one in, up (I) picks who leaves |
| Mirror Resonance | R3 | G | in battle, once Luke has learned it: 40 TP, 30 seconds. Press again to call Luke back |
| Journal, markers, music | L3 | F | where you can walk. On the keyboard: arrow keys, Enter and Esc |

- **The other half of the note**, the side quest that teaches Mirror Resonance, starts at the sword in Luke's room.
- **The Sword at the Radiation Gate** (Asch) opens late in the story: the flight log on the upper floor of the engineers'
  hall in Sheridan.
- **A Bullet for Vandesdelca** (Legretta) opens late in the story, once you have read Legretta's letter: speak with Tear in
  Yulia City's garden.
- These two stories (Asch's and Legretta's) are **work in progress**: still being written and developed, not the final result. They
  are there to show that new content can be added to the game. The game says so before each one begins.
- After a side story the game is as it was before it. Save before you start one.
- **Your own music**: put MP3, Ogg, FLAC or WAV files in `music\` next to the game, then choose them on the journal's
  page Music.

### Achievements

The achievements of [RetroAchievements](https://retroachievements.org), a free community site. They are optional.

1. Make an account there, if you have none.
2. In the launcher, open **Settings > Karma Edition**, and under **RetroAchievements** choose **Sign in**. Your password goes
   to the site once and is not kept.
3. Start the game. A note in the upper right corner says how many you have. The list is in the quick menu (F1).

- They count in **casual mode**. The site does not allow hardcore mode or leaderboards for ports like this one.
- Nothing is followed while a cheat is on or while you play a side story.
- An achievement unlocked without internet is sent when the connection is back, so keep the game open until then.
- This is new. If one unlocks when it should not, or does not when it should, please report it to Karma Edition, not to
  RetroAchievements.

### Turning the new features off

Nothing here is required. In the launcher, open **Settings > Karma Edition**: the first switch turns everything off at
once, the others turn off one part each. A change counts from the next start of the game. The first switch is also in the
settings over the game (F1, then Settings).

Without the launcher, add the lines you want to `toa.ini`, next to the game, under `[Game]`, with the game closed:

| Line | What it does |
|---|---|
| `KarmaEdition = 0` | everything below is off, whatever the other lines say |
| `Party = 0` | the four who start a battle finish it; L2 is the game's own button |
| `FreeRun = 0` | free run needs L2 and its skill again |
| `MirrorQuest = 0` | no side quest "The other half of the note", and no Mirror Resonance on R3, even if Luke has learned it |
| `AschStory = 0` | no side story "The Sword at the Radiation Gate" |
| `LegrettaStory = 0` | no side story "A Bullet for Vandesdelca" |
| `Markers = 0` | no markers in the world or on the small map |
| `Journal = 0` | no journal; L3 is the game's own button |
| `Music = 0` | the game's own music everywhere, and no Music page in the journal. Your lists are kept |
| `Achievements = 0` | no achievements, even when you are signed in |
| `QuickMenu = 0` | F1, and SELECT + START, open the settings directly |
| `Dialogue = 0` | every line of a scene waits for the button; SELECT and R2 are the game's own there |
| `KarmaTitle = 0` | the game's own title screen (also in the settings over the game) |

- **Saves work either way.** A quest you began is where you left it when you turn it on again.
- **Save states** (F5) are different: do not load one made inside a side story after you turned that story off.
- With the journal off and the music on, the lists you made keep playing.
- Fixes stay on: they correct errors of the picture and sound, and change no rule of the game.

## Skipping, autosave and the title menu

- **Automatic lines**: tap SELECT during a scene or a talk, and the lines go on by themselves: after the voice, or after the time it
  takes to read them. Tap it again to turn this off. The game remembers it. Questions still wait for your answer.
- **Faster scenes**: hold R2 during a scene or a talk to play it three times as fast, without sound.
- **Skip a cutscene or movie**: hold Triangle for two seconds. A ring fills; letting go early cancels it. Choices and battles
  still wait for you.
- **Autosave**: the game saves by itself in save No. 50 after you enter a new area, at most once every two minutes, and right
  before a cutscene or a boss fight. A save of your own in No. 50 is never replaced; there is no autosave then. There is none
  during a side story either. `Autosave = off` under `[Game]` in `toa.ini` turns it off.
- **Title menu**: Continue loads the autosave, Load Game opens the list of saves, New Game+ starts a new game with Grade to
  spend in the Grade Shop. `TitleMenu = off` brings the game's own menu back.
- **Second artes page** (off by default, Settings > Game): L3 in the artes menu, L1 in battle.

## Launcher

`toa_launcher.exe` (next to `toa.exe`) checks the disc image, starts the game and writes `toa.ini`: picture,
display, game and sound settings, keyboard and gamepad controls, and backups of the memory cards and save states.
It needs the Microsoft Edge WebView2 Runtime (part of Windows 11). `toa_launcher.exe --play` starts the game at
once. `toa.exe` alone reads the same `toa.ini`.

While you play, F1 (fn + F1 on most Mac keyboards), or SELECT + START held for a second, opens the quick menu
over the game; **Settings** in it changes the picture and more. The game waits while it is open.

Without the launcher (no WebView2; on a Steam Deck use the Linux version instead, [INSTALL.md](INSTALL.md#steam-deck)): start `toa.exe`.
On its first start, when there is no `disc\` folder yet, it sets itself up from your disc
image the way the launcher does: it takes `Tales of the Abyss (USA).iso` or the one USA disc image (`.iso`) in its
folder, else it asks for the file. It copies the 11 files the game starts from into `disc\` and writes the image's
path into `toa.ini` (`[Game] Iso`). `toa.exe --iso <image.iso>` picks the image yourself. For the Japanese disc, start
`toa_jp.exe` the same way.

## Other discs and systems

Karma Edition is released for **Windows, Linux and Steam Deck**, for the USA disc. The sections about the Japanese disc and macOS describe
Rebirth PC: they matter only if you build the game for them yourself, which was not tried with Karma Edition.

### Japanese disc (Windows and Linux, experimental)

Choose a disc image of the Japanese release (SLPS-25586) in the launcher: it starts `toa_jp` in place of `toa`. The
texts and voices are those of your disc. Both discs can share one game folder:

- Saves are separate (`savedata/SLPS-25586/`); a save from one disc does not load on the other.
- 11 of the built-in cheats work. Your own `.pnach` files must be made for this disc (AA5EC3A3).
- Widescreen has 16:9 only for now.

### Linux and Steam Deck (experimental)

How to install: [INSTALL.md](INSTALL.md#linux). Everything Karma Edition adds is in the Linux version too, except the achievements
(Windows only for now).

`toa_launcher` is the launcher, with the same pages as on Windows; `toa` next to it is the game, which also starts
alone with the same `toa.ini`.
Keep the whole folder together and writable: `toa.ini`, `savedata/`, `logs/` and the
disc files (`disc/`, copied by the launcher from your disc image) are written there. The log of the last run is
`logs/last_run.log`. `toa_launcher --play` starts the game at once; Tools > Desktop shortcuts makes `.desktop`
files for that and for the launcher (GNOME may ask you to "Allow Launching" one the first time).

No WebKitGTK (SteamOS, for example): run `./steam-deck.sh` once, or `./toa` instead. On its first start it sets itself up from the disc image
(`.iso`) in its folder, as on Windows; with none there it says where to put it (or start `./toa --iso <image.iso>`).

It needs an x86-64 Linux with glibc 2.35 or newer, a Vulkan driver and these packages:

| | Packages |
|---|---|
| Ubuntu, Debian | `libwebkit2gtk-4.1-0 libopengl0 libglx0 libglu1-mesa libx11-6 libvulkan1`, and `mesa-vulkan-drivers` (AMD, Intel) or your NVIDIA driver |
| Fedora | `webkit2gtk4.1 libglvnd-opengl libglvnd-glx mesa-libGLU libX11 vulkan-loader`, and `mesa-vulkan-drivers` or your NVIDIA driver |
| Arch | `webkit2gtk-4.1 libglvnd glu libx11 vulkan-icd-loader`, and `vulkan-radeon`, `vulkan-intel` or `nvidia-utils` |

The game window is an X11 window; on Wayland it runs through XWayland. The renderer is Native (Vulkan); Renderer
`pcsx2` and AI texture upscaling are Windows-only (xBRZ and Hybrid work). There is no built-in updater: download the
new archive and copy `toa.ini` and `savedata/` into the new folder.
So far Linux has been tested only in software rendering, not yet on Linux graphics cards or with sound: please
report what you find.

### macOS

`Tales of the Abyss.app` is the launcher, with the same pages as on Windows; `toa` next to it is the game, which
also starts alone with the same `toa.ini`. Keep the .app, `toa`, `libSDL3.0.dylib` and `libMoltenVK.dylib`
together in one folder: `toa.ini`, `savedata/`, `logs/` and the disc files (`disc/`, extracted by the launcher
from your disc image) are written there. The log of the last run is `logs/last_run.log`.
The renderer is Native (Vulkan) through MoltenVK; Renderer `pcsx2` is Windows-only. Texture upscaling: Off,
xBRZ or Hybrid (a `toa.ini` from a PC with `esrgan` plays as xBRZ). No built-in updater: see README.txt.
Keys and controllers work as on Windows.
The programs are not signed by Apple: before the first start, run the `xattr` command from README.txt once on the
unpacked folder.

## Settings in toa.ini

All but the last are also in the launcher's Settings page.

| Key | Launcher | Values |
|---|---|---|
| `[Game] SkipIntro` | Game > Skip intro | `0` (default); `1` skips the publisher logos, and the opening movie when a save exists |
| `[Game] Field60` | Screen > 60 FPS in towns and dungeons | `1` (default); `0`: 30 there, as on the console |
| `[Input] ButtonIcons` | Game > Button icons | `playstation` (default), `auto` (follows the device pressed last), `xbox`, `keyboard` (the bound keys) |
| `[Audio] Interp`, `[Audio] AdxResample` | Sound > Audio quality | HD (default): `sinc16` and `sinc`; Original: `gauss` and `off`, the console's own sound sample for sample |
| `[Audio] MusicVolume`, `EffectsVolume`, `VoiceVolume`, `MovieVolume` | Sound > Music, Sound effects, Voices, Movies | `0` to `100` in steps of 5; `100` (default) is the game's own level, `0` turns that sound off. Mute still turns all sound off. Takes effect the next time the game starts |
| `[Display] Renderer` | Display > Renderer | `native-vk` (default): the port's own Vulkan renderer, which also draws the in-between frames above 60 fps (not in battle, which runs at 60); `pcsx2`: PCSX2's GS renderer. Without a usable Vulkan device the game starts with PCSX2's GS |
| `[Display] Widescreen` | Screen > Widescreen | `off` (default), `16:9`, `21:9`, `32:9`: shows more of the world to the sides, menus keep their size (experimental). It sets the picture's shape, so Aspect ratio waits while it is on. Japanese disc: `16:9` only |
| `[Game] SaveFormat` | none | one file per save in `savedata\` (default) or `card` (keep the memory card file) |

## Texture packs

**Optional**: the game does not need one. After importing a pack, the switch **Use the texture pack** in the same place turns it on
and off (`TexturePack = 0` under `[Display]` in `toa.ini` is off).

Settings > Textures and text > Import Texture Pack copies a pack in PCSX2's format (a `.zip` or a folder) into
`textures/SLUS-21386/replacements/` next to the game; packs made for PCSX2 can also be copied there by hand. The
Native renderer (Windows, Linux) and Renderer `pcsx2` (Windows) show them; the Native renderer shows a pack at most
at the chosen resolution. HD packs cost GPU time. The macOS launcher has no import yet.

## Saves

Saves are written next to the game (`savedata\`, or a memory card file with `SaveFormat = card`). The launcher's
Saves page backs them up.

Saves from PCSX2 (or a real PS2): Saves > Import PCSX2 saves. Choose File for a memory card (`.ps2`) or a `.psu` save, or
Folder for a PCSX2 folder card or a single save folder. Only saves of the disc you play come in. Nothing you have is
replaced: a save whose number is taken gets a free one, and your saves are backed up first. The game reads 8 MB of
saves, as on a PS2 memory card; what does not fit is listed and left out. Not available with `SaveFormat = card`.
