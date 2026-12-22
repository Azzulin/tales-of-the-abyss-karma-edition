#pragma once
#include <cstdint>

// The side story "A Bullet for Vandesdelca" (docs/fork/legretta-story.md): behind the lid of Tear's pendant is another sheet of Legretta's letter,
// and what it tells is played as her, from the night she broke into Daath's archive as Giselle Oslo to the shot she did not fire at Van.
// A memory (story_memory.h): when it ends the game is as it was, and only the flag that it was lived is kept. USA release only.
namespace toa::legretta_story
{
constexpr uint32_t kSeen = 3203u;         // the game's own flag, of a number no script uses
constexpr uint32_t kLetterRead = 1268u;   // the game's: Tear has read the letter in the garden, and her step for it is over
constexpr uint32_t kFirstStep = 4039200u; // from which the letter's scenes are (yur_i01_03 F1785)
constexpr int32_t kGardenMap = 622;       // Yulia City, the garden of selenia flowers (yur_i01_03)
constexpr int32_t kCityMap = 611;         // Yulia City, the round square before it (yur_t00e)
constexpr int32_t kNaveMap = 142, kOfficeMap = 146, kLibraryMap = 149; // Daath's cathedral (chu_i00_01, _05, _08)
constexpr uint32_t kSheet = 2393u;        // the sheet among the flowers, a thing to examine

void install(); // before story_memory::install and script_events::install
} // namespace toa::legretta_story
