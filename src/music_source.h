#pragma once
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

// Where a deck's sound comes from (music_deck.h): a track of the disc, or a file of the player's. Always 48 kHz stereo.
namespace toa::music_source
{
class Source
{
public:
    virtual ~Source() = default;
    virtual bool decode(std::vector<int16_t> &stereo) = 0; // appends some frames, round and round; false: it cannot go on
    uint32_t rounds() const { return m_rounds; }           // how often its end was passed
    virtual void louder(float) {}                          // a file's: over what its loudness asks for

protected:
    uint32_t m_rounds = 0u;
};

std::unique_ptr<Source> ofDisc(const std::string &file); // of TO7BGM.CVM; null: not there, or not such a stream
// MP3, Ogg Vorbis, FLAC or WAV, brought to the loudness of the disc's tracks. Read whole; the first time it is measured as well (some
// tenths of a second), `known` keeps the result: 0 when not measured yet.
std::unique_ptr<Source> ofFile(const std::filesystem::path &file, float &known);
bool playable(const std::filesystem::path &file); // by its extension

// Loudness by BS.1770 (K weighting, blocks of 400 ms, gated), in LUFS; -70 for silence. The peak, 1 full scale.
struct Loudness
{
    float lufs = -70.0f, peak = 0.0f;
};
Loudness measure(Source &source, uint32_t seconds); // one round, or so many seconds
} // namespace toa::music_source
