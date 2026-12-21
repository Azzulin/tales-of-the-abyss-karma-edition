#pragma once
#include <cstdint>
#include <functional>
#include <memory>
#include <string>

#include "music_source.h"

// Tracks of the disc and the player's files, decoded ahead on a thread of their own (music_player.h). A deck keeps its place while it is
// not heard.
namespace toa::music_deck
{
constexpr uint32_t kDecks = 4u; // one for each moment, and the preview

// What a deck plays next, asked on the decoder's thread.
struct Next
{
    std::function<std::unique_ptr<music_source::Source>()> open; // none: nothing
    std::string name;
    uint32_t tag = 0u;
    uint32_t rounds = 0u; // after so many the next one is asked for, 0: it goes round for good
    bool fades = false;   // it goes round by itself, so its end is made with a fade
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
