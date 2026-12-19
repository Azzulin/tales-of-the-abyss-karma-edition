// The Japanese release (toa_jp): no multipliers and no encounter switch yet (mult_cheats.cpp holds USA addresses and is not compiled here). The
// launcher hides their rows for the Japanese disc.
#include "mult_cheats.h"

namespace toa::cheats
{
void installMultipliers(PS2Runtime &, const std::map<std::string, std::string> &)
{
}

void installNoEncounters(PS2Runtime &, const std::map<std::string, std::string> &)
{
}
}
