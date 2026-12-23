Tales of the Abyss Karma Edition {VERSION} (Linux x86-64 and Steam Deck, experimental)

A native Linux port of Tales of the Abyss (PlayStation 2, USA release SLUS-21386), with new battle features, side
stories, markers, a journal and a music player. It is a fork of Tales of the Abyss: Rebirth PC by LostTheCodeInside, who
made the port. This is an early version.

Bring your own disc: this package holds no game data. You need your own disc image (.iso) of the USA release; an
undubbed image made from the USA disc works too. European and Japanese discs do not work with this package.

To play on Linux
  1. Unpack this archive into a folder you can write to (your home folder) and keep its files together.
  2. Run ./toa_launcher, choose your disc image, press Play.
  Needs glibc 2.35 or newer (Ubuntu 22.04, Debian 12, Fedora 36 or later), a Vulkan driver and WebKitGTK 4.1; INSTALL.md
  has the packages for Ubuntu, Debian, Fedora and Arch. No WebKitGTK? Run ./steam-deck.sh once.

To play on a Steam Deck
  1. Desktop Mode: unpack this archive, for example into your home folder.
  2. Right-click steam-deck.sh > Run in Konsole. It asks for your disc image and adds the game to Steam.
  3. Game Mode: start the game from your library, under Non-Steam.
  The settings are in the game: hold View and Menu (SELECT and START) for a second.

Experimental: tried on a virtual machine with a software renderer, not yet on a real Deck or graphics card.
Not on Linux: achievements, AI texture upscaling (xBRZ and Hybrid work), the PCSX2 renderer.

What Karma Edition adds        Pad            Keyboard
  Free run in battle           left stick     W A S D
  Bring in a reserve           L2, d-pad      1, then J K L (who comes in), I (who leaves)
  Journal, markers, music      L3             F      where you can walk
  Mirror Resonance             R3             G      in battle, once Luke has learned it
  Settings over the game       SELECT+START   F1     (hold the two buttons for a second)
In the journal and the settings, the keyboard uses the arrow keys, Enter and Esc.
The stories of Asch and Legretta are work in progress: still being written, not the final result.
Start of the side quest that teaches Mirror Resonance: the sword in Luke's room. PLAYING.md has the rest.

Reporting a problem: {SOURCE}/issues
Say where it happened, what you did and which graphics card you have, and attach logs/last_run.log.

Updates are by hand: unpack a new version into a new folder, then copy toa.ini and savedata/ from the old one.
Do not unpack a release of Rebirth PC over this folder: it replaces Karma Edition.

Installing: INSTALL.md. Settings, keys and saves: PLAYING.md. Changes: CHANGELOG.md.

Credits (all of them, with licences, in CREDITS.md)
  Rebirth PC, the PC port              LostTheCodeInside
  PS2Recomp, recompiler and runtime    ran-j and contributors; the sotc-port branch by LightVelox / TaylorNAlbarnaz
  Urban Reign port, runtime and IOP    thiagordsfx
  PCSX2, GS renderer                   the PCSX2 team
  Ace Combat 5 port, movie decoder     sal063
  Karma Edition                        Azzulin, with the AI assistant Claude (Anthropic)
  Tales of the Abyss, the game         Namco Tales Studio and Namco (now Bandai Namco Entertainment)

Source code (GPL-3.0-or-later, see LICENSE): {SOURCE}
Licences of the third-party code: licenses/.

This is a non-commercial fan project, not made, endorsed or supported by the game's developer or publisher. The original
game, its data, names and trademarks belong to their owners.
