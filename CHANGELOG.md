# Changelog

The versions named `karma` are Karma Edition's; the others are those of Tales of the Abyss: Rebirth PC, which it is based on.

## 0.5.0-karma.4 - 2026-12-22

### Added
- Achievements, through RetroAchievements (retroachievements.org), in casual mode. Sign in with your free account in the
  launcher, under Settings > Karma Edition. Your password is not kept, and nothing is sent until you sign in. This is new: it
  was tested against a server of our own, not yet with a real account. See docs/PLAYING.md.
- A quick menu over the game: F1, or SELECT + START held for a second. It has the achievements, the journal, the music, save
  state, load state and the settings those buttons opened before.
- Both are optional, as everything else: Settings > Karma Edition, or `Achievements = 0` and `QuickMenu = 0` in `toa.ini`.

### Changed
- The journal counts the side quests about six times faster, most often in 1 to 3 seconds after loading a game.

## 0.5.0-karma.3 - 2026-12-22

### Fixed
- The journal, opened soon after loading a game, said there were 0 side quests for as long as it stayed open. It shows "..."
  while they are counted (about 8 to 12 seconds after loading) and then the numbers, without closing it.

## 0.5.0-karma.2 - 2026-12-22

### Added
- Everything Karma Edition adds is optional now. The launcher has Settings > Karma Edition, with one switch for each part
  (the whole party in battle, free run, the side quest with Mirror Resonance, each side story, markers, journal, your own
  music, title screen) and one that turns all of it off. That one is also in the settings over the game (F1). Everything is on
  until you change it, and saves work either way.

### Changed
- `Guide = 0` and `FreeRun = original` in `toa.ini` still work. The new lines are in docs/PLAYING.md.
- With the markers off, the journal no longer speaks of marked places.

## 0.5.0-karma.1 - 2026-12-22

The first public version of Tales of the Abyss Karma Edition, on Rebirth PC 0.5.0. For the USA disc (undubbed images
too), on Windows.

### Added
- The whole party in every battle: L2 stops the fight, left, down or right brings a reserve in, up picks who leaves.
- Free run in battle on the left stick, without holding L2 and without the Free Run skill.
- Mirror Resonance, an arte of Luke's (R3 in battle), and the side quest that teaches it, "The other half of the note".
- Two side stories played as other characters: "The Sword at the Radiation Gate" and "A Bullet for Vandesdelca".
- Markers for the story's next place and for side quests, and a journal (L3) with what is open, done or missed.
- Your own choice of music, from the game's tracks and your own MP3, Ogg, FLAC and WAV files.
- The Karma Edition title screen: Luke and Asch by night in Tataroo Valley. The "Karma Edition" logo is made from the
  game's art, so it is not in the download, which shows the game's own logo.
- Credits and the licences of all libraries in the package (CREDITS.md, licenses).

### Changed
- The name: Tales of the Abyss Karma Edition, in the launcher, the windows and the download.
- The launcher does not look for updates: Rebirth PC's releases would replace Karma Edition.
- The Visual C++ runtime comes with the package.
- With graphics that are part of the processor, the automatic settings are 1x and 60 fps, whatever the monitor. Choose more in
  Settings if your PC is fast enough.

### Fixed
- The game could close by itself when the markers were first drawn after loading a save, and when the window changed size.

## 0.5.0 - 2026-12-15

### Added
- Japanese disc (experimental, Windows and Linux): choose a disc image of the Japanese release (SLPS-25586) in the
  launcher and play it with its own saves. 11 of the built-in cheats work on it; your own .pnach files must be made
  for the Japanese disc (AA5EC3A3).
- Widescreen (experimental): see more of the world on 16:9, 21:9 and 32:9 screens, with menus at their normal size.
  Turn it on in Settings > Screen. The Japanese disc has 16:9 only for now.
- In-game settings: press F1, or hold SELECT + START for a second, to change settings without leaving the game.
- Mac: the launcher now has the Cheats page too.

### Changed
- Updating from 0.4.0 on Windows: the launcher's "Update now" button won't work this one time. Download 0.5.0 from
  the release page and unzip it over your game folder. Your saves, settings and texture packs will stay, and the
  button will work again for the next update.
- Smoother above 60 fps on Windows and Linux (Native renderer): the frame rate stays at the rate you chose, with
  evenly spaced frames, and the FPS counter shows the frames you really see. In exchange, the picture can reach the
  screen a few milliseconds later.
- Busy towns are smoother above 60 fps: frames that used to be dropped now reach the screen.
- At 60 fps, AI texture upscaling finishes about four times as many textures per minute.
- The "No limit" frame rate now gets the same smoothness settings as 120 and 144.
- Sound mixing needs less CPU time.

