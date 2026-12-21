#pragma once
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

class PS2Runtime;

// The player's own choice of music (docs/fork/music-player.md): lists of the game's tracks and of the player's files for exploring, for the world map and for
// ordinary battles. The game goes on asking for its music as always and plays it on its own voice, with its volume, fades and
// pauses; only the sound that voice carries is another one. A scene, a boss or anything else that asks for a track of its own is heard
// as the game made it. USA release only.
namespace toa::music_player
{
enum Moment : uint8_t { Explore, World, Battle, kMoments };

struct Track
{
    uint16_t id = 0u;               // the game's number; from kOwn on the player's files, in this run
    std::string file, name;         // file: of the disc, or below the folder
    std::string group;              // the heading it stands under in the list
};
constexpr uint16_t kOwn = 1000u;
using Tracks = std::shared_ptr<const std::vector<Track>>;
Tracks tracks();                    // the player's files first. Any thread
void look();                        // for files put into the folder or taken out. Main thread
std::filesystem::path folder();

// The lists. Main thread; kept in music.ini next to the program.
struct List
{
    std::vector<uint16_t> tracks; // empty: the game's own music
    bool shuffle = false;
    int volume = 100; // percent
};
const List &list(Moment moment);
void toggle(Moment moment, uint16_t track);
void clear(Moment moment);
void setShuffle(Moment moment, bool on);
void setVolume(Moment moment, int percent);
void preview(uint16_t track); // heard while the game stands still; 0: none

// The last track begun and how many were, to tell its name. Any thread.
struct Playing
{
    uint16_t track = 0u;
    uint32_t count = 0u;
};
Playing playing();

// For the mixer of the game's music (cri_audio/rna_native.cpp): the next `frames` stereo frames at 48 kHz in place of the voice's own;
// false: the game's.
bool fill(int16_t *stereo, uint32_t frames);

void install(PS2Runtime &runtime, std::filesystem::path dataDir);
} // namespace toa::music_player
