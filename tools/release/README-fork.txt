Tales of the Abyss: Rebirth PC, fork {VERSION} (Windows, 64-bit) - test version

A native Windows port of Tales of the Abyss (PlayStation 2, USA release SLUS-21386). This is a fork of Tales of the
Abyss: Rebirth PC by LostTheCodeInside, with new battle features, side stories, markers, a journal and a music player.

Bring your own disc: this package holds no game data. You need your own disc image (.iso) of the USA release; an
undubbed image made from the USA disc works too. The Japanese disc does not work with this package.

To play
  1. Unpack this zip into a new folder you can write to (not Program Files, not over another version of the port).
  2. Run toa_launcher.exe, choose your disc image, press Play.
  Needs Windows 10/11 64-bit, a Vulkan graphics card with a current driver and the Microsoft Edge WebView2 Runtime
  (part of Windows 11). Nothing else has to be installed.
  No WebView2? Start toa.exe: on its first start the game sets itself up from your disc image.
  "Windows protected your PC": choose More info, then Run anyway (the programs are not code-signed).
  Slow? Lower the internal resolution and the frame rate in Settings (1x and 60 are the lightest). With graphics that are
  part of the processor (Intel UHD and the like) the game starts at these by itself.
  The first start takes some seconds longer: the game reads its scripts from the disc once, for the markers.

What this fork adds            Pad            Keyboard
  Free run in battle           left stick     W A S D
  Bring in a reserve           L2, d-pad      1, then J K L (who comes in), I (who leaves)
  Journal, markers, music      L3             F      where you can walk
  Mirror Resonance             R3             G      in battle, once Luke has learned it
  Settings over the game       SELECT+START   F1     (hold the two buttons for a second)
In the journal and the settings, the keyboard uses the arrow keys, Enter and Esc.
Start of the side quest that teaches Mirror Resonance: the sword in Luke's room. PLAYING.md has the rest.

Reporting a problem: say where it happened and what you did, and attach logs\last_run.log.

Updates are by hand: unzip a new version into a new folder, then copy toa.ini and savedata\ from the old one.
Do not unzip the original project's releases over this folder: they replace this fork's game.

Settings, keys and saves: PLAYING.md. Changes: CHANGELOG.md.

Source code (GPL-3.0-or-later, see LICENSE): {SOURCE}
Licences of the third-party code: licenses\.

This is a fan project, not made, endorsed or supported by the game's developer or publisher. The original game,
its data, names and trademarks belong to their owners.
