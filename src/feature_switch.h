#pragma once
#include <cstdlib>

// What Karma Edition adds can be left out, all of it or each part: [Game] KarmaEdition, Party, FreeRun, MirrorQuest, AschStory, LegrettaStory,
// Markers, Journal, Music and KarmaTitle in toa.ini (the launcher's Settings > Karma Edition). main.cpp turns them into the variables the
// parts ask for when they are installed; one that is off is not installed, and the game keeps its own way.
namespace toa
{
inline bool switchedOn(const char *variable)
{
    const char *v = std::getenv(variable);
    return !(v && *v == '0');
}
} // namespace toa