### Fixed
- On Windows, the game now runs on processors without AVX2 (Intel and AMD from 2011 on). A processor without AVX gets
  a clear message instead of a crash.
- Undubbed images: skits now play their Japanese voices, and switching between the USA disc and an undubbed image in
  the launcher now updates the game files.
- Between the Katsbert ferry and the fall of Akzeriuth, the world map plays its own music again instead of the music
  of the last town.
- AI texture upscaling now also works above 60 fps.
- A save state made with a different disc image (for example USA and undub) is now refused with a message instead of
  loading with broken sound. Save states from 0.4.0 and older still load, with a warning.
- After Stop game, the launcher's Play page no longer stays on "In game".

## 0.4.0 - 2026-12-12

### Added
- The game can start without the launcher: on its first start it sets itself up from your disc image. This helps on
  Steam Deck and other SteamOS handhelds under Proton, and on Linux without WebKitGTK.
- Cheats: a Cheats page in the launcher (Windows and Linux) with a built-in list you can switch on and off, and
  your own PCSX2 .pnach files. Only codes that change the game's data work.

### Changed
- The game runs faster: it needs less CPU work for the same scenes.
- The music keeps its normal tempo when the game runs slowly.

### Fixed
- On Windows, the game now starts when the disc image is in a folder whose name has Japanese or other characters
  your system's language does not use.
- Loading a save state could make the music crackle in some scenes, such as the manor garden.

## 0.3.0 - 2026-12-09

### Added
- Texture packs: Settings > Textures and text imports a pack in PCSX2's format (a .zip or a folder), and the game
  shows its pictures in place of the originals. It works with the Native and PCSX2 renderers on Windows and with
  the Native renderer on Linux. HD packs cost GPU time. On the Native renderer a pack is shown at most at your
  chosen resolution.
- Works with the Quiver launcher; a copy installed through Quiver leaves updates to Quiver.
- The Native renderer keeps its own shader cache, so it no longer rebuilds its shaders after the graphics driver's
  cache is cleared.

### Changed
- The FPS display (F3) is now a small bar in the bottom-left corner that also shows frame time, memory use and,
  where available, GPU time and video memory.
- The Native renderer does less work per frame in battles, towns and on the world map.
- Sharp scaling uses less GPU time when the picture is stretched to the screen.

### Fixed
- The picture on the Native renderer is no longer slightly blurred vertically.
- On graphics cards that cannot run the Native renderer well (many AMD Radeon cards), the game now starts with
  another renderer instead of running very slowly.

## 0.2.0 - 2026-12-03

### Added
- Linux (experimental): the game and the launcher for 64-bit Linux in one archive. It needs glibc 2.35 or newer
  (Ubuntu 22.04, Debian 12, Fedora 36 or later) and Vulkan drivers. So far it has been tested only in software
  rendering, not yet on Linux graphics cards or with sound. See PLAYING.md for the packages it needs.
- macOS (Apple Silicon, macOS 14.4 or later): a native build of the game and the launcher (Tales of the Abyss.app)
  in one zip, with MoltenVK and SDL3. The launcher extracts the game's files from your disc image itself.
  Not on macOS: AI texture upscaling, the PCSX2 renderer and the built-in updater.
- HD button icons: above 1x resolution the button prompts are drawn sharp at the game's resolution, in the
  PlayStation, Xbox or keyboard style you chose. On by default; `NativeHdIcons=0` under `[Display]` in toa.ini
  turns them off.
- Texture upscaling (Settings > Upscaling, off by default): xBRZ, Hybrid, or AI on Windows. AI textures are
  prepared ahead and kept on disk; you choose how much space they may take (1 to 64 GB).
- Sharp text (Settings > Upscaling, off by default): letters and menu art stay clean instead of blurry at a raised
  resolution.
- Updates on Windows: from this version on, the launcher checks for a new release when it opens (Tools > Updates)
  and can install it in place. Your settings and saves stay as they are. Coming from 0.1.0, move to this version
  by hand once (PLAYING.md, "Updating from 0.1.0").
- First start also accepts an undubbed image made from the USA disc.

### Changed
- The launcher has a new look, with colours taken from the game icon, and uses big or maximized windows better:
  pages sit in the middle, Settings gets side tabs, and Play shows the disc and the log beside it.
- The chips under Play show the renderer, resolution, frame rate and the other main settings at a glance.
- Settings no longer jumps when you pick an option, and "Saved" shows on the toa.ini line.

### Fixed
- Button icons in help bars are no longer cut off on the left.
- With AI textures, item pictures in the camp menu show their upscaled version right away.

## 0.1.0 - 2026-11-29

Initial release.
