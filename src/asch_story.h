#pragma once
#include <cstdint>

class PS2Runtime;

// The side story "The Sword at the Radiation Gate" (docs/fork/asch-story.md): Luke reads the Albiore III's flight log in Sheridan and,
// through the link, lives Asch's day at the Radiation Gate while the Outer Lands descended: Van's guards, the gate's guardian,
// and the Sword of Lorelei rising through the Sephiroth into his hand. Asch is played alone. It is a memory: when it ends the game
// is as it was before it began (the party, records, items, flags, the story's step), and only the flag that it was lived is kept.
// USA release only.
namespace toa::asch_story
{
constexpr uint32_t kSeen = 3202u;          // the game's own flag (saved with the game), of a number no script uses
constexpr uint32_t kFirstStep = 4034080u;  // after Luke hears in Sheridan that Asch took the Albiore III to the Radiation Gate
constexpr int32_t kSheridanMap = 380;      // the engineers' hall (mei_i01_00)
constexpr int32_t kGateMap = 436, kHallMap = 437, kRingMap = 438; // the Radiation Gate (nor_d00e, nor_d01, nor_d02)
constexpr uint32_t kLog = 2392u;           // the flight log, a thing to examine

bool active(); // the memory is being lived (EE thread or any; a snapshot of a flag)

void install(PS2Runtime &runtime); // before script_events::install
} // namespace toa::asch_story
