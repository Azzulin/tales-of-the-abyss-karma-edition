#pragma once
#include <cstdint>
#include <memory>
#include <string>

// Tracks of the disc's music archive, decoded ahead on a thread of their own (music_player.h). A deck keeps its place while it is
// not heard.
namespace toa::music_deck
{
constexpr uint32_t kDecks = 4u; // one for each moment, and the preview

// What a deck plays next, asked on the decoder's thread: the file's name, empty for nothing; once: it ends after two rounds.
struct Next
{
    std::string file;
    uint32_t tag = 0u;
    bool once = false;
};
using Ask = Next (*)(uint32_t deck, bool again); // again: the track before ended (else: from the start)

void start(Ask ask);
void restart(uint32_t deck);               // drops what is decoded and asks again (a short fade covers the cut)
void hear(int deck);                       // which one take() gives, -1 none; it comes in softly
void volume(uint32_t deck, int percent);
bool take(int16_t *stereo, uint32_t frames);               // of the deck that is heard; false: none is
bool takeFrom(uint32_t deck, int16_t *stereo, uint32_t frames); // of one deck (the preview)
uint32_t begun(uint32_t &tag);             // how many tracks were begun to be heard, and the last one's tag
} // namespace toa::music_deck
