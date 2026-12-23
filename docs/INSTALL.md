# Installing

[Windows](#windows) · [Linux](#linux) · [Steam Deck](#steam-deck)

The parts about saves, updates and problems at the end are for all three.

# Windows

## What you need

| | |
|---|---|
| **Windows** | 10 or 11, 64-bit. Tested on Windows 11 only |
| **Graphics card** | any with a current Vulkan driver. Install the newest driver from NVIDIA, AMD or Intel |
| **Processor** | Intel or AMD from about 2011 on (AVX). A faster one helps in towns |
| **Disk** | about 0.5 GB for the game, and about 4.5 GB for your disc image |
| **The game** | a disc image (`.iso`) made from your own copy of *Tales of the Abyss*, **USA release, SLUS-21386**. An undubbed image made from that disc works too |
| **For the launcher** | [Microsoft Edge WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/). Windows 11 has it |

You do not need a PlayStation 2 BIOS, an emulator or an HD texture pack. A pack is an optional extra
([how to add one](PLAYING.md#texture-packs)).

## Install

1. Open the [latest release](https://github.com/Azzulin/tales-of-the-abyss-karma-edition/releases/latest) and, under
   **Assets**, download `TalesOfTheAbyssKarmaEdition-<version>-win.zip`. ("Source code" is not the game.)
2. Right-click the zip, choose **Extract All** and pick a **new folder** that you can write to, for example
   `C:\Games\KarmaEdition`. Do not use Program Files, and do not extract over another version of the port.
3. Open the folder and run **`toa_launcher.exe`**.
   If Windows shows **"Windows protected your PC"**, choose **More info**, then **Run anyway**. This appears because the
   programs are not code-signed.
4. Choose your disc image when the launcher asks for it. It checks the image and copies the 11 small files the game
   starts from into `disc\`. The image itself stays where it is and is needed every time you play, so do not move it.
5. Press **Play**.

The first start takes some seconds longer: the game reads its scripts from the disc once, for the quest markers.

### Without the launcher

If the launcher does not open (no WebView2), run **`toa.exe`** instead. On its first start it asks for the disc image and
sets itself up. Settings are then in the game: press **F1**.

### Check the download (optional)

`SHA256SUMS.txt` in the release holds the zip's checksum. In PowerShell, in your download folder:

```powershell
Get-FileHash .\TalesOfTheAbyssKarmaEdition-*-win.zip
```

The two values must be the same.

# Linux

**Experimental.** This version was made and started on a virtual machine (Ubuntu 22.04) with a software renderer. It has not been played on
real Linux hardware yet: please [say how it goes](https://github.com/Azzulin/tales-of-the-abyss-karma-edition/issues).

You need a 64-bit Intel or AMD PC, a distribution with glibc 2.35 or newer (Ubuntu 22.04, Debian 12, Fedora 36, a current Arch, or later), a
Vulkan driver and your disc image (`.iso`, USA release, SLUS-21386).

1. From the [latest release](https://github.com/Azzulin/tales-of-the-abyss-karma-edition/releases/latest) download
   `TalesOfTheAbyssKarmaEdition-<version>-linux-steamdeck.tar.gz`.
2. Unpack it in your home folder: `tar -xzf TalesOfTheAbyssKarmaEdition-*-linux-steamdeck.tar.gz`. Keep the folder's files together.
3. Install what the launcher and the game use:

   | | |
   |---|---|
   | Ubuntu, Debian, Mint | `sudo apt install libwebkit2gtk-4.1-0 libopengl0 libglx0 libglu1-mesa libx11-6 libvulkan1 mesa-vulkan-drivers` |
   | Fedora | `sudo dnf install webkit2gtk4.1 libglvnd-opengl libglvnd-glx mesa-libGLU libX11 vulkan-loader mesa-vulkan-drivers` |
   | Arch | `sudo pacman -S webkit2gtk-4.1 libglvnd glu libx11 vulkan-icd-loader`, and `vulkan-radeon`, `vulkan-intel` or `nvidia-utils` |

   With an NVIDIA card, NVIDIA's own driver takes the place of the mesa one.
4. Run `./toa_launcher`, choose your disc image and press **Play**.

If the launcher does not start (no WebKitGTK 4.1), run `./steam-deck.sh` once: it works on any Linux.

# Steam Deck

**Experimental**, and not tried on a real Deck yet. It is the same download as for Linux; it runs without Proton.

1. Press the Steam button, choose **Power > Switch to Desktop**.
2. Open a browser there and download `TalesOfTheAbyssKarmaEdition-<version>-linux-steamdeck.tar.gz` from the
   [latest release](https://github.com/Azzulin/tales-of-the-abyss-karma-edition/releases/latest). Copy your disc image to the Deck too.
3. In the file manager, right-click the archive and choose **Extract**. Move the folder where you want to keep it, for example to your home
   folder.
4. In the folder, right-click **`steam-deck.sh`** and choose **Run in Konsole** (or open it and choose **Execute**). It asks for your disc image and adds
   the game to the menu and to Steam.
5. Go back to Game Mode (the icon on the desktop) and start **Tales of the Abyss Karma Edition** from your library, under **Non-Steam**.

The launcher needs a part that SteamOS does not have, so the settings are in the game: hold **View and Menu** (SELECT and START) for a second.
The sticks press for L3 and R3. If the game is not in Steam after step 4: **Games > Add a Non-Steam Game to My Library**.
The game starts at 1x and 60 fps on the Deck. Try 2x in the settings for a sharper picture.

# For every system

## Play

Keys, controller buttons, settings and the new features: [PLAYING.md](PLAYING.md).

## Bring your PCSX2 saves

In the launcher, open **Saves** and choose **Import PCSX2 saves**: **File** for a memory card (`.ps2`) or a `.psu` save,
**Folder** for a PCSX2 folder card. Your PCSX2 files are only read, and no save you already have is replaced. Then start the
game and choose **Load Game**.

The folder `savedata` is the same on Windows, Linux and Steam Deck: copy it to play on with your saves on the other system.

## Update to a new version

The launcher does not update itself.

1. Unzip the new version into a **new** folder.
2. Copy `toa.ini` and the folder `savedata\` from the old folder into it. If you use them, copy `music\`, `music.ini`,
   `textures\` and `states\` too.
3. Start the new version and load a save before you delete the old folder.

Do not unzip a release of *Rebirth PC* over Karma Edition: it replaces the game.

## Uninstall

Delete the folder (copy `savedata\` first if you want to keep your saves). The launcher makes shortcuts on the desktop only if you ask it to; delete those too.

## If something goes wrong

| What you see | What to do |
|---|---|
| "Windows protected your PC" | **More info**, then **Run anyway** |
| The launcher does not open | Linux: run `./steam-deck.sh`. Windows: install the [WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/), or run `toa.exe` |
| The disc image is refused | It must be the USA release (SLUS-21386) as a plain `.iso`. European and Japanese discs, `.chd`, `.cso` and `.bin`/`.cue` do not work |
| The game does not start, or the picture is black | Update the graphics driver. Make sure that the folder can be written to |
| The game is slow | In the launcher's **Settings**, lower the internal resolution and the frame rate. 1x and 60 are the lightest |
| The controller does nothing | Connect it before you start the game, then look at the launcher's **Controls** page |
| No sound | Check the volume of the game in Windows' volume mixer |
| Anything else | [Open an issue](https://github.com/Azzulin/tales-of-the-abyss-karma-edition/issues): say where it happened, what you did and which graphics card you have, and attach `logs\last_run.log` |
