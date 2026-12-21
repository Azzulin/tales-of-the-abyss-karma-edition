# The player's own choice of music

Since 2026-12-21, stage 1: the game's tracks. In the journal (**L3**), page **Music**: a list for exploring, for the world map and for battles. An empty list
is the game's own music. Stopping on a track lets one hear it. Kept in `music.ini` next to the program (`TOA_MUSIC_FILE` for tests); `TOA_MUSIC=0` turns it off,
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

The mix was recorded (`PS2X_CRI_REALTIME=0 TOA_CRI_AUDIO_DUMP=file.wav`) and each second compared with the disc's tracks by correlation:

- exploring: the chosen track; an ordinary battle: the battle list's; victory: the game's; then the chosen one from where it was (11 s before, 10.6 s after);
- Luke's room: the scene's own track (79) for its 26 s, the chosen one before and after; a battle with a track of its own (request +0x14 = 90): the game's;
- the world map from a state with its sequence playing: the chosen track; its list emptied there: the sequence again;
- a list of two: the second after two rounds of the first;
- the journal's page in pictures, what it writes; frame times in a battle with and without it: 16.64 ms, none over 20; no starved pass in the real-time path.

**Not checked**: by ear (the runs were mute, also the preview), a real pad on the page, the Albiore and the ferries, a whole chapter, sequences in places (the Tartarus).

## Next: the player's own files

miniaudio, already in the program (`ps2_audio_sink_impl.h`), decodes MP3, FLAC and WAV; Ogg needs stb_vorbis. A deck takes any 48 kHz stereo source: a folder `music`, files listed under
their own heading, evened out in loudness.
