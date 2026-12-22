# Installing on Windows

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

## Play

Keys, controller buttons, settings and the new features: [PLAYING.md](PLAYING.md).

## Bring your PCSX2 saves

This works **once, before the game has made its own `savedata\` folder**, and with an **8 MB** memory card file (PCSX2's
usual size).

1. Close PCSX2 and the game.
2. In the game's folder, make a folder named `memcards`.
3. Copy your PCSX2 card into it and name the copy `Mcd001.ps2`.
4. Start the game and choose **Continue**.

If you have already started the game, rename `savedata` first, which puts the saves made since then aside.
A card larger than 8 MB is refused. With Python and this repository, `tools/card_to_8mb.py` copies its saves to an 8 MB card:

```
python -I tools\card_to_8mb.py "C:\path\to\big card.ps2" Mcd001.ps2
```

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
| The launcher does not open | Install the [WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/), or run `toa.exe` |
| The disc image is refused | It must be the USA release (SLUS-21386) as a plain `.iso`. European and Japanese discs, `.chd`, `.cso` and `.bin`/`.cue` do not work |
| The game does not start, or the picture is black | Update the graphics driver. Make sure that the folder can be written to |
| The game is slow | In the launcher's **Settings**, lower the internal resolution and the frame rate. 1x and 60 are the lightest |
| The controller does nothing | Connect it before you start the game, then look at the launcher's **Controls** page |
| No sound | Check the volume of the game in Windows' volume mixer |
| Anything else | [Open an issue](https://github.com/Azzulin/tales-of-the-abyss-karma-edition/issues): say where it happened, what you did and which graphics card you have, and attach `logs\last_run.log` |
