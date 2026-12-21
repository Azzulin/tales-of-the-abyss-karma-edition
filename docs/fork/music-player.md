# The player's own choice of music

Since 2026-12-21: the game's tracks and the player's files. In the journal (**L3**), page **Music**: a list for exploring, for the world map and for battles. An
empty list is the game's own music. Stopping on a track lets one hear it. Kept in `music.ini` next to the program (`TOA_MUSIC_FILE` for tests); `TOA_MUSIC=0` turns it off,
`TOA_MUSIC_LOG=1` tells what is asked and which list plays.

## How the game plays music

`0x3374A0(track, channel, volume, fade)` starts every track (-1 stops); a track that plays already goes on. Channel 0 has the places and scenes, channel 1 the
battles: the first pauses meanwhile and goes on after them. What each plays: s16 at 0x5D68E0 + 2 * channel. The table at 0x540A20 has {number, kind, file}: kind 4 an
ADX stream of `TO7BGM.CVM`, kind 1 a sequence on the sound chip (2 to 8 and 51: the world map, the Tartarus).

| Who asks | Which |
|---|---|
| a map | script variable 0x219, set for each map by library function 183, asked by 184 |
| a scene | library 215 and command 0x481 with a number of their own, or -1 |
| the world map | variables 0x152 to 0x154, by vehicle |
| a battle (`0x6AD490`) | the request's +0x14; when that is 0, variable 0x94 (0: 0x57): an ordinary battle |

## What is replaced (`src/music_player.*`)

The game goes on asking and playing as always. When the track is the place's own (not one of the story's moods a whole town gets: 66 to 98, 106), the world map's, or
an ordinary battle's, and that list has tracks, the voice that carries it gets other samples in the mixer (`mixPass` in `src/cri_audio/rna_native.cpp`). So its volume, fades and
pauses stay the game's, and a scene or a boss is heard as made, at once. A conversation that leaves the place's music on leaves the player's on too.

Sequences have no such voice: the game is given one of the disc's twenty placeholders instead, a different one for each, so a state still tells what was asked for. When
a list is made or emptied meanwhile the track is asked for again from the frame hook.

`src/music_deck.*` decodes on its own thread (CRI's formula, the header's loop), 1.5 s ahead, one deck a list: each keeps its place while it is not heard. In a list of several
a track plays two rounds and fades. The preview has the sound device while the game is held (`ps2_audio_sink::setHeldSource`).

## Checked on 2026-12-21

The mix was recorded (`PS2X_CRI_REALTIME=0 TOA_CRI_AUDIO_DUMP=file.wav`) and each second compared with the disc's tracks by correlation (`tools/heard_music.py`):

- exploring: the chosen track; an ordinary battle: the battle list's; victory: the game's; then the chosen one from where it was (11 s before, 10.6 s after);
- Luke's room: the scene's own track (79) for its 26 s, the chosen one before and after; a battle with a track of its own (request +0x14 = 90): the game's;
- the world map from a state with its sequence playing: the chosen track; its list emptied there: the sequence again;
- a list of two: the second after two rounds of the first;
- the journal's page in pictures, what it writes; frame times in a battle with and without it: 16.64 ms, none over 20; no starved pass in the real-time path.

**Not checked**: by ear (the runs were mute, also the preview), a real pad on the page, the Albiore and the ferries, a whole chapter, sequences in places (the Tartarus).

## The player's own files

MP3, Ogg Vorbis, FLAC and WAV in the folder `music` next to the program (made at the start; subfolders become headings). `folder=C:/...` in `music.ini` names another one, which
is only read. The page looks again each time it is entered, and has a row that opens the folder. A list keeps the name of a file that is not there now (`+name` in `music.ini`).

- `src/music_source.*`: raylib's copies of dr_mp3, dr_flac, dr_wav (this file's own, as raylib is built without FLAC) and stb_vorbis (raylib's). A file is known by its first bytes, not
  by its name, read whole, and brought to 48 kHz by a sinc of 48 taps in 512 blended phases.
- **Loudness**: the disc's tracks have a median of -14.3 LUFS (12 measured; -14 to -20 in places, -10.5 to -11 in battles). A file is measured by BS.1770 when it is first played and brought to
  -14, at most +12 dB and never over its peaks; in battles up to 3 dB more. Kept in `music-loudness.txt` by name and size.
- In a list of several a file plays once, to its own end; a track of the disc two rounds and a fade. One that cannot be played is passed over.
- Letters Roboto lacks come from Windows' fonts (`font()` in `src/guide_ui.cpp`).

Checked on 2026-12-21: made-up files at 44.1, 96, 48 and 44.1 kHz in the four formats, with Japanese and accented names, recorded from the mix and compared with the files: they differ by -72 dB
(FLAC, Ogg, MP3) and -62 dB (a WAV 40 dB below full scale), at the same loudness; a broken file passed over, a missing one kept; the page and two lists with the owner's own folder of MP3s, read
only; a battle with a FLAC at 96 kHz: 16.63 ms, none over 20. The first recording had bursts of wrong samples of 1 to 7 ms: a piece could be longer than the room left in the ring (`kMost`).
**Not checked**: by ear, "Open the folder" (it opens a window), files over an hour long, another system than Windows.
